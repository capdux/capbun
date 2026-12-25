// Source: bun-v1.5.0 src/sema/fold/known_constructors.rs | Eco: standalone
//! Recognizes side-effect-free built-in constructor calls for constant folding and DCE.

pub type ExprId = u32;
pub type Atom = u32;
pub const NO_EXPR: ExprId = 0xFFFF_FFFF;

pub struct IdRange { start: u32 = 0, len: u32 = 0 }
pub struct Call { callee: ExprId = NO_EXPR, args: IdRange = IdRange{} }
pub enum UnOp: u8 { Typeof, Not, Void, Other }
pub enum Binding: u8 { Free, Bound }
pub enum ConstantKind: u8 { Number, BigInt, Undefined, Null, Boolean, String }
enum Kind: u8 { Number, BigInt, Other }

pub union(enum) ExprKind {
    Ident: Atom,
    Object: u32,
    Array: IdRange,
    Spread: ExprId,
    Template,
    Unary: UnOp,
    Other,
}

pub union(enum) KnownConstruction {
    EmptyObject,
    ArrayOfArguments,
    Argument: ExprId,
    LeftOutWhereUnused,

    fn isLiteral(): bool {
        return switch (_) { .LeftOutWhereUnused => false, else => true };
    }
}

pub type OptBinding = Binding?;
pub type OptConstant = ConstantKind?;
pub const SkipTypeAssertionsFn = *const fn (*!?, ExprId) ExprId;
pub const StaticBindingFn = *const fn (*!?, ExprId) OptBinding;
pub const FoldedLiteralFn = *const fn (*!?, ExprId) OptConstant;

pub struct FolderView {
    ctx: *!? = null,
    exprs: []const ExprKind = [],
    id_pool: []const ExprId = [],
    atoms: []const []const u8 = [],
    skip_type_assertions_fn: SkipTypeAssertionsFn? = null,
    static_binding_fn: StaticBindingFn? = null,
    folded_literal_fn: FoldedLiteralFn? = null,

    fn skipTypeAssertions(e: ExprId): ExprId {
        if (f := _.skip_type_assertions_fn) return f(_.ctx, e);
        return e;
    }

    fn ids(range: IdRange): []const ExprId {
        const s: usize = @intCast(range.start);
        const end = s + @as(usize, @intCast(range.len));
        return if (end <= _.id_pool.len) _.id_pool[s..end] else [];
    }

    fn exprKind(e: ExprId): ExprKind {
        const idx: usize = @intCast(e);
        return if (idx < _.exprs.len) _.exprs[idx] else .Other;
    }

    fn itemsOf(e: ExprId): IdRange? {
        return switch (_.exprKind(e)) { .Array items => items, else => null };
    }

    fn isObjectOrArray(e: ExprId): bool {
        return switch (_.exprKind(e)) { .Object, .Array => true, else => false };
    }

    fn findLiteralOfBunRun(e: ExprId): ConstantKind? {
        if (f := _.folded_literal_fn) return f(_.ctx, e);
        return null;
    }

    fn isNullish(e: ExprId): bool {
        if (c := _.findLiteralOfBunRun(e)) return c == .Null || c == .Undefined;
        return false;
    }

    fn findKindOfPrimitive(e: ExprId): Kind? {
        if (lit := _.findLiteralOfBunRun(e)) {
            return switch (lit) { .Number => .Number, .BigInt => .BigInt, else => .Other };
        }
        return switch (_.exprKind(e)) {
            .Template => .Other,
            .Unary op => switch (op) { .Typeof, .Not, .Void => .Other, .Other => null },
            else => null,
        };
    }

    fn findKnownConstruction(call: Call): KnownConstruction? {
        const callee = _.skipTypeAssertions(call.callee);
        const name = switch (_.exprKind(callee)) { .Ident a => a, else => return null };
        if (f := _.static_binding_fn) {
            if (f(_.ctx, callee) != .Free) return null;
        } else return null;
        const raw_args = _.ids(call.args);
        const n = raw_args.len;
        const ai: usize = @intCast(name);
        const text: []const u8 = if (ai < _.atoms.len) _.atoms[ai] else "";
        if (std.mem.eql(u8, text, "Object")) {
            if (n == 0) return .EmptyObject;
            if (n == 1) {
                const only = _.skipTypeAssertions(raw_args[0]);
                if (_.isObjectOrArray(only)) return KnownConstruction{ Argument: only };
                if (_.isNullish(only)) return .EmptyObject;
            }
            return null;
        }
        if (std.mem.eql(u8, text, "Array")) {
            if (n == 0) return .ArrayOfArguments;
            if (n == 1) {
                const only = _.skipTypeAssertions(raw_args[0]);
                const prim = _.findKindOfPrimitive(only);
                return if (_.isObjectOrArray(only) || (prim != null && prim.? != .Number)) .ArrayOfArguments else null;
            }
            for (arg of raw_args) {
                switch (_.exprKind(_.skipTypeAssertions(arg))) { .Spread => return null, else => {} }
            }
            return .ArrayOfArguments;
        }
        const is_coll = std.mem.eql(u8, text, "Set") || std.mem.eql(u8, text, "Map") ||
            std.mem.eql(u8, text, "WeakSet") || std.mem.eql(u8, text, "WeakMap");
        const is_date_resp = std.mem.eql(u8, text, "Date") || std.mem.eql(u8, text, "Response");
        if (n == 0) {
            const zero_ok = is_coll || is_date_resp || std.mem.eql(u8, text, "Headers") ||
                std.mem.eql(u8, text, "TextEncoder") || std.mem.eql(u8, text, "TextDecoder");
            return if (zero_ok) .LeftOutWhereUnused else null;
        }
        if (n != 1) return null;
        const only = _.skipTypeAssertions(raw_args[0]);
        if (is_coll && _.isNullish(only)) return .LeftOutWhereUnused;
        if (std.mem.eql(u8, text, "Set")) return if (_.itemsOf(only) != null) .LeftOutWhereUnused else null;
        if (std.mem.eql(u8, text, "Map")) {
            if (items := _.itemsOf(only)) {
                for (entry of _.ids(items)) { if (_.itemsOf(_.skipTypeAssertions(entry)) == null) return null; }
                return .LeftOutWhereUnused;
            }
            return null;
        }
        if (std.mem.eql(u8, text, "WeakSet") || std.mem.eql(u8, text, "WeakMap")) {
            if (items := _.itemsOf(only)) return if (items.len == 0) .LeftOutWhereUnused else null;
            return null;
        }
        if (is_date_resp) {
            if (k := _.findKindOfPrimitive(only)) return if (k != .BigInt) .LeftOutWhereUnused else null;
        }
        return null;
    }
}
