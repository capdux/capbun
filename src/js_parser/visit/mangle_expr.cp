// Source: bun-v1.5.0 src/js_parser/visit/mangle_expr.rs | Eco: decouple
//! Minifies expressions whose operands have been visited.

import kv from "../../ast/known_value.cp";
import simp from "../../ast/simplify.cp";

pub const Loc = kv.Loc; pub const Ref = kv.Ref; pub const PrimitiveType = kv.PrimitiveType; pub const Known = kv.Known;
pub const AstStore = simp.AstStore; pub const OwnedBuf = simp.OwnedBuf; pub const HelperContext = simp.HelperContext;
pub const Expr = simp.Expr; pub const ExprData = simp.ExprData; pub const EString = simp.EString; pub const EObject = simp.EObject;
pub const Property = simp.Property; pub const PropertyKind = simp.PropertyKind; pub const PropertyFlags = simp.PropertyFlags;
pub const OptionalChain = simp.OptionalChain; pub const CallKind = simp.CallKind;
pub const PROP_IS_COMPUTED: u8 = PropertyFlags.IS_COMPUTED; pub const PROP_IS_METHOD: u8 = PropertyFlags.IS_METHOD; pub const PROP_WAS_SHORTHAND: u8 = 4;

pub enum ClassDecorators { none, has_decorators }
pub struct ClassStaticBlock { stmts_len: usize = 0 }
pub struct ClassProperty {
    kind: PropertyKind = .normal, flags: PropertyFlags = PropertyFlags.EMPTY,
    key: Expr? = null, value: Expr? = null, class_static_block: ClassStaticBlock? = null,
    static const PROP_IS_STATIC: u8 = 8;
}
pub struct GClass { decorators: ClassDecorators = .none, properties: OwnedBuf<ClassProperty>, ~init() {} }
pub struct ECallMut { target: Expr, args: []const Expr = [], optional_chain: OptionalChain? = null, kind: CallKind = .normal }
pub struct EIndexMut { target: Expr, index: Expr, is_import_property_use: bool = false }
pub struct EObjectMut { properties: OwnedBuf<Property>, was_originally_macro: bool = false, ~init() {} }
pub struct RegExpInfo { value: []const u8 = "", flags_sorted: bool = true }

pub const NameLookupFn = *const fn (*!?, Ref) []const u8;
pub const UnboundCheckFn = *const fn (*!?, Ref) bool;
pub const ExprBoolFn = *const fn (*!?, Expr) bool;
pub const ToNullOrUndefFn = *const fn (*!?, ExprData) Known?;
pub const ToStringExprFn = *const fn (*!?, Expr) Expr?;
pub const RegExpInfoFn = *const fn (*!?, Expr) RegExpInfo?;
pub const ToNumberFn = *const fn (*!?, ExprData) f64?;

pub struct MangleExprCallbacks {
    user_ctx: *!? = null, is_unbound: UnboundCheckFn? = null, load_name_from_ref: NameLookupFn? = null,
    can_skip_evaluating: ExprBoolFn? = null, can_be_inlined_from_prop: ExprBoolFn? = null, is_anonymous_named: ExprBoolFn? = null,
    to_null_or_undefined: ToNullOrUndefFn? = null, to_string_expr: ToStringExprFn? = null, regexp_info: RegExpInfoFn? = null, to_number: ToNumberFn? = null,
}
pub struct MangleExprOptions { bundle: bool = false, should_mangle: bool = true, typescript: bool = false, use_define_for_class_fields: bool = true }

pub struct ExprMangler {
    store: *AstStore!,
    helper: HelperContext,
    options: MangleExprOptions = MangleExprOptions{},
    macro_call_count: usize = 0,
    callbacks: MangleExprCallbacks = MangleExprCallbacks{},

    /// "null?.a" => "void 0". The rest of the chain then has "void 0" for a target, and goes the same way.
    fn foldOptionalChain(*_, target: Expr): Expr? {
        const known = _.toNullOrUndefined(target.data) ?? return null;
        if (!known.value) return null;
        const undef = Expr.init(.e_undefined, target.loc);
        if (effects := simp.simplifyUnusedExpr(&_.helper, target)) {
            return simp.binary(_.store, .bin_comma, effects, undef);
        }
        return undef;
    }

