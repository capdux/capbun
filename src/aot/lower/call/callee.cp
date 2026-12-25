// Source: bun-v1.5.0 src/aot/lower/call/callee.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_ids from "../../ir/ids.cp";
import chain_mod from "../expression/chain.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const BlockId = ir_ids.BlockId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;

pub const Atom = u32;
pub const ExprId = u32;

pub const LONGEST_WRITTEN_PATH: usize = 80;

pub struct Callee {
    function: ValueId,
    receiver: ValueId? = null,
    key: PropertyKeyId? = null,
    name: StringId? = null,

    static fn without_key(function: ValueId, receiver: ValueId?, name: StringId?): Callee {
        return Callee{
            function: function,
            receiver: receiver,
            key: null,
            name: name,
        };
    }
}

pub fn leave_chain_if_nullish(
    lowering: auto,
    site: auto,
    function: ValueId,
    exit: BlockId?,
): ValueId {
    return switch (site.chain) {
        .Start => lowering.branch_if_expression_nullish(site.callee, function, exit.?),
        .No, .Continue => function,
    };
}

pub fn lower_callee(
    lowering: auto,
    callee: ExprId,
    exit: BlockId?,
    expected: BuiltinId?,
    member_mod: auto,
    quoted_mod: auto,
): Callee {
    const hir = lowering.file.hir;
    const inner = lowering.file.skip_type_syntax(callee);
    const is_parenthesized = hir.expr_flags(inner).contains(.PARENTHESIZED);
    let lowered = switch (lowering.file.decisions().decision(inner)) {
        .Unknown => if (chain_mod.is_chain_root(lowering.file, inner) && (exit == null || is_parenthesized))
            lower_chain_callee(lowering, inner, member_mod, quoted_mod)
        else
            lower_callee_with_exit(lowering, callee, inner, exit, member_mod, quoted_mod),
        .GlobalPath path => blk: {
            lowering.set_position(hir.exprAt(inner).pos);
            break :blk lower_global_path_callee(lowering, inner, path);
        },
        .Constant, .Data, .DeferredData => Callee.without_key(lowering.lower_expression(inner), null, null),
    };
    if (builtin_val := expected) {
        lowered.function = lowering.expect_builtin(lowered.function, builtin_val);
    }
    return lowered;
}

fn lower_global_path_callee(lowering: auto, inner: ExprId, path: []const Atom): Callee {
    const last = lowering.lower_global_path_holder(path);
    const name = lowering.file.intern_atom(last.name);
    if (builtin_val := find_locked_builtin(lowering.file, inner)) {
        return Callee.without_key(lowering.emit_locked_builtin(builtin_val), last.holder, name);
    }
    let function: ValueId = undefined;
    let key_opt: PropertyKeyId? = null;
    if (holder := last.holder) {
        const key = lowering.file.atom_key(last.name);
        function = lowering.emit_get(holder, lowering.make_constant_property_name(key));
        key_opt = key;
    } else {
        function = lowering.emit_free_name_get(last.name, false);
    }
    return Callee{
        function: lowering.expect_resolved_path(inner, function),
        receiver: last.holder,
        key: key_opt,
        name: name,
    };
}

fn lower_chain_callee(
    lowering: auto,
    inner: ExprId,
    member_mod: auto,
    quoted_mod: auto,
): Callee {
    const own_exit = lowering.create_block();
    const join = lowering.create_block();
    const function_variable = lowering.builder.create_variable(null);
    const receiver_variable = lowering.builder.create_variable(null);

    const lowered = lower_callee_with_exit(lowering, inner, inner, own_exit, member_mod, quoted_mod);
    const receiver = lowered.receiver ?? lowering.builder.@"undefined"();
    lowering.builder.write_variable(function_variable, lowered.function);
    lowering.builder.write_variable(receiver_variable, receiver);
    lowering.jump(join);

    lowering.continue_in(own_exit);
    const undef = lowering.builder.@"undefined"();
    lowering.builder.write_variable(function_variable, undef);
    lowering.builder.write_variable(receiver_variable, undef);
    lowering.jump(join);

    lowering.continue_in(join);
    const function = lowering.builder.read_variable(function_variable);
    const joined_receiver = lowering.builder.read_variable(receiver_variable);
    return Callee.without_key(function, joined_receiver, lowered.name);
}

