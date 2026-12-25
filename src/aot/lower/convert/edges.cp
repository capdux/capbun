// Source: bun-v1.5.0 src/aot/lower/convert/edges.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_gen from "../../ir/generated.cp";
import ir_types from "../../ir/types.cp";

pub const IllTypedCause = ir_gen.IllTypedCause;
pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const Primitives = ir_types.Primitives;
pub const CheckerTypeId = u32;
pub const ExprId = u32;

const I32_MIN_I64: i64 = -2147483648;
const I32_MAX_I64: i64 = 2147483647;

pub struct FunctionRef {
    file: u32,
    function: u32,
}

pub union(enum) Construct {
    Flow,
    Assertion,
    CallResult: FunctionRef?,
    InstantiatedCallResult,
}

enum Numbers {
    None,
    Int32s,
    Any,
}

fn is_int32(number: f64): bool {
    if (number < -2147483648.0 || number > 2147483647.0) return false;
    const truncated = @trunc(number);
    if (truncated != number) return false;
    if (number == 0.0) {
        return !std.math.signbit(number);
    }
    return true;
}

pub struct FunctionShapeInfo {
    is_trusted: bool,
}

pub fn find_function_shape(file: auto, ty: CheckerTypeId): FunctionShapeInfo? {
    const shape = file.queries.type_shape(ty) catch return null;
    const is_function = switch (shape.kind) {
        .Function, .ClassConstructor => true,
        else => false,
    };
    if (is_function) return FunctionShapeInfo{ is_trusted: shape.trust.is_trusted() };
    return null;
}

pub fn classify_call_result(file: auto, declaration: FunctionRef?): IllTypedCause {
    if (declaration == null) {
        return IllTypedCause.UnprovenCallee;
    }
    const decl = declaration.?;
    if (!file.queries.file_trust(decl.file).is_trusted()) {
        return IllTypedCause.DeclarationWithoutBody;
    }
    const files = file.queries.files();
    const function = files.hir(decl.file).fnAt(decl.function);
    switch (function.body) {
        .Block, .Expr => return IllTypedCause.None,
        .None => {}
    }
    return switch (function.kind) {
        .Method, .Getter, .Setter, .Constructor => {
            const bound = files.bound(decl.file);
            const is_implemented_elsewhere = switch (bound.fns[decl.function].owner) {
                .Member member => {
                    const is_abstract = files.hir(decl.file).memberAt(member).flags.is_abstract();
                    return is_abstract || bound.member_class(member) == null;
                }
                .None, .Expr, .Stmt, .Type => false,
            };
            return if (is_implemented_elsewhere) IllTypedCause.None else IllTypedCause.DeclarationWithoutBody;
        }
        .Decl, .Expr, .Arrow, .StaticBlock => IllTypedCause.DeclarationWithoutBody,
        else => IllTypedCause.None,
    };
}

fn is_non_null_assertion(file: auto, start_expr: ExprId): bool {
    let expression = start_expr;
    while (true) {
        switch (file.hir.exprAt(expression).kind) {
            .Satisfies info => { expression = info.expr; }
            else => break,
        }
    }
    return switch (file.hir.exprAt(expression).kind) {
        .NonNull => true,
        else => false,
    };
}

fn find_numbers(file: auto, expression: ExprId): Numbers {
    const ty = file.queries.expression_type(expression) catch return .Any;
    if (shape := find_function_shape(file, ty)) {
        return if (shape.is_trusted) .None else .Any;
    }
    const mapped = file.map_type_at(ty);
    const held = file.fragment.types.get(mapped.ty);
    if (!mapped.is_checked || held.primitives.contains(Primitives.NUMBER)) {
        return .Any;
    }
    const range_opt = held.integer_range();
    if (range_opt == null) return .None;
    const range = range_opt.?;
    if (I32_MIN_I64 <= range.minimum && range.maximum <= I32_MAX_I64) {
        return .Int32s;
    }
    return .Any;
}

