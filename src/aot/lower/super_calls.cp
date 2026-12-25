// Source: bun-v1.5.0 src/aot/lower/super_calls.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_types from "../ir/types.cp";
import kh_table from "../known_helpers/table.cp";
import kh_published from "../known_helpers/published.cp";
import kh_resolve from "../known_helpers/resolve.cp";
import member_mod from "./member.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const BlockId = ir_ids.BlockId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const WellKnownSymbol = ir_pkeys.WellKnownSymbol;
pub const TypeTable = ir_types.TypeTable;
pub const Helper = kh_table.Helper;
pub const Shape = kh_published.Shape;
pub const PropertyName = member_mod.PropertyName;

pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub union(enum) SuperHolder {
    Variable: SymbolId,
    Nothing,
}

pub struct PlainSuperParent {
    parent: FunctionRef,
    check: ExprId?,
}

pub struct CheckOfClass {
    call: ExprId,
    above: ValueId,
}

pub union(enum) ArgumentsOfParent {
    Values: std.array_list.Managed(ValueId),
    List: ValueId,

    ~init() {
        switch (_) {
            .Values *vals => vals.deinit(),
            .List => {}
        }
    }
}

fn find_holder_of_super_call(file: auto, call: ExprId, ctor: FnId): SuperHolder? {
    const hir = file.hir;
    const bound = file.bound;
    let holder: SymbolId? = null;
    let value = call;
    let statement: StmtId = 0;
    while (true) {
        switch (bound.parent_of_expr(value)) {
            .Expr user => switch (hir.exprAt(user).kind) {
                .Assign a => {
                    if (a.op != null || a.value != value || holder != null || value != call) return null;
                    let symbol: SymbolId = 0;
                    switch (bound.binding(a.target)) { .Symbol s => symbol = s, else => return null }
                    if (hir.exprAt(a.target).kind != .Ident) return null;
                    if (bound.stores_to(symbol).len != 1 || bound.is_visible_to_eval(symbol)) return null;
                    holder = symbol;
                    value = user;
                }
                .Binary b => {
                    if (b.op == .Comma && holder != null) { value = user; } else return null;
                }
                else => return null,
            },
            .VarInit declaration => {
                if (value != call) return null;
                const pattern = hir.varDeclAt(declaration).pat;
                if (hir.patAt(pattern).kind != .Ident) return null;
                const symbol = bound.declared_symbol(.{ Var: pattern }).some() ?? return null;
                if (bound.stores_to(symbol).len != 0 || bound.is_visible_to_eval(symbol)) return null;
                holder = symbol;
                statement = bound.statement_of_expr(call) ?? return null;
                break;
            }
            .Stmt stmt => { statement = stmt; break; }
            else => return null,
        }
    }
    if (!bound.parent_of_stmt(statement).is_fn_body(ctor)) return null;
    switch (hir.stmtAt(statement).kind) {
        .Return returned => { if (holder != null || returned != call) return null; }
        .Expr, .Var => { if (holder == null) return null; }
        else => return null,
    }
    const start = hir.stmtAt(statement).start;
    const returns = bound.fn_returns(ctor);
    let idx: u32 = 0;
    while (idx < returns.len) : (idx += 1) {
        if (hir.stmtAt(bound.id_at(returns, @as(usize, idx))).start < start) return null;
    }
    return if (sym := holder) SuperHolder{ Variable: sym } else SuperHolder.Nothing;
}

fn calls_helper(file: auto, call: ExprId, helper: Helper): bool {
    return switch (file.hir.exprAt(call).kind) {
        .Call site => blk: {
            const input = file.resolve_known_call_input();
            if (callee := kh_resolve.resolve_callee(&input, file.file, file.hir.callAt(site).callee)) {
                if (h := callee.helper(file.inputs.known_helpers)) break :blk h == helper;
            }
            break :blk false;
        },
        else => false,
    };
}

fn names_super_holder(hir: auto, bound: auto, call: ExprId, holder: SuperHolder, value: ExprId): bool {
    return switch (holder) {
        .Variable symbol => hir.exprAt(value).kind == .Ident && bound.binding(value).is_symbol(symbol),
        .Nothing => value == call,
    };
}