fn lower_callee_with_exit(
    lowering: auto,
    callee: ExprId,
    inner: ExprId,
    exit: BlockId?,
    member_mod: auto,
    quoted_mod: auto,
): Callee {
    const hir = lowering.file.hir;
    if (module_expr := lowering.file.find_module_printed_as_require(inner)) {
        return lower_module_require_callee(lowering, inner, module_expr, exit, member_mod, quoted_mod);
    }
    if (mk := hir.member_key(inner)) {
        return lower_member_callee(lowering, inner, mk.obj, mk.member_key, exit, member_mod, quoted_mod);
    }
    return lower_plain_callee(lowering, callee, inner, exit, quoted_mod);
}

fn lower_module_require_callee(
    lowering: auto,
    access: ExprId,
    module_expr: ExprId,
    exit: BlockId?,
    member_mod: auto,
    quoted_mod: auto,
): Callee {
    return switch (lowering.file.body_form()) {
        .NotCommonJs, .Plain => blk: {
            lowering.set_position(lowering.file.hir.exprAt(module_expr).pos);
            const function = lowering.get_commonjs_variable(.Require);
            const name = lowering.file.intern_atom(lowering.file.known_require_atom());
            break :blk Callee.without_key(function, null, name);
        },
        .Wrapped => blk: {
            const name = find_callee_name(lowering.file, access, quoted_mod);
            break :blk lower_ordinary_member_callee(lowering, access, exit, name, member_mod);
        },
    };
}

fn lower_member_callee(
    lowering: auto,
    access: ExprId,
    object: ExprId,
    member_key: auto,
    exit: BlockId?,
    member_mod: auto,
    quoted_mod: auto,
): Callee {
    const hir = lowering.file.hir;
    const name = find_callee_name(lowering.file, access, quoted_mod);
    if (builtin_val := find_locked_builtin(lowering.file, access)) {
        const receiver = lowering.lower_expression(object);
        return Callee.without_key(lowering.emit_locked_builtin(builtin_val), receiver, name);
    }
    switch (hir.exprAt(object).kind) {
        .Super => {
            const receiver = lowering.get_this();
            const reference = lowering.lower_reference(access, .AtAccess);
            lowering.set_position(hir.exprAt(access).pos);
            return Callee.without_key(lowering.get_reference(reference), receiver, name);
        }
        else => {},
    }
    switch (member_key) {
        .PrivateName => {
            const base = lowering.lower_member_base(access, object, exit);
            return Callee.without_key(lowering.emit_private_get(base, access), base, name);
        }
        else => {},
    }
    const is_given_namespace = lowering.file.passes_namespace_to(access);
    if (is_given_namespace && lowering.file.is_awaited_import(object)) {
        return lower_ordinary_member_callee(lowering, access, exit, name, member_mod);
    }
    if (function := lowering.lower_namespace_member(access)) {
        const receiver = if (is_given_namespace)
            lowering.lower_namespace_receiver(object)
        else
            lowering.builder.@"undefined"();
        return Callee.without_key(function, receiver, name);
    }
    if (behind := lowering.lower_member_behind_getters(access)) {
        return Callee.without_key(behind.function, behind.receiver, name);
    }
    if (function := lowering.lower_export_member(access)) {
        const receiver = lowering.lower_export_receiver(access);
        return Callee.without_key(function, receiver, name);
    }
    const modules = lowering.file.inputs.modules;
    if (modules.answer_member(lowering.file.file, access) != null) {
        const receiver = lowering.lower_member_base(access, object, exit);
        const function = lower_callee_of_answer(lowering, access, receiver);
        return Callee.without_key(function, receiver, name);
    }
    if (constant := lowering.file.find_enum_member_read(access)) {
        if (member := lowering.file.find_member_of_loaded_module(access)) {
            lowering.check_member_root(member);
        }
        return Callee.without_key(lowering.emit_constant(constant), null, name);
    }
    return lower_ordinary_member_callee(lowering, access, exit, name, member_mod);
}

fn lower_callee_of_answer(lowering: auto, access: ExprId, base: ValueId?): ValueId {
    const pair = lowering.lower_member_of_answer_below(access, base);
    const modules = lowering.file.inputs.modules;
    const file_id = lowering.file.file;
    let wraps_unmarked = false;
    if (member := modules.answer_member(file_id, access)) {
        if (holder := modules.holder_of_answer(file_id, member.holder)) {
            wraps_unmarked = holder.copy.wraps_unmarked_answer;
        }
    }
    if (!wraps_unmarked) {
        lowering.insert_callee_read_on_answer(pair.function, pair.on_answer);
    }
    return pair.function;
}