    fn mangleCall(*_, loc: Loc, call: *ECallMut): Expr? {
        // "eval(...[a])" is an indirect eval in V8
        if (call.kind != .direct_eval) {
            if (args := simp.inlineSpreadsInArguments(_.store, call.args)) call.args = args;
        }
        if (call.optional_chain != null) return _.foldOptionalChain(call.target);
        switch (call.target.data) {
            .e_dot => |dot_ptr| {
                const dot = unsafe { dot_ptr.* };
                if (dot.optional_chain == null && !callKindDropsThis(call.kind, call.target)) {
                    return _.foldMethodCall(loc, dot.target, dot.name, call.args);
                }
            }
            else => {}
        }
        return null;
    }

    /// "const a = 'b'.toString(); require(a)" is a way to keep "b" out of a bundle.
    fn hidesFromBundler(result: Expr): bool {
        return _.options.bundle && result.data.knownPrimitive() == .string_val;
    }

    /// A variable that holds a constant is inlined: into a path, or for a macro even if it changes.
    fn mayUncoverConstants(): bool {
        return !_.options.bundle && _.macro_call_count == 0;
    }

    fn nameOfGlobal(expr: Expr): ([]const u8)? {
        switch (expr.data) {
            .e_identifier => |id| {
                if (_.isUnbound(id.ref_) && !id.must_keep_due_to_with_stmt) return _.loadNameFromRef(id.ref_);
            }
            else => {}
        }
        return null;
    }

    fn foldMethodCall(loc: Loc, target: Expr, name: []const u8, args: []const Expr): Expr? {
        switch (target.data) {
            .e_string => |str_ptr| {
                if (std.mem.eql(u8, name, "charCodeAt")) {
                    const raw_idx = intArgOr(args, 0) ?? return null;
                    const s = unsafe { str_ptr.* };
                    const idx: usize = if (raw_idx < 0) std.math.maxInt(usize) else @as(usize, @intCast(raw_idx));
                    if (idx < s.bytes.len) return Expr.init(.{ .e_number = @as(f64, @floatFromInt(s.bytes[idx])) }, loc);
                    return Expr.init(.{ .e_number = std.math.nan(f64) }, loc);
                }
                if (std.mem.eql(u8, name, "toString") && args.len == 0) return _.toStringExpr(target);
            }
            .e_identifier => {
                if (std.mem.eql(u8, name, "fromCharCode")) {
                    const gname = _.nameOfGlobal(target) ?? return null;
                    if (!std.mem.eql(u8, gname, "String")) return null;
                    let codes = OwnedBuf<u16>.init();
                    let all_ascii = true;
                    for (arg of args) {
                        const num = _.toNumber(arg.data) ?? return null;
                        const code: u16 = @as(u16, @truncate(@as(u32, @bitCast(kv.toInt32(num)))));
                        if (code >= 0x80) all_ascii = false;
                        codes.push(code);
                    }
                    let out_buf = OwnedBuf<u8>.init();
                    for (c of codes.slice()) out_buf.push(@as(u8, @truncate(c)));
                    return _.makeString(out_buf.slice(), all_ascii, loc);
                }
            }
            .e_number => |num| {
                if (std.mem.eql(u8, name, "toString")) {
                    const raw_radix = intArgOr(args, 10) ?? return null;
                    if (raw_radix < 2 || raw_radix > 36) return null;
                    const radix: u32 = @as(u32, @intCast(raw_radix));
                    if (!std.math.isFinite(num)) return _.toStringExpr(target);
                    const iv = asInt32(num) ?? return null;
                    let text = OwnedBuf<u8>.init();
                    let rest: u32 = if (iv < 0) @as(u32, @intCast(-@as(i64, iv))) else @as(u32, @intCast(iv));
                    while (true) {
                        const digit: u8 = @as(u8, @intCast(rest % radix));
                        text.push(if (digit < 10) ('0' + digit) else ('a' + (digit - 10)));
                        if (rest < radix) break;
                        rest = rest / radix;
                    }
                    if (iv < 0) text.push('-');
                    let rev = OwnedBuf<u8>.init();
                    let i: usize = text.len();
                    while (i > 0) { i -= 1; rev.push(text.slice()[i]); }
                    return _.makeString(rev.slice(), true, loc);
                }
            }
            .e_reg_exp => {
                if (std.mem.eql(u8, name, "toString") && args.len == 0) {
                    if (info := _.regexpInfo(target)) {
                        if (info.flags_sorted && isAllAscii(info.value)) return _.makeString(info.value, true, loc);
                    }
                }
            }
            .e_boolean, .e_branch_boolean => {
                if (std.mem.eql(u8, name, "toString") && args.len == 0) return _.toStringExpr(target);
            }
            else => {}
        }
        return null;
    }