fn is_return_answer(file: auto, call: ExprId, holder: SuperHolder, statement: StmtId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let raw_val: ExprId = 0;
    switch (hir.stmtAt(statement).kind) { .Return v => raw_val = v, else => return false }
    if (hir.is_expr_none(raw_val)) return false;
    const value = hir.skip_type_assertions(raw_val);
    if (names_super_holder(hir, bound, call, holder, value)) return true;
    return switch (hir.exprAt(value).kind) {
        .Call site => blk: {
            const args = hir.callAt(site).args;
            break :blk args.len == 2
                && names_super_holder(hir, bound, call, holder, hir.skip_type_assertions(hir.id_at(args, 0)))
                && calls_helper(file, value, Helper.PossibleConstructorReturn);
        },
        else => false,
    };
}

fn returns_answer_of_super_call(file: auto, call: ExprId, ctor: FnId, holder: SuperHolder): bool {
    const hir = file.hir;
    const bound = file.bound;
    switch (hir.fnAt(ctor).body) {
        .Block statements => {
            if (statements.len == 0) return false;
            if (!is_return_answer(file, call, holder, hir.id_at(statements, @as(usize, statements.len - 1)))) return false;
            const returns = bound.fn_returns(ctor);
            let idx: u32 = 0;
            while (idx < returns.len) : (idx += 1) {
                if (!is_return_answer(file, call, holder, bound.id_at(returns, @as(usize, idx)))) return false;
            }
            return true;
        }
        else => return false,
    }
}

fn is_check_of_class(file: auto, check: ExprId, receiver_expr: ExprId, written: auto): bool {
    const hir = file.hir;
    const bound = file.bound;
    let site_id: u32 = 0;
    switch (hir.exprAt(check).kind) { .Call s => site_id = s, else => return false }
    const site = hir.callAt(site_id);
    let statement: StmtId = 0;
    switch (bound.parent_of_expr(check)) { .Stmt s => statement = s, else => return false }
    if (site.args.len != 2 || hir.id_at(site.args, 0) != receiver_expr || hir.stmtAt(statement).kind != .Expr
        || !bound.parent_of_stmt(statement).is_fn_body(written.constructor) || hir.stmtAt(statement).start > hir.exprAt(written.this).pos)
    {
        return false;
    }
    const cls_expr = hir.skip_type_assertions(hir.id_at(site.args, 1));
    return bound.binding(cls_expr).is_symbol(written.name) && hir.exprAt(cls_expr).kind == .Ident && calls_helper(file, check, Helper.ClassCallCheck);
}

fn evaluates_text(file: auto, call: ExprId): bool {
    if (file.bound.eval_scope(call) != null) return true;
    return switch (file.hir.exprAt(call).kind) { .Call id => file.hir.is_settled_eval(id), else => false };
}

fn find_only_check_of_this(file: auto, written: auto): (ExprId?)? {
    const hir = file.hir;
    const bound = file.bound;
    const text = file.queries.text_of_function(hir, bound, written.constructor);
    const objects = file.queries.expressions_of_kind_in(file.file, .This, text);
    for (call_expr of file.queries.expressions_of_kind_in(file.file, .Call, text)) {
        if (evaluates_text(file, call_expr)) return null;
    }
    let check: ExprId? = null;
    for (object of objects) {
        if (object == written.this) continue;
        const fn_of = file.queries.function_of_this(hir, object);
        if (fn_of == null || fn_of.? != written.constructor) continue;
        let user: ExprId = 0;
        switch (bound.parent_of_expr(object)) { .Expr u => user = u, else => return null }
        if (check != null || !is_check_of_class(file, user, object, written)) return null;
        check = user;
    }
    return check;
}

fn is_plain_parent(file: auto, parent: FunctionRef): bool {
    const files = file.queries.files();
    const hir = files.hir(parent.file);
    const bound = files.bound(parent.file);
    if (!file.queries.may_be_constructor_function(hir, parent.function) || hir.fnAt(parent.function).body != .Block) return false;
    const text = file.queries.text_of_function(hir, bound, parent.function);
    if (file.queries.expressions_of_kind_in(parent.file, .NewTarget, text).len != 0) return false;
    for (call_expr of file.queries.expressions_of_kind_in(parent.file, .Call, text)) {
        if (bound.eval_scope(call_expr) != null || file.queries.find_super_call(hir, bound, call_expr) != null) return false;
    }
    return true;
}

fn find_plain_super_parent(file: auto, source: FunctionRef, call: ExprId, written: auto): PlainSuperParent? {
    if (source.function != written.constructor || source.file != file.file) return null;
    if (file.queries.constructor_function_shape(source) == null) return null;
    const holder = find_holder_of_super_call(file, call, written.constructor) ?? return null;
    if (!returns_answer_of_super_call(file, call, written.constructor, holder)) return null;
    const check = find_only_check_of_this(file, written) ?? return null;
    const parent_decl = file.queries.constructor_function_parent(source) ?? return null;
    switch (parent_decl) {
        .Declared decl => switch (decl) {
            .Function parent => { if (is_plain_parent(file, parent)) return PlainSuperParent{ parent: parent, check: check }; }
            else => {}
        },
        else => {}
    }
    return null;
}