fn find_member_of_answer_behind_number(lowering: auto, callee: ExprId): ExprId? {
    const hir = lowering.file.hir;
    switch (hir.exprAt(callee).kind) {
        .Binary bin => {
            if (bin.op != .Comma) {
                return null;
            }
            const left = lowering.file.skip_type_syntax(bin.left);
            const access = lowering.file.skip_type_syntax(bin.right);
            const is_number = switch (hir.exprAt(left).kind) {
                .Number => true,
                else => false,
            };
            if (is_number && lowering.file.inputs.modules.answer_member(lowering.file.file, access) != null) {
                return access;
            }
            return null;
        }
        else => return null,
    }
}

fn lower_ordinary_member_callee(
    lowering: auto,
    access: ExprId,
    exit: BlockId?,
    name: StringId?,
    member_mod: auto,
): Callee {
    const operands = member_mod.lower_member_operands(lowering, access, exit);
    const raw_function = member_mod.emit_member_read(lowering, access, operands.base, operands.property);
    const function = lowering.expect_resolved_path(access, raw_function);
    return Callee{
        function: function,
        receiver: operands.base,
        key: operands.property.key_operands().key,
        name: name,
    };
}

fn find_name_behind_choice_of_build(lowering: auto, callee: ExprId): ExprId? {
    const file = lowering.file;
    const written = file.skip_to_written_use(callee);
    const scope = file.bound.dynamic_lookup_scope_expr(written);
    if (written != callee && scope != null) {
        return written;
    }
    return null;
}

fn lower_callee_chosen_by_build(
    lowering: auto,
    choice: ExprId,
    written: ExprId,
    quoted_mod: auto,
): Callee {
    const name = find_callee_name(lowering.file, written, quoted_mod);
    const join = lowering.create_block();
    const function_variable = lowering.builder.create_variable(null);
    const receiver_variable = lowering.builder.create_variable(null);
    lowering.lower_conditional_callee_arms(choice, function_variable, receiver_variable, join);
    lowering.continue_in(join);
    const function = lowering.builder.read_variable(function_variable);
    const receiver = lowering.builder.read_variable(receiver_variable);
    return Callee.without_key(function, receiver, name);
}

fn lower_plain_callee(
    lowering: auto,
    callee: ExprId,
    inner: ExprId,
    exit: BlockId?,
    quoted_mod: auto,
): Callee {
    const hir = lowering.file.hir;
    if (access := find_member_of_answer_behind_number(lowering, inner)) {
        const function = lower_callee_of_answer(lowering, access, null);
        return Callee.without_key(function, null, null);
    }
    if (written := find_name_behind_choice_of_build(lowering, inner)) {
        return lower_callee_chosen_by_build(lowering, inner, written, quoted_mod);
    }
    const is_ident = switch (hir.exprAt(inner).kind) {
        .Ident => true,
        else => false,
    };
    if (!is_ident) {
        const name: StringId? = switch (hir.exprAt(inner).kind) {
            .Await => find_callee_name(lowering.file, inner, quoted_mod),
            .Binary bin => if (bin.op == .Comma)
                if (written := lowering.file.written_name_of_hoisted_import(bin.right))
                    lowering.file.intern_bytes(written)
                else
                    null
            else
                null,
            else => null,
        };
        return Callee.without_key(lowering.lower_chain_base(callee, exit), null, name);
    }

    const name = find_callee_name(lowering.file, inner, quoted_mod);
    if (builtin_val := find_locked_builtin(lowering.file, inner)) {
        return Callee.without_key(lowering.emit_locked_builtin(builtin_val), null, name);
    }
    // Where the engine parses the string itself, it reports a name that is called behind it.
    const pos = if (lowering.file.is_in_known_evaluation(inner))
        hir.exprAt(inner).end
    else
        hir.exprAt(inner).pos;
    lowering.set_position(pos);
    const pair = lowering.lower_identifier_callee(inner);
    return Callee.without_key(pair.function, pair.receiver, name);
}

pub fn find_callee_name(file: auto, callee: ExprId, quoted_mod: auto): StringId? {
    const hir = file.hir;
    const inner = file.skip_type_syntax(callee);
    if (written := file.written_name_of_hoisted_import(inner)) {
        return file.intern_bytes(written);
    }
    switch (hir.exprAt(inner).kind) {
        .Ident name => {
            if (is_ascii_bytes(file.queries.atom_bytes(name))) {
                return file.intern_binding_name(file.bound.binding(inner), name);
            }
        }
        else => {},
    }

    let path = file.take_written_path();
    path.clearRetainingCapacity();
    const outside_chain = is_called_outside_chain(file, inner);
    const written_opt: StringId? = if (append_written_path(file, inner, outside_chain, &path, quoted_mod))
        file.intern_bytes(path.items)
    else
        null;
    file.restore_written_path(path);
    if (written_opt != null) {
        return written_opt;
    }

    if (mk := hir.member_key(inner)) {
        return switch (mk.member_key) {
            .Name name => file.intern_atom(name),
            .PrivateName name => blk: {
                const text = file.name_shown_at(inner, name);
                break :blk file.intern_bytes(text);
            },
            .Computed => null,
        };
    }
    return null;
}