    /// "{ a: 1, b: 2 }.a" => "1"
    fn foldPropertyOfObjectLiteral(*_, loc: Loc, object: EObject, name: []const u8): Expr? {
        const is_only_property = object.properties.len == 1;
        if (!is_only_property && !_.mayUncoverConstants()) return null;
        let found: Expr? = null;
        let has_null_prototype = false;
        for (property of object.properties) {
            const key_expr = property.key ?? return null;
            const value = property.value ?? return null;
            const key = extractEString(key_expr.data) ?? return null;
            const is_shorthand = property.flags.contains(PROP_WAS_SHORTHAND);
            // "new ({ a() {} }.a)" must throw
            if (property.flags.contains(PROP_IS_COMPUTED) || property.flags.contains(PROP_IS_METHOD)
                || (!_.options.should_mangle && (is_shorthand || !is_only_property))
                || (!is_only_property && !_.canSkipEvaluating(value))) return null;
            if (key.eqlBytes("__proto__")) {
                if (is_shorthand) return null;
                switch (value.data) {
                    .e_null => has_null_prototype = true,
                    else => has_null_prototype = false,
                }
            } else if (key.eqlBytes(name)) {
                found = value;
            }
        }
        if (val := found) {
            // "{ [name]: class {} }[name]" gives a name that survives minifying
            return if (_.canBeInlinedFromProp(val) && !_.isAnonymousNamed(val)) val else null;
        }
        if (has_null_prototype && _.options.should_mangle && _.mayUncoverConstants()) return Expr.init(.e_undefined, loc);
        return null;
    }

    /// "a['123']" => "a[123]"
    fn mangleIndex(index: *EIndexMut) {
        if (index.is_import_property_use) return;
        // "[() => {}][0]" is folded, which can name the function
        switch (index.target.data) {
            .e_array => { return; }
            else => {}
        }
        if (iv := _.equivalentIntOfString(index.index)) {
            index.index.data = .{ .e_number = @as(f64, @floatFromInt(iv)) };
        }
    }

    /// The integer that prints as this string.
    fn equivalentIntOfString(expr: Expr): i32? {
        const str = extractEString(unwrapInlined(expr).data) ?? return null;
        if (!str.is_utf8) return null;
        const text = str.bytes;
        if (text.len == 0) return null;
        const valid_head = (text.len == 1 && text[0] == '0')
            || (text[0] >= '1' && text[0] <= '9')
            || (text.len >= 2 && text[0] == '-' && text[1] >= '1' && text[1] <= '9');
        if (!valid_head) return null;
        return std.fmt.parseInt(i32, text, 10) catch null;
    }

    /// "{ ['a']: 1, '2': 3 }" => "{ a: 1, 2: 3 }". The `special` names mean something else without the brackets.
    fn manglePropertyKey(key_opt: *Expr?, flags: *PropertyFlags, special: []const []const u8) {
        const key = key_opt.* ?? return;
        const key_loc = key.loc;
        const unwrapped = unwrapInlined(key);
        if (iv := _.equivalentIntOfString(key)) {
            if (iv >= 0) {
                key_opt.* = Expr.init(.{ .e_number = @as(f64, @floatFromInt(iv)) }, key_loc);
                flags.bits &= ~PROP_IS_COMPUTED;
                return;
            }
        }
        if (!flags.contains(PROP_IS_COMPUTED)) return;
        switch (unwrapped.data) {
            .e_number => |n| {
                key_opt.* = Expr.init(.{ .e_number = n }, key_loc);
                flags.bits &= ~PROP_IS_COMPUTED;
            }
            .e_string => |str_ptr| {
                const s = unsafe { str_ptr.* };
                // V8 and JavaScriptCore take "#constructor" in quotes for a private name
                for (sp of special) { if (s.eqlBytes(sp)) return; }
                if (s.eqlBytes("#constructor")) return;
                key_opt.* = Expr.init(.{ .e_string = str_ptr }, key_loc);
                flags.bits &= ~PROP_IS_COMPUTED;
            }
            else => {}
        }
    }

    fn mangleObject(object: *EObjectMut, inlines_spreads: bool) {
        // The properties of a macro's result are looked up by their string keys
        if (object.was_originally_macro) return;
        const special_proto: [1][]const u8 = ["__proto__"];
        let i: usize = 0;
        while (i < object.properties.len()) : (i += 1) {
            let prop = unsafe { object.properties.ptr[i] };
            _.manglePropertyKey(&prop.key, &prop.flags, special_proto[0..1]);
            unsafe { object.properties.ptr[i] = prop; }
        }
        if (inlines_spreads) {
            const mangled = simp.mangleObjectSpread(_.store, object.properties.slice());
            object.properties.len_val = 0;
            object.properties.appendSlice(mangled);
        }
    }