fn find_answer_of_check(lowering: auto, check_opt: ExprId?): (ValueId?)? {
    if (check := check_opt) {
        if (known := lowering.check_of_class) {
            if (known.call == check) {
                return known.above;
            }
        }
        return null;
    }
    return @as(ValueId?, null);
}

fn emit_list_for_parent(lowering: auto, arguments: ArgumentsOfParent): ValueId {
    return switch (arguments) {
        .Values vals => blk: {
            let empty_holes: [0]u32 = undefined;
            break :blk lowering.builder.new_array(TypeTable.ANYTHING, empty_holes[0..0], vals.items);
        },
        .List list => list,
    };
}

pub fn lower_call_super(lowering: auto, call: ExprId, site: auto, callee: auto): ValueId? {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    let source: FunctionRef = undefined;
    switch (lowering.key) {
        .Source s => source = FunctionRef{ file: s.file, function: s.function },
        else => return null,
    }
    const written_opt = lowering.file.queries.find_super_call(hir, bound, call);
    if (written_opt == null) {
        return null;
    }
    const written = written_opt.?;
    let list_opt: ExprId? = null;
    switch (written.form) {
        .List l => list_opt = l,
        else => return null,
    }
    const shape_opt = lowering.shape_of_one_published_helper(callee);
    if (shape_opt == null || shape_opt.? != Shape.CallSuperConstructsParent) {
        return null;
    }
    const plain_opt = find_plain_super_parent(lowering.file, source, call, written);
    if (plain_opt == null) {
        return null;
    }
    const plain = plain_opt.?;
    const check_ans_opt = find_answer_of_check(lowering, plain.check);
    if (check_ans_opt == null) {
        return null;
    }

    let has_elements = false;
    let elements = std.array_list.Managed(ExprId).init(lowering.allocator);
    defer elements.deinit();
    if (list := list_opt) {
        switch (hir.exprAt(list).kind) {
            .Array arr => {
                let idx: u32 = 0;
                while (idx < arr.len) : (idx += 1) {
                    const elem = hir.id_at(arr, @as(usize, idx));
                    const k = hir.exprAt(elem).kind;
                    if (k == .Spread || k == .Missing) {
                        return null;
                    }
                    elements.append(elem) catch unreachable;
                }
                has_elements = true;
            }
            .Ident => {
                if (bound.binding(list) != .Arguments) {
                    return null;
                }
                has_elements = false;
            }
            else => return null,
        }
    } else {
        has_elements = true;
    }

    const receiver_val = lowering.lower_expression(hir.id_at(site.args, 0));
    const own_cls = lowering.lower_expression(hir.id_at(site.args, 1));
    let arguments: ArgumentsOfParent = undefined;
    if (has_elements) {
        let vals = std.array_list.Managed(ValueId).init(lowering.allocator);
        for (elem of elements.items) {
            vals.append(lowering.lower_expression(elem)) catch unreachable;
        }
        arguments = ArgumentsOfParent{ Values: vals };
    } else {
        arguments = ArgumentsOfParent{ List: lowering.lower_expression(hir.id_at(site.args, 2)) };
    }
    lowering.set_position(hir.exprAt(call).pos);
    lowering.file.known_helpers_lowered.calls += 1;
    const unexpected = lowering.create_block();
    const made = emit_construction_by_parent(lowering, receiver_val, own_cls, arguments, plain.parent, check_ans_opt.?, unexpected);
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    const made_args: [1]ValueId = [made];
    lowering.jump_with(join, made_args[0..]);

    lowering.continue_in(unexpected);
    let called: ValueId = undefined;
    if (site.args.len == 2) {
        const helper_args: [2]ValueId = [receiver_val, own_cls];
        called = lowering.emit_call_of_helper(call, site, helper_args[0..]);
    } else {
        const list_val = emit_list_for_parent(lowering, arguments);
        const helper_args: [3]ValueId = [receiver_val, own_cls, list_val];
        called = lowering.emit_call_of_helper(call, site, helper_args[0..]);
    }
    const expected = lowering.file.function_positions(written.constructor).receiver.ty;
    const typed_called = lowering.expect_type(called, expected);
    const called_args: [1]ValueId = [typed_called];
    lowering.jump_with(join, called_args[0..]);
    lowering.continue_in(join);
    return result;
}