fn is_ascii_bytes(bytes: []const u8): bool {
    for (b of bytes) {
        if (b >= 0x80) {
            return false;
        }
    }
    return true;
}

fn is_called_outside_chain(file: auto, callee: ExprId): bool {
    const hir = file.hir;
    let operand = callee;
    while (true) {
        const around = switch (file.bound.parent_of_expr(operand)) {
            .Expr e => e,
            else => break,
        };
        if (hir.type_assertion_operand(around) == operand) {
            operand = around;
            continue;
        }
        switch (hir.exprAt(around).kind) {
            .Call site => {
                const call = hir.callAt(site);
                return call.callee == operand && call.chain == .No;
            }
            else => break,
        }
    }
    return false;
}

pub fn append_written_path(
    file: auto,
    expression: ExprId,
    has_parent_outside_chain: bool,
    path: auto,
    quoted_mod: auto,
): bool {
    const hir = file.hir;
    const inner = file.skip_type_syntax(expression);
    if (written := file.written_name_of_hoisted_import(inner)) {
        path.appendSlice(written);
        return path.items.len <= LONGEST_WRITTEN_PATH;
    }
    if (file.append_short_name_of_export(inner, path)) {
        return path.items.len <= LONGEST_WRITTEN_PATH;
    }
    const wraps = switch (hir.exprAt(inner).kind) {
        .Dot d => chain_mod.is_link_in_brackets(d.chain, has_parent_outside_chain),
        .Index idx => chain_mod.is_link_in_brackets(idx.chain, has_parent_outside_chain),
        else => false,
    };
    if (wraps) {
        path.append('(');
    }
    switch (hir.exprAt(inner).kind) {
        .Ident name => file.append_identifier(inner, name, path),
        .This => path.appendSlice("this"),
        .Super => path.appendSlice("super"),
        .ImportMeta => path.appendSlice("import.meta"),
        .Await initial_awaited => {
            path.appendSlice("(await ");
            let awaited = initial_awaited;
            while (true) {
                switch (hir.exprAt(file.skip_type_syntax(awaited)).kind) {
                    .Await next => {
                        path.appendSlice("await ");
                        awaited = next;
                    }
                    else => break,
                }
            }
            if (!append_written_path(file, awaited, false, path, quoted_mod)) {
                return false;
            }
            path.append(')');
        }
        .Dot d => {
            if (!append_written_path(file, d.obj, d.chain == .No, path, quoted_mod)) {
                return false;
            }
            const shown = file.name_shown_at(inner, d.name);
            const name_bytes = file.queries.atom_bytes(d.name);
            if (hir.is_name_resolved_by_transpiler(inner, name_bytes)) {
                path.appendSlice(if (d.chain == .Start) "?." else ".");
                quoted_mod.append_printed_name(shown, path);
            } else {
                path.appendSlice(if (d.chain == .Start) "?.[" else "[");
                quoted_mod.append_printed_string(name_bytes, path);
                path.append(']');
            }
        }
        .Index idx => {
            if (!append_written_path(file, idx.obj, idx.chain == .No, path, quoted_mod)) {
                return false;
            }
            path.appendSlice(if (idx.chain == .Start) "?.[" else "[");
            const handled = switch (hir.exprAt(idx.index).kind) {
                .Ident key => blk: {
                    file.append_identifier(idx.index, key, path);
                    break :blk true;
                },
                .Number key => blk: {
                    const num = hir.numbers[key];
                    if (std.math.isFinite(num)) {
                        quoted_mod.append_printed_number(num, path);
                        break :blk true;
                    }
                    break :blk false;
                },
                else => false,
            };
            if (!handled) {
                switch (hir.index_member_key(idx.index)) {
                    .Name key => quoted_mod.append_printed_string(file.queries.atom_bytes(key), path),
                    else => return false,
                }
            }
            path.append(']');
        }
        else => return false,
    }
    if (wraps) {
        path.append(')');
    }
    return path.items.len <= LONGEST_WRITTEN_PATH;
}

pub fn find_locked_builtin(file: auto, expression: ExprId): BuiltinId? {
    if (resolved := file.builtins.of_pure_expr(expression)) {
        return switch (resolved) {
            .Builtin path => path.locked_builtin(),
            .DynamicGlobal, .Intrinsic => null,
        };
    }
    return null;
}