pub fn breaks_no_int32_promise(allocator: std.mem.Allocator, file: auto, source: ExprId): bool! {
    const hir = file.hir;
    const decisions = file.decisions();
    let pending = std.array_list.Managed(ExprId).init(allocator);
    defer pending.deinit();
    pending.append(source)?;

    while (pending.items.len > 0) {
        const flowing = pending.pop();
        if (constant := file.find_constant(flowing)) {
            switch (constant) {
                .Number number => {
                    if (!is_int32(number)) return false;
                    continue;
                }
                else => continue,
            }
        }
        if (operand := hir.type_assertion_operand(flowing)) {
            pending.append(operand)?;
            continue;
        }
        const is_read = switch (hir.exprAt(flowing).kind) {
            .Cond info => {
                const br = hir.branches(info.branches);
                if (!decisions.is_dead_expr(br.yes)) pending.append(br.yes)?;
                if (!decisions.is_dead_expr(br.no)) pending.append(br.no)?;
                continue;
            }
            .Binary info => switch (info.op) {
                .And, .Or, .Nullish => {
                    if (!decisions.is_dead_expr(info.left)) pending.append(info.left)?;
                    if (!decisions.is_dead_expr(info.right)) pending.append(info.right)?;
                    continue;
                }
                .Comma => {
                    pending.append(info.right)?;
                    continue;
                }
                else => false,
            },
            .Dot, .Index => !reads_field_that_may_be_absent(file, flowing),
            .Ident, .Call, .TaggedTemplate, .Await => true,
            else => false,
        };
        switch (find_numbers(file, flowing)) {
            .None => {}
            .Int32s => {
                if (!is_read) return false;
            }
            .Any => return false,
        }
    }
    return true;
}

pub fn reads_field_that_may_be_absent(file: auto, access: ExprId): bool {
    const pair_opt = file.hir.member_key(access);
    if (pair_opt == null) return false;
    const pair = pair_opt.?;
    const name = switch (pair.key) {
        .Name n => n,
        else => return false,
    };
    const receiver = file.queries.expression_type(pair.object) catch return false;
    const shape = file.queries.type_shape(receiver) catch return false;
    const start_cls = switch (shape.kind) {
        .Class cls_ref => cls_ref,
        else => return false,
    };
    let row: [32]@TypeOf(start_cls) = undefined;
    let row_len: usize = 0;
    row[row_len] = start_cls;
    row_len += 1;
    while (true) {
        const cur_cls = row[row_len - 1];
        for (member of file.queries.class_shape(cur_cls).members) {
            if (member.is_instance_string_name(name)) {
                return member.is_optional_field();
            }
        }
        const parent_opt = file.queries.class_parent(cur_cls);
        if (parent_opt == null) return false;
        switch (parent_opt.?) {
            .Declared decl => switch (decl) {
                .Class above => {
                    let seen = false;
                    let idx: usize = 0;
                    while (idx < row_len) : (idx += 1) {
                        if (row[idx].eql(above)) {
                            seen = true;
                            break;
                        }
                    }
                    if (seen || row_len >= row.len) return false;
                    row[row_len] = above;
                    row_len += 1;
                }
                else => return false,
            },
            else => return false,
        }
    }
}

fn is_reckoned_with(file: auto, read: ExprId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let value = read;
    while (true) {
        const user = switch (bound.parent_of_expr(value)) {
            .Expr u => u,
            else => return false,
        };
        if (!user.is_some()) return false;
        switch (hir.exprAt(user).kind) {
            .Unary info => switch (info.op) {
                .Plus, .Minus, .BitNot => return true,
                else => return false,
            },
            .Assign info => return info.op != null,
            .Call => return true,
            .Binary info => switch (info.op) {
                .And, .Or, .Nullish, .Comma => { value = user; }
                .EqEq, .NotEq, .EqEqEq, .NotEqEq, .In, .Instanceof => return false,
                else => return true,
            },
            .Cond info => {
                if (info.test_expr != value) {
                    value = user;
                } else {
                    return false;
                }
            }
            .NonNull, .As, .Satisfies => { value = user; }
            else => return false,
        }
    }
}

pub fn position_of_int32_read(file: auto, read: ExprId): DeclaredType? {
    if (find_numbers(file, read) != .Int32s || reads_field_that_may_be_absent(file, read)) {
        return null;
    }
    const ty = file.queries.expression_type(read) catch return null;
    const mapped = file.map_type_at(ty);
    const range_opt = file.fragment.types.get(mapped.ty).integer_range();
    const is_every_int32 = if (r := range_opt)
        (r.minimum == I32_MIN_I64 && r.maximum == I32_MAX_I64)
    else
        false;
    if (is_every_int32 || is_reckoned_with(file, read)) {
        return DeclaredType.new(mapped, null, PositionFlags.default());
    }
    return null;
}

pub fn find_cause(file: auto, position: DeclaredType, source: ExprId?, construct: Construct): IllTypedCause {
    if (position.is_expected()) {
        return IllTypedCause.None;
    }
    if (src := source) {
        if (is_non_null_assertion(file, src)) {
            return IllTypedCause.Assertion;
        }
    }
    return switch (construct) {
        .Flow => IllTypedCause.None,
        .Assertion => IllTypedCause.Assertion,
        .InstantiatedCallResult => IllTypedCause.FromLooseType,
        .CallResult declaration => classify_call_result(file, declaration),
    };
}