pub fn lower_call_of_created_super(lowering: auto, call: ExprId, site: auto): ValueId? {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    let source: FunctionRef = undefined;
    switch (lowering.key) {
        .Source s => source = FunctionRef{ file: s.file, function: s.function },
        else => return null,
    }
    const written_opt = lowering.file.queries.find_super_call(hir, bound, call);
    if (written_opt == null) {
        return null;
    }
    const written = written_opt.?;
    let created: ExprId = 0;
    let list_opt: ExprId? = null;
    switch (written.form) {
        .List => return null,
        .Call c => created = c.created,
        .Apply a => {
            created = a.created;
            list_opt = a.list;
        }
    }
    if (list := list_opt) {
        if (bound.binding(list) != .Arguments) {
            return null;
        }
    }
    let creation: u32 = 0;
    switch (hir.exprAt(created).kind) {
        .Call c => creation = c,
        else => return null,
    }
    const input = lowering.file.resolve_known_call_input();
    const maker_opt = kh_resolve.resolve_callee(&input, lowering.file.file, hir.callAt(creation).callee);
    if (maker_opt == null) {
        return null;
    }
    const maker = maker_opt.?;
    const shape_opt = lowering.shape_of_one_published_helper(&maker);
    if (shape_opt == null || shape_opt.? != Shape.CreateSuperConstructsParent) {
        return null;
    }
    const known_fn_opt = lowering.file.inputs.known_helpers.function(maker.file, maker.functions[0].definition);
    if (known_fn_opt == null) {
        return null;
    }
    const known_fn = known_fn_opt.?;
    if (known_fn.functions.len != 2) {
        return null;
    }
    const made = known_fn.functions[1];
    const plain_opt = find_plain_super_parent(lowering.file, source, call, written);
    if (plain_opt == null) {
        return null;
    }
    const plain = plain_opt.?;
    const check_ans_opt = find_answer_of_check(lowering, plain.check);
    if (check_ans_opt == null) {
        return null;
    }

    const lowered = lowering.lower_call_operands(call, site);
    const func_val = lowered.callee.function;
    const builtin_id = if (list_opt == null) BuiltinId.FunctionPrototypeCall else BuiltinId.FunctionPrototypeApply;
    lowering.guard_builtin(func_val, builtin_id, lowered.slow_path);
    std.debug.assert(lowered.callee.receiver != null);
    const super_function = lowered.callee.receiver.?;
    lowering.guard_closure(super_function, maker.file, made, lowered.slow_path);
    const receiver_val = lowered.arguments[0];
    let arguments: ArgumentsOfParent = undefined;
    if (list_opt == null) {
        let vals = std.array_list.Managed(ValueId).init(lowering.allocator);
        vals.appendSlice(lowered.arguments[1..]) catch unreachable;
        arguments = ArgumentsOfParent{ Values: vals };
    } else {
        arguments = ArgumentsOfParent{ List: lowered.arguments[1] };
    }
    const name = lowering.file.bound.symbol(written.name).name;
    const own_cls = lowering.get_binding(.{ Symbol: written.name }, name);
    const result = emit_construction_by_parent(lowering, receiver_val, own_cls, arguments, plain.parent, check_ans_opt.?, lowered.slow_path);
    return lowering.finish_with_slow_path(lowered, result);
}

pub fn note_check_of_class(lowering: auto, check: ExprId) {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    let source: FunctionRef = undefined;
    switch (lowering.key) {
        .Source s => source = FunctionRef{ file: s.file, function: s.function },
        else => { return; }
    }
    if (source.file != lowering.file.file) return;
    const text = lowering.file.queries.text_of_function(hir, bound, source.function);
    for (call_expr of lowering.file.queries.expressions_of_kind_in(lowering.file.file, .Call, text)) {
        if (written := lowering.file.queries.find_super_call(hir, bound, call_expr)) {
            if (written.constructor == source.function) {
                note_check_of_class_for_call(lowering, source, call_expr, written, check);
                return;
            }
        }
    }
}

