// Source: bun-v1.5.0 src/aot/compile/removable/heritage.rs | Eco: decouple

import table from "../../builtins/table.cp";
import resolve_mod from "../../builtins/resolve.cp";

pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const Mutability = table.Mutability;
pub const BuiltinPath = resolve_mod.BuiltinPath;

pub const ExprId = u32;
pub const ClassId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const StmtId = u32;
pub const FileId = u32;
pub const NO_EXPR: ExprId = std.math.maxInt(u32);

pub enum FnKind { Decl, Expr, Arrow }
pub enum BinOp { Comma, And, Or, Nullish, Other }
pub enum Constant { Null, Other }
pub enum BindingKind { Local, Import, ClassInnerName }
pub enum Parent { File, Stmt, Other }

pub struct Sym { file: FileId, id: SymbolId }
pub union(enum) Binding { Symbol: SymbolId, Other }
pub union(enum) BindingInitializer { Class: ClassId, Expression: ExprId, None }

pub union(enum) ExprKind {
    Null,
    Class: ClassId,
    Fn: FnId,
    Ident,
    Dot,
    Index,
    Call: u32,
    Cond: u32,
    Binary: struct { op: BinOp, left: ExprId, right: ExprId },
    Other,
}

pub struct HeritageClassNode {
    is_ambient: bool,
    extends_expr: ExprId,
    has_decorator: bool,
}

pub struct HeritageFnNode { kind: FnKind, is_async_or_generator: bool }
pub struct HeritageBranches { yes: ExprId, no: ExprId }

pub struct HeritageContext {
    ignores_pure_annotations: bool,
    has_modules: bool,
    current_file: FileId,
    classes: []const HeritageClassNode,
    fns: []const HeritageFnNode,
    exprs: []const ExprKind,
    pure_calls: []const bool,
    branches: []const HeritageBranches,
    dead_exprs: []const bool,
}

pub fn is_locked_constructor(path: BuiltinPath): bool {
    const ctor = table.canonical_id(path.id);
    if (path.mutability != .AlwaysLocked || table.entry(ctor).kind != .Constructor) return false;
    for (member of table.members(ctor)) {
        if (table.entry(member).kind == .Prototype) return true;
    }
    return false;
}

pub fn has_valid_heritage(ctx: *const HeritageContext, class_id: ClassId): bool {
    const node = ctx.classes[class_id];
    return node.is_ambient || is_valid_heritage(ctx, node.extends_expr);
}

pub fn is_valid_heritage(ctx: *const HeritageContext, initial: ExprId): bool {
    let heritage = initial;
    while (true) {
        if (heritage == NO_EXPR || ctx.dead_exprs[heritage]) return true;
        switch (ctx.exprs[heritage]) {
            .Binary => |bin| {
                if (bin.op == .Comma) {
                    heritage = bin.right;
                    continue;
                }
                if ((bin.op == .And || bin.op == .Or || bin.op == .Nullish) && is_valid_heritage(ctx, bin.right)) {
                    heritage = bin.left;
                    continue;
                }
                return is_valid_heritage_operand(ctx, heritage);
            },
            else => return is_valid_heritage_operand(ctx, heritage),
        }
    }
}

pub fn is_valid_heritage_operand(ctx: *const HeritageContext, heritage: ExprId): bool {
    return switch (ctx.exprs[heritage]) {
        .Null, .Class => true,
        .Fn => |fn_id| {
            const func = ctx.fns[fn_id];
            return func.kind == .Expr && !func.is_async_or_generator;
        },
        .Call => |call_id| ctx.pure_calls[call_id] && !ctx.ignores_pure_annotations,
        .Cond => |br_id| {
            const br = ctx.branches[br_id];
            return is_valid_heritage(ctx, br.yes) && is_valid_heritage(ctx, br.no);
        },
        else => false,
    };
}

pub fn is_bound_to_class(
    ctx: *const HeritageContext,
    init_val: BindingInitializer,
    is_stable: bool,
): bool {
    const class_id: ClassId = switch (init_val) {
        .Class => |c| c,
        .Expression => |val| switch (ctx.exprs[val]) {
            .Class => |c| c,
            else => return false,
        },
        .None => return false,
    };
    return is_stable && !ctx.classes[class_id].has_decorator;
}

pub fn holds_class_once_file_has_run(
    ctx: *const HeritageContext,
    init_val: BindingInitializer,
    is_stable: bool,
    stmt_parent: Parent?,
): bool {
    if (!is_bound_to_class(ctx, init_val, is_stable)) return false;
    if (parent := stmt_parent) return parent == .File;
    return false;
}
