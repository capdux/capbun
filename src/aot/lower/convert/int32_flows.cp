// Source: bun-v1.5.0 src/aot/lower/convert/int32_flows.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_keys from "../../ir/keys.cp";
import edges_mod from "./edges.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const FunctionKey = ir_keys.FunctionKey;
pub const Construct = edges_mod.Construct;

pub const Atom = u32;
pub const SymbolId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ParamId = u32;
pub const FileId = u32;
pub const CheckerTypeId = u32;

pub struct ClassRef { file: FileId, cls_id: ClassId }
pub struct FunctionRef { file: FileId, function: FnId }

pub struct Int32FlowExpr {
    start: u32,
    text: std.array_list.Managed(u8),
    advice: std.array_list.Managed(u8),
    is_any: bool,
    ~init() { _.text.deinit(); _.advice.deinit(); }
}

pub union(enum) Int32FlowValue {
    Expression: Int32FlowExpr,
    PatternTarget: std.array_list.Managed(u8),
    SpreadArgument: void,
    fn deinit_value(*_) {
        switch (_.*) {
            .Expression *e => e.~init(),
            .PatternTarget *p => p.deinit(),
            .SpreadArgument => {}
        }
    }
}

pub struct Int32Flow {
    file: FileId,
    position: u32,
    subject: std.array_list.Managed(u8),
    value: Int32FlowValue,
    ~init() { _.subject.deinit(); _.value.deinit_value(); }
}

fn concat_parts(allocator: std.mem.Allocator, parts: []const []const u8): std.array_list.Managed(u8)! {
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    for (part of parts) out.appendSlice(part)?;
    return out;
}

fn quoted(allocator: std.mem.Allocator, name: []const u8): std.array_list.Managed(u8)! {
    const parts: [3][]const u8 = [ "'", name, "'" ];
    return concat_parts(allocator, &parts);
}

fn parenthesized(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u8)! {
    const parts: [3][]const u8 = [ "(", text, ")" ];
    return concat_parts(allocator, &parts);
}

fn operator_text(op: auto): []const u8 {
    switch (op) {
        .Add => return "+", .Sub => return "-", .Mul => return "*", .Div => return "/", .Rem => return "%",
        .Pow => return "**", .Shl => return "<<", .Shr => return ">>", .UShr => return ">>>",
        .BitAnd => return "&", .BitOr => return "|", .BitXor => return "^",
        .Lt => return "<", .Le => return "<=", .Gt => return ">", .Ge => return ">=",
        .EqEq => return "==", .NotEq => return "!=", .EqEqEq => return "===", .NotEqEq => return "!==",
        .In => return "in", .Instanceof => return "instanceof", .And => return "&&",
        .Or => return "||", .Nullish => return "??", .Comma => return ",",
    }
}

fn name_text(file: auto, name: Atom): []const u8 {
    return file.written_name(file.queries.atom_bytes(name));
}

fn present_name(file: auto, name: Atom): ([]const u8)? {
    if (name.is_none()) return null;
    const text = name_text(file, name);
    if (text.len == 0) return null;
    return text;
}

fn class_name(file: auto, cls_ref: ClassRef): ([]const u8)? {
    const name = file.queries.files().hir(cls_ref.file).classAt(cls_ref.cls_id).name;
    return present_name(file, name);
}

fn function_name(file: auto, function: FunctionRef): ([]const u8)? {
    const files = file.queries.files();
    const hir = files.hir(function.file);
    const bound = files.bound(function.file);
    const decl_fn = hir.fnAt(function.function);
    if (decl_fn.kind == .Constructor) {
        if (cls_id := bound.function_class(function.function)) {
            return class_name(file, ClassRef{ file: function.file, cls_id: cls_id });
        }
    }
    if (name := present_name(file, decl_fn.name)) {
        return name;
    }
    switch (bound.fns[@as(usize, function.function)].owner) {
        .Expr expression => {
            switch (bound.parent_of_expr(expression)) {
                .VarInit variable => {
                    switch (hir.patAt(hir.varDeclAt(variable).pat).kind) {
                        .Ident ident_name => return present_name(file, ident_name),
                        else => {}
                    }
                }
                else => {}
            }
        }
        else => {}
    }
    return null;
}