    fn mangleClass(class_node: *GClass) {
        // Lowering hands the keys to the decorators, and assigns fields only if no key is computed
        if (class_node.decorators != .none || (_.options.typescript && !_.options.use_define_for_class_fields)) return;
        const sp_ctor: [1][]const u8 = ["constructor"];
        const sp_proto: [1][]const u8 = ["prototype"];
        const sp_both: [2][]const u8 = ["constructor", "prototype"];
        let end: usize = 0;
        let i: usize = 0;
        while (i < class_node.properties.len()) : (i += 1) {
            let prop = unsafe { class_node.properties.ptr[i] };
            if (blk := prop.class_static_block) { if (blk.stmts_len == 0) continue; }
            const is_static = prop.flags.contains(ClassProperty.PROP_IS_STATIC);
            const is_method = prop.flags.contains(PROP_IS_METHOD);
            const special: []const []const u8 = if (!is_static) sp_ctor[0..1] else if (is_method) sp_proto[0..1] else sp_both[0..2];
            _.manglePropertyKey(&prop.key, &prop.flags, special);
            unsafe { class_node.properties.ptr[end] = prop; }
            end += 1;
        }
        class_node.properties.len_val = end;
    }

    fn makeString(text: []const u8, is_utf8: bool, loc: Loc): Expr {
        const copied = _.store.allocSlice(u8, text);
        const node = _.store.allocNode(EString, EString{ bytes: copied, is_utf8: is_utf8 });
        return Expr.init(.{ .e_string = node }, loc);
    }

    fn isUnbound(ref_: Ref): bool { if (f := _.callbacks.is_unbound) return f(_.callbacks.user_ctx, ref_); return false; }
    fn loadNameFromRef(ref_: Ref): []const u8 { if (f := _.callbacks.load_name_from_ref) return f(_.callbacks.user_ctx, ref_); return ""; }
    fn canSkipEvaluating(expr: Expr): bool { if (f := _.callbacks.can_skip_evaluating) return f(_.callbacks.user_ctx, expr); return false; }
    fn canBeInlinedFromProp(expr: Expr): bool { if (f := _.callbacks.can_be_inlined_from_prop) return f(_.callbacks.user_ctx, expr); return true; }
    fn isAnonymousNamed(expr: Expr): bool { if (f := _.callbacks.is_anonymous_named) return f(_.callbacks.user_ctx, expr); return false; }
    fn toNullOrUndefined(data: ExprData): Known? { if (f := _.callbacks.to_null_or_undefined) return f(_.callbacks.user_ctx, data); return null; }
    fn toStringExpr(expr: Expr): Expr? { if (f := _.callbacks.to_string_expr) return f(_.callbacks.user_ctx, expr); return null; }
    fn regexpInfo(expr: Expr): RegExpInfo? { if (f := _.callbacks.regexp_info) return f(_.callbacks.user_ctx, expr); return null; }
    fn toNumber(data: ExprData): f64? {
        if (f := _.callbacks.to_number) return f(_.callbacks.user_ctx, data);
        return data.extractNumericValue();
    }
}

pub fn asInt32(number: f64): i32? {
    if (!std.math.isFinite(number) || number < -2147483648.0 || number > 2147483647.0) return null;
    const iv = @as(i32, @intFromFloat(number));
    return if (@as(f64, @floatFromInt(iv)) == number) iv else null;
}
fn unwrapInlined(expr: Expr): Expr {
    switch (expr.data) { .e_inlined_enum => |e| return unsafe { e.*.value }, else => return expr }
}
fn extractEString(data: ExprData): EString? {
    switch (data) { .e_string => |s| return unsafe { s.* }, else => return null }
}
fn intArgOr(args: []const Expr, default_val: i32): i32? {
    if (args.len == 0) return default_val;
    if (args.len == 1) { if (num := unwrapInlined(args[0]).data.extractNumericValue()) return asInt32(num); }
    return null;
}
fn callKindDropsThis(kind: CallKind, target: Expr): bool { * = target; return kind == .drops_this || kind == .indirect_eval; }
fn isAllAscii(bytes: []const u8): bool { for (b of bytes) { if (b >= 0x80) return false; } return true; }