fn note_check_of_class_for_call(lowering: auto, source: FunctionRef, found_call: ExprId, written: auto, check: ExprId) {
    const bound = lowering.file.bound;
    const plain = find_plain_super_parent(lowering.file, source, found_call, written) ?? return;
    if (plain.check == null || plain.check.? != check) return;

    const name = bound.symbol(written.name).name;
    const own_cls = lowering.get_binding(.{ Symbol: written.name }, name);
    const answer = lowering.builder.create_variable(null);
    const undef = lowering.builder.@"undefined"();
    lowering.builder.write_variable(answer, undef);
    const done = lowering.create_block();
    const get_prototype = lowering.emit_builtin_itself(BuiltinId.ObjectGetPrototypeOf);
    const own_args: [1]ValueId = [own_cls];
    const above = lowering.emit_call(get_prototype, null, own_args[0..]);
    lowering.guard_closure(above, plain.parent.file, plain.parent.function, done);
    const above_args: [1]ValueId = [above];
    const base = lowering.emit_call(get_prototype, null, above_args[0..]);
    lowering.guard_builtin(base, BuiltinId.FunctionPrototype, done);
    const has_instance_key = PropertyName{ Constant: lowering.file.symbol_key(WellKnownSymbol.HasInstance) };
    const has_instance = lowering.emit_name_value(has_instance_key);
    const has_own = lowering.emit_locked_builtin(BuiltinId.ObjectPrototypeHasOwnProperty);
    const targets: [2]ValueId = [own_cls, above];
    const hi_args: [1]ValueId = [has_instance];
    for (cls_val of targets) {
        const is_own = lowering.emit_call(has_own, cls_val, hi_args[0..]);
        lowering.go_on_if(is_own, false, done);
    }
    lowering.builder.write_variable(answer, above);
    lowering.jump(done);
    lowering.continue_in(done);
    const final_above = lowering.builder.read_variable(answer);
    lowering.check_of_class = CheckOfClass{ call: check, above: final_above };
}

fn emit_construction_by_parent(
    lowering: auto,
    receiver_val: ValueId,
    own_cls: ValueId,
    arguments: ArgumentsOfParent,
    parent: FunctionRef,
    check: ValueId?,
    unexpected: BlockId,
): ValueId {
    const get_prototype = lowering.emit_builtin_itself(BuiltinId.ObjectGetPrototypeOf);
    const own_args: [1]ValueId = [own_cls];
    const above = lowering.emit_call(get_prototype, null, own_args[0..]);
    const raw_new_target = lowering.get_new_target();
    const on_undefined = lowering.split_on_type(raw_new_target, TypeTable.UNDEFINED);
    lowering.builder.switch_to(on_undefined.taken);
    lowering.jump(unexpected);
    lowering.continue_in(on_undefined.not_taken);
    const new_target = on_undefined.not_taken_value;
    if (checked := check) {
        const is_checked = lowering.builder.strict_eq(above, checked);
        lowering.emit_guard(is_checked, unexpected);
    }
    lowering.guard_closure(above, parent.file, parent.function, unexpected);

    const recv_args: [1]ValueId = [receiver_val];
    const prototype = lowering.emit_call(get_prototype, null, recv_args[0..]);
    const ctor_name = PropertyName{ Constant: lowering.file.name_key(lowering.file.known_constructor_atom()) };
    const ctor_val = lowering.emit_get(prototype, ctor_name);
    const otherwise = lowering.create_block();
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    const is_constructed = lowering.builder.strict_eq(ctor_val, new_target);
    lowering.emit_guard(is_constructed, otherwise);
    const proto_name = PropertyName{ Constant: lowering.file.name_key(lowering.file.known_prototype_atom()) };
    const prototype_of_made = lowering.emit_get(new_target, proto_name);
    const is_same = lowering.builder.strict_eq(prototype_of_made, prototype);
    lowering.emit_guard(is_same, otherwise);

    let answered: ValueId = undefined;
    switch (arguments) {
        .Values vals => answered = lowering.emit_call(above, receiver_val, vals.items),
        .List list => {
            const apply = lowering.emit_builtin_itself(BuiltinId.FunctionPrototypeApply);
            const apply_args: [2]ValueId = [receiver_val, list];
            answered = lowering.emit_call(apply, above, apply_args[0..]);
        }
    }
    const on_object = lowering.split_on_type(answered, TypeTable.OBJECT);
    lowering.continue_in(on_object.taken);
    const obj_args: [1]ValueId = [on_object.taken_value];
    lowering.jump_with(join, obj_args[0..]);
    lowering.continue_in(on_object.not_taken);
    const fallback_args: [1]ValueId = [receiver_val];
    lowering.jump_with(join, fallback_args[0..]);

    lowering.continue_in(otherwise);
    const list_val = emit_list_for_parent(lowering, arguments);
    const reflect_args: [3]ValueId = [above, list_val, ctor_val];
    const made = lowering.emit_builtin_call(BuiltinId.ReflectConstruct, reflect_args[0..]);
    const made_args: [1]ValueId = [made];
    lowering.jump_with(join, made_args[0..]);
    lowering.continue_in(join);
    return result;
}