fn property_text(
    allocator: std.mem.Allocator,
    name: []const u8,
    owner_opt: ([]const u8)?,
): std.array_list.Managed(u8)! {
    let q = quoted(allocator, name)?;
    defer q.deinit();
    const prop_parts: [2][]const u8 = [ "Property ", q.items ];
    let prop = concat_parts(allocator, &prop_parts)?;
    if (owner := owner_opt) {
        if (owner.len > 0) {
            errdefer prop.deinit();
            let qo = quoted(allocator, owner)?;
            defer qo.deinit();
            const full_parts: [3][]const u8 = [ prop.items, " of ", qo.items ];
            let full = concat_parts(allocator, &full_parts)?;
            prop.deinit();
            return full;
        }
    }
    return prop;
}

fn type_name(
    allocator: std.mem.Allocator,
    file: auto,
    ty: CheckerTypeId,
): (std.array_list.Managed(u8))?! {
    if (shape := file.queries.type_shape_opt(ty)) {
        switch (shape.kind) {
            .Class cls_ref => {
                if (cname := class_name(file, cls_ref)) {
                    let out = std.array_list.Managed(u8).init(allocator);
                    errdefer out.deinit();
                    out.appendSlice(cname)?;
                    return out;
                }
                return null;
            }
            else => {}
        }
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    file.queries.write_type_text(ty, *out)?;
    return out;
}

fn binding_text(allocator: std.mem.Allocator, file: auto, symbol: SymbolId): std.array_list.Managed(u8)! {
    const bound = file.bound;
    const declared = bound.symbol(symbol);
    if (declared.decls.len > 0) {
        switch (declared.decls[0]) {
            .Param pattern => {
                switch (bound.pat_parent[@as(usize, pattern)]) {
                    .Param parameter => return own_parameter_text(allocator, file, parameter),
                    else => {}
                }
            }
            else => {}
        }
    }
    return quoted(allocator, name_text(file, declared.name));
}

fn class_field_text(
    allocator: std.mem.Allocator,
    file: auto,
    member: MemberId,
): (std.array_list.Managed(u8))?! {
    const name: Atom = switch (file.hir.memberAt(member).key) {
        .Name n => n,
        .Private n => n,
        else => return null,
    };
    const cls_opt = file.bound.member_class(member);
    if (cls_opt == null) return null;
    const cls_ref = ClassRef{ file: file.file, cls_id: cls_opt.? };
    const owner = class_name(file, cls_ref);
    return property_text(allocator, name_text(file, name), owner)?;
}

fn text_of(file: auto, expression: ExprId): []const u8 {
    const span = file.range_of_expr(expression);
    const hir = file.hir;
    const start = @as(usize, span.start);
    const end = @as(usize, span.end);
    if (start <= end && end <= hir.text.len) {
        return hir.text[start..end];
    }
    return "";
}

fn is_any_expr(file: auto, expression: ExprId): bool {
    const ty_opt = file.queries.expression_type_opt(expression);
    if (ty_opt == null) return false;
    const shape_opt = file.queries.type_shape_opt(ty_opt.?);
    if (shape_opt == null) return false;
    switch (shape_opt.?.kind) {
        .Anything reason => return reason == .Any,
        else => return false,
    }
}

fn parameter_text(
    allocator: std.mem.Allocator,
    file: auto,
    function: FunctionRef,
    parameter: ParamId,
): std.array_list.Managed(u8)! {
    const hir = file.queries.files().hir(function.file);
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    text.appendSlice("Parameter")?;
    switch (hir.patAt(hir.paramAt(parameter).pat).kind) {
        .Ident name => {
            text.append(' ')?;
            let q = quoted(allocator, name_text(file, name))?;
            defer q.deinit();
            text.appendSlice(q.items)?;
        }
        else => {
            let pos: usize = 0;
            let found_pos: usize? = null;
            for (other of hir.fnAt(function.function).params.iter()) {
                if (other == parameter) {
                    found_pos = pos;
                    break;
                }
                pos += 1;
            }
            if (p := found_pos) {
                text.append(' ')?;
                var_buf_append_usize(*text, p + 1)?;
            }
        }
    }
    if (fname := function_name(file, function)) {
        text.appendSlice(" of ")?;
        let qf = quoted(allocator, fname)?;
        defer qf.deinit();
        text.appendSlice(qf.items)?;
    }
    return text;
}

fn var_buf_append_usize(out: *std.array_list.Managed(u8), val: usize)! {
    let digits: [24]u8 = undefined;
    let n = val;
    let count: usize = 0;
    if (n == 0) { out.append('0')?; return; }
    while (n > 0) : (count += 1) { digits[count] = @as(u8, @intCast('0' + (n % 10))); n /= 10; }
    while (count > 0) { count -= 1; out.append(digits[count])?; }
}

fn own_parameter_text(allocator: std.mem.Allocator, file: auto, parameter: ParamId): std.array_list.Managed(u8)! {
    return parameter_text(allocator, file, FunctionRef{ file: file.file, function: file.bound.param_fn[@as(usize, parameter)] }, parameter);
}

fn member_text(allocator: std.mem.Allocator, file: auto, access: ExprId): (std.array_list.Managed(u8))?! {
    const mk_opt = file.hir.member_key(access);
    if (mk_opt == null) return null;
    const mk = mk_opt.?;
    const name: Atom = switch (mk.key) { .Name n => n, .PrivateName n => n, .Computed => return null };
    let owner_buf: (std.array_list.Managed(u8))? = null;
    defer { if (b := owner_buf) { let owned = b; owned.deinit(); } }
    if (ty := file.queries.expression_type_opt(mk.object)) owner_buf = type_name(allocator, file, ty)?;
    const owner_slice: ([]const u8)? = if (b := owner_buf) b.items else null;
    return property_text(allocator, name_text(file, name), owner_slice)?;
}

fn literal_property_text(allocator: std.mem.Allocator, file: auto, value: ExprId): (std.array_list.Managed(u8))?! {
    const property = switch (file.bound.parent_of_expr(value)) { .Prop p => p, else => return null };
    const name: Atom = switch (file.hir.propAt(property).key) { .Name n => n, else => return null };
    const literal = file.bound.prop_owner[@as(usize, property)];
    let owner_buf: (std.array_list.Managed(u8))? = null;
    defer { if (b := owner_buf) { let owned = b; owned.deinit(); } }
    if (ty := file.queries.contextual_type_opt(literal)) owner_buf = type_name(allocator, file, ty)?;
    const owner_slice: ([]const u8)? = if (b := owner_buf) b.items else null;
    return property_text(allocator, name_text(file, name), owner_slice)?;
}

fn result_text(allocator: std.mem.Allocator, file: auto, function: FunctionKey): std.array_list.Managed(u8)! {
    const name_opt: ([]const u8)? = switch (function) {
        .Source src => function_name(file, FunctionRef{ file: src.file, function: src.function }),
        else => null,
    };
    if (name := name_opt) {
        let q = quoted(allocator, name)?;
        defer q.deinit();
        const parts: [2][]const u8 = [ "The return value of ", q.items ];
        return concat_parts(allocator, &parts);
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice("The return value")?;
    return out;
}

fn assignment_target_text(allocator: std.mem.Allocator, file: auto, target: ExprId): (std.array_list.Managed(u8))?! {
    switch (file.hir.exprAt(target).kind) {
        .Ident => return quoted(allocator, text_of(file, target))?,
        else => return member_text(allocator, file, target),
    }
}

fn text_of_position_around(allocator: std.mem.Allocator, file: auto, stored: ExprId): (std.array_list.Managed(u8))?! {
    switch (file.hir.exprAt(stored).kind) {
        .Assign a => { if (a.op != null) return assignment_target_text(allocator, file, a.target); }
        .Unary u => {
            if (u.op == .PreInc || u.op == .PostInc || u.op == .PreDec || u.op == .PostDec) {
                return assignment_target_text(allocator, file, u.operand);
            }
        }
        else => {}
    }
    switch (file.bound.parent_of_expr(stored)) {
        .VarInit variable => switch (file.hir.patAt(file.hir.varDeclAt(variable).pat).kind) {
            .Ident name => return quoted(allocator, name_text(file, name))?,
            else => return null,
        },
        .ParamDefault parameter => return own_parameter_text(allocator, file, parameter)?,
        .MemberInit member => return class_field_text(allocator, file, member),
        .Prop => return literal_property_text(allocator, file, stored),
        .Expr parent => switch (file.hir.exprAt(parent).kind) {
            .Assign a => return if (a.op == null && a.value == stored) assignment_target_text(allocator, file, a.target)? else null,
            else => return null,
        },
        else => return null,
    }
}

fn tight_text(allocator: std.mem.Allocator, file: auto, expression: ExprId): std.array_list.Managed(u8)! {
    const text = text_of(file, expression);
    const is_tight = switch (file.hir.exprAt(expression).kind) {
        .Ident => true, .This => true, .Number => true, .String => true, .Template => true,
        .Dot => true, .Index => true, .Call => true, .New => true, .Unary => true,
        .Array => true, .Object => true, else => false,
    };
    if (is_tight) {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(text)?;
        return out;
    }
    return parenthesized(allocator, text);
}

fn argument_text(allocator: std.mem.Allocator, file: auto, expression: ExprId): std.array_list.Managed(u8)! {
    const text = text_of(file, expression);
    const is_sequence = switch (file.hir.exprAt(expression).kind) {
        .Binary b => b.op == .Comma,
        else => false,
    };
    if (is_sequence) {
        return parenthesized(allocator, text);
    }
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    out.appendSlice(text)?;
    return out;
}

fn step_advice(
    allocator: std.mem.Allocator,
    file: auto,
    step: ExprId,
    operand: ExprId,
    sign: []const u8,
    back_opt: ([]const u8)?,
): std.array_list.Managed(u8)! {
    let target = tight_text(allocator, file, operand)?;
    defer target.deinit();
    const stored_parts: [6][]const u8 = [ target.items, " = (", target.items, " ", sign, " 1) | 0" ];
    let stored = concat_parts(allocator, &stored_parts)?;
    let advice = stored;
    if (back := back_opt) {
        if (!is_value_dropped(file, step)) {
            errdefer advice.deinit();
            const back_parts: [5][]const u8 = [ "((", advice.items, ") ", back, " 1) | 0" ];
            let wrapped = concat_parts(allocator, &back_parts)?;
            advice.deinit();
            advice = wrapped;
        }
    }
    if (stands_where_any_expression_may(file, step)) {
        return advice;
    }
    defer advice.deinit();
    return parenthesized(allocator, advice.items);
}

fn is_value_dropped(file: auto, expression: ExprId): bool {
    switch (file.bound.parent_of_expr(expression)) {
        .Stmt statement => {
            switch (file.hir.stmtAt(statement).kind) {
                .Expr => return true,
                .For f => return f.update == expression,
                else => return false,
            }
        }
        .Expr parent => {
            switch (file.hir.exprAt(parent).kind) {
                .Binary b => return b.op == .Comma && (b.left == expression || is_value_dropped(file, parent)),
                .Unary u => return u.op == .Void,
                else => return false,
            }
        }
        else => return false,
    }
}

fn stands_where_any_expression_may(file: auto, expression: ExprId): bool {
    if (file.hir.is_parenthesized(expression)) return true;
    const parent = switch (file.bound.parent_of_expr(expression)) {
        .Expr p => p,
        else => return true,
    };
    switch (file.hir.exprAt(parent).kind) {
        .Index idx => return idx.index == expression,
        .Assign a => return a.value == expression,
        .Cond c => return c.test != expression,
        .Call call => return file.hir.callAt(call).callee != expression,
        .New call => return file.hir.callAt(call).callee != expression,
        .Binary b => return b.op == .Comma,
        .Array => return true,
        .Template => return true,
        else => return false,
    }
}

fn advice_text(allocator: std.mem.Allocator, file: auto, stored: ExprId): std.array_list.Managed(u8)! {
    switch (file.hir.exprAt(stored).kind) {
        .Assign a => {
            if (op := a.op) {
                if (op == .Mul) {
                    let target = tight_text(allocator, file, a.target)?;
                    defer target.deinit();
                    let val = argument_text(allocator, file, a.value)?;
                    defer val.deinit();
                    const parts: [6][]const u8 = [ target.items, " = Math.imul(", target.items, ", ", val.items, ")" ];
                    return concat_parts(allocator, &parts);
                }
                let target = tight_text(allocator, file, a.target)?;
                defer target.deinit();
                let val = tight_text(allocator, file, a.value)?;
                defer val.deinit();
                const op_str = operator_text(op);
                const parts: [8][]const u8 = [ target.items, " = (", target.items, " ", op_str, " ", val.items, ") | 0" ];
                return concat_parts(allocator, &parts);
            }
        }
        .Unary u => {
            if (u.op == .PreInc || u.op == .PostInc) {
                const back: ([]const u8)? = if (u.op == .PostInc) "-" else null;
                return step_advice(allocator, file, stored, u.operand, "+", back);
            }
            if (u.op == .PreDec || u.op == .PostDec) {
                const back: ([]const u8)? = if (u.op == .PostDec) "+" else null;
                return step_advice(allocator, file, stored, u.operand, "-", back);
            }
        }
        .Binary b => {
            if (b.op == .Mul) {
                let left = argument_text(allocator, file, b.left)?;
                defer left.deinit();
                let right = argument_text(allocator, file, b.right)?;
                defer right.deinit();
                const parts: [5][]const u8 = [ "Math.imul(", left.items, ", ", right.items, ")" ];
                return concat_parts(allocator, &parts);
            }
        }
        else => {}
    }
    let tight = tight_text(allocator, file, stored)?;
    defer tight.deinit();
    const fallback: [2][]const u8 = [ tight.items, " | 0" ];
    return concat_parts(allocator, &fallback);
}

fn describe_flowing_expression(
    allocator: std.mem.Allocator,
    file: auto,
    stored: ExprId,
): Int32FlowValue! {
    let text_buf = std.array_list.Managed(u8).init(allocator);
    errdefer text_buf.deinit();
    text_buf.appendSlice(text_of(file, stored))?;
    let advice = advice_text(allocator, file, stored)?;
    return Int32FlowValue{
        .Expression = Int32FlowExpr{
            start: file.range_of_expr(stored).start,
            text: text_buf,
            advice: advice,
            is_any: is_any_expr(file, stored),
        },
    };
}

fn add_int32_flow(
    file: auto,
    position: u32,
    move subject: std.array_list.Managed(u8),
    move value: Int32FlowValue,
) {
    file.diagnostics.add_int32_flow(Int32Flow{
        file: file.file,
        position: position,
        subject: subject,
        value: value,
    });
}

fn owes_proof(position: DeclaredType): bool {
    return position.flags.is_int32_promise();
}

pub fn describe_int32_flow(
    allocator: std.mem.Allocator, func: auto, position: DeclaredType, stored_opt: ExprId?, construct: Construct,
)! {
    if (!owes_proof(position) || stored_opt == null) return;
    const stored = stored_opt.?;
    const at = func.position();
    let subject_opt: (std.array_list.Managed(u8))? = null;
    switch (construct) {
        .Assertion => {
            let s = std.array_list.Managed(u8).init(allocator);
            errdefer s.deinit();
            s.appendSlice("This expression")?;
            subject_opt = s;
        }
        else => subject_opt = text_of_position_around(allocator, func.file, stored)?,
    }
    let subject = std.array_list.Managed(u8).init(allocator);
    if (s := subject_opt) {
        subject = s;
    } else {
        errdefer subject.deinit();
        subject.appendSlice("The value")?;
    }
    errdefer subject.deinit();
    let value = describe_flowing_expression(allocator, func.file, stored)?;
    add_int32_flow(func.file, at, move subject, move value);
}

pub fn describe_int32_result(allocator: std.mem.Allocator, func: auto, position: DeclaredType, returned_opt: ExprId?)! {
    if (!owes_proof(position) || returned_opt == null) return;
    const at = func.position();
    let subject = result_text(allocator, func.file, func.key)?;
    errdefer subject.deinit();
    let value = describe_flowing_expression(allocator, func.file, returned_opt.?)?;
    add_int32_flow(func.file, at, move subject, move value);
}

pub fn describe_int32_flow_into_binding(
    allocator: std.mem.Allocator, func: auto, position: DeclaredType, symbol: SymbolId, stored_opt: ExprId?,
)! {
    if (!owes_proof(position)) return;
    const at = func.position();
    let subject = binding_text(allocator, func.file, symbol)?;
    errdefer subject.deinit();
    let value: Int32FlowValue = undefined;
    if (stored := stored_opt) {
        value = describe_flowing_expression(allocator, func.file, stored)?;
    } else {
        let pat_buf = std.array_list.Managed(u8).init(allocator);
        errdefer pat_buf.deinit();
        pat_buf.appendSlice(name_text(func.file, func.file.bound.symbol(symbol).name))?;
        value = Int32FlowValue{ .PatternTarget = pat_buf };
    }
    add_int32_flow(func.file, at, move subject, move value);
}

pub fn describe_int32_flow_into_member(
    allocator: std.mem.Allocator, func: auto, position: DeclaredType, access: ExprId, stored_opt: ExprId?,
)! {
    if (!owes_proof(position)) return;
    const at = func.position();
    const subject_opt = member_text(allocator, func.file, access)?;
    if (subject_opt == null) return;
    let subject = subject_opt.?;
    errdefer subject.deinit();
    let value: Int32FlowValue = undefined;
    if (stored := stored_opt) {
        value = describe_flowing_expression(allocator, func.file, stored)?;
    } else {
        let pat_buf = std.array_list.Managed(u8).init(allocator);
        errdefer pat_buf.deinit();
        pat_buf.appendSlice(text_of(func.file, access))?;
        value = Int32FlowValue{ .PatternTarget = pat_buf };
    }
    add_int32_flow(func.file, at, move subject, move value);
}

pub fn describe_int32_argument(
    allocator: std.mem.Allocator, func: auto, at: u32, position: DeclaredType,
    callee: FunctionRef, index: usize, stored_opt: ExprId?,
)! {
    if (!owes_proof(position)) return;
    const parameters = func.file.queries.files().hir(callee.file).fnAt(callee.function).params;
    let cur: usize = 0;
    let param_opt: ParamId? = null;
    for (p of parameters.iter()) {
        if (cur == index) { param_opt = p; break; }
        cur += 1;
    }
    if (param_opt == null) return;
    let subject = parameter_text(allocator, func.file, callee, param_opt.?)?;
    errdefer subject.deinit();
    let value: Int32FlowValue = if (stored := stored_opt)
        describe_flowing_expression(allocator, func.file, stored)?
    else Int32FlowValue{ .SpreadArgument = undefined };
    add_int32_flow(func.file, at, move subject, move value);
}
