// Source: bun-v1.5.0 src/aot/lower/call/evaluated_text.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import ir_ids from "../../ir/ids.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const BlockId = ir_ids.BlockId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const Atom = u32;
pub const CallId = u32;
pub const ExprId = u32;
pub const ScopeId = u32;

const MESSAGE_OF_REPLACED_CALLEE: []const u8 = "The compiler compiled the import() in this string, but the program has replaced eval or Function. Put the string in a variable to call the replacement.";

pub struct ScriptGlobalEntry { name: Atom, is_function: bool }
struct PositionedGlobal { pos: u32, name: Atom, is_function: bool }
fn less_positioned_global(_ctx: void, a: PositionedGlobal, b: PositionedGlobal): bool { * = _ctx; return a.pos < b.pos; }

pub fn list_known_functions(allocator: std.mem.Allocator, file: auto, call: CallId): std.array_list.Managed(@TypeOf(file.hir.first_known_evaluation()))! {
    const hir = file.hir;
    let out = std.array_list.Managed(@TypeOf(hir.first_known_evaluation())).init(allocator);
    errdefer out.deinit();
    for (ev of hir.known_evaluations_of(call)) {
        if (hir.is_valid_evaluation(ev) && sees_only_global_scope(allocator, file, ev)) out.append(ev)?;
    }
    return out;
}

fn sees_only_global_scope(allocator: std.mem.Allocator, file: auto, evaluation: auto): bool {
    const hir = file.hir;
    const bound = file.bound;
    const root = hir.skip_type_assertions(evaluation.function);
    const fn_id = switch (hir.exprAt(root).kind) { .Fn f => f, else => return false };
    const own_scope = bound.fns[@as(usize, fn_id)].scope;
    const fn_node = hir.fnAt(fn_id);
    if (fn_node.strictness == .ByModuleFormat || fn_node.is_strict() != bound.is_strict_scope(own_scope)) return false;
    if (declares_builtin(allocator, file, evaluation, own_scope)) return false;
    return names_only_globals(file, evaluation, root, own_scope);
}

pub fn needs_no_scope(file: auto, evaluation: auto, load_mod: auto): bool {
    const hir = file.hir;
    const root = hir.skip_type_assertions(evaluation.function);
    const fn_id = switch (hir.exprAt(root).kind) { .Fn f => f, else => return false };
    if (hir.fnAt(fn_id).kind == .Arrow) return false;
    for (text of hir.ids(evaluation.arguments)) {
        if (load_mod.may_need_scope_around(file.queries.atom_bytes(text))) return false;
    }
    return names_only_globals(file, evaluation, root, file.bound.fns[@as(usize, fn_id)].scope);
}

fn is_own_scope(bound: auto, start_scope: ScopeId, own_scope: ScopeId): bool {
    let cur_opt: ScopeId? = start_scope;
    while (cur := cur_opt) {
        if (cur == own_scope) return true;
        cur_opt = bound.scopes[@as(usize, cur)].parent.some();
    }
    return false;
}

fn names_only_globals(file: auto, evaluation: auto, root: ExprId, own_scope: ScopeId): bool {
    const hir = file.hir;
    const bound = file.bound;
    let e_idx: u32 = evaluation.first_expression;
    while (e_idx < root) : (e_idx += 1) {
        switch (hir.exprAt(e_idx).kind) {
            .Ident => {
                const lookup = bound.dynamic_lookup_scope_expr(e_idx);
                if (evaluation.kind != .IndirectEval && lookup != null) {
                    return false;
                }
                switch (bound.binding(e_idx)) {
                    .Free, .Arguments => {}
                    .CommonJs => return false,
                    .Symbol sym => {
                        if (!is_own_scope(bound, bound.symbol_scope(sym), own_scope)) {
                            return false;
                        }
                    }
                }
            }
            else => {}
        }
    }
    return true;
}

fn declares_builtin(allocator: std.mem.Allocator, file: auto, evaluation: auto, scope: ScopeId): bool {
    if (evaluation.kind != .IndirectEval) {
        return false;
    }
    let globals = list_globals_of_script(allocator, file, scope) catch return false;
    defer globals.deinit();
    for (entry of globals.items) {
        if (name_id := builtins_table.find_name(file.queries.atom_bytes(entry.name))) {
            if (builtins_table.global(name_id) != null) {
                return true;
            }
        }
    }
    return false;
}

pub fn list_globals_of_script(
    allocator: std.mem.Allocator,
    file: auto,
    scope: ScopeId,
): std.array_list.Managed(ScriptGlobalEntry)! {
    const hir = file.hir;
    const bound = file.bound;
    let out = std.array_list.Managed(ScriptGlobalEntry).init(allocator);
    errdefer out.deinit();
    if (hir.known_evaluations.len == 0) {
        return out;
    }
    let fn_id: u32 = 0;
    switch (bound.scopes[@as(usize, scope)].kind) {
        .Fn f => fn_id = f,
        else => return out,
    }
    if (!hir.is_script_global_code(fn_id)) {
        return out;
    }
    let positioned = std.array_list.Managed(PositionedGlobal).init(allocator);
    defer positioned.deinit();

    for (local_entry of bound.table(bound.scopes[@as(usize, scope)].locals)) {
        const name = local_entry[0];
        const symbol = local_entry[1];
        let of_function: u32? = null;
        let of_variable: u32? = null;
        const is_variable = bound.binding_kind(symbol) == .Var;
        for (decl_item of bound.symbol(symbol).decls) {
            switch (decl_item) {
                .Fn f => {
                    if (of_function == null) {
                        of_function = hir.fnAt(f).start;
                    }
                }
                .Var pat => {
                    if (is_variable && of_variable == null) {
                        of_variable = hir.patAt(pat).pos;
                    }
                }
                else => {}
            }
        }
        const pos_opt = of_function ?? of_variable;
        if (pos := pos_opt) {
            positioned.append(PositionedGlobal{
                pos: pos,
                name: name,
                is_function: of_function != null,
            })?;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(PositionedGlobal, positioned.items, empty_ctx, less_positioned_global);
    out.ensureTotalCapacity(positioned.items.len)?;
    for (item of positioned.items) {
        out.append(ScriptGlobalEntry{ name: item.name, is_function: item.is_function })?;
    }
    return out;
}

pub fn lower_evaluated_text_call(
    lowering: auto,
    call: ExprId,
    text: auto,
    exit: BlockId?,
    tail: auto,
    callee_mod: auto,
): ValueId {
    * = text;
    const hir = lowering.file.hir;
    const expr_kind = hir.exprAt(call).kind;
    let site_id: u32 = 0;
    let is_construct = false;
    switch (expr_kind) {
        .Call s => site_id = s,
        .New s => {
            site_id = s;
            is_construct = true;
        }
        else => unreachable,
    }
    const site = hir.callAt(site_id);
    const callee = if (is_construct)
        callee_mod.without_key(lowering.lower_expression(site.callee), null, lowering.file.find_callee_name(site.callee))
    else
        lower_call_callee(lowering, site, exit);
    const arguments = lowering.lower_arguments(site.args);
    return emit_ordinary(lowering, call, is_construct, callee, arguments, tail);
}

fn lower_call_callee(lowering: auto, site: auto, exit: BlockId?): @TypeOf(lowering.lower_callee(site.callee, exit, null)) {
    let callee = lowering.lower_callee(site.callee, exit, null);
    callee.function = lowering.leave_chain_if_nullish(site, callee.function, exit);
    return callee;
}

pub fn lower_in_place_of_evaluation(
    allocator: std.mem.Allocator,
    lowering: auto,
    replaced: auto,
    written_cb: auto,
    callee_mod: auto,
    call_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    const written = hir.exprAt(replaced.expression);
    let is_fn = false;
    switch (written.kind) {
        .Fn => is_fn = true,
        else => {}
    }
    const name = if (is_fn) lowering.file.known_function() else lowering.file.known_eval();
    const id: BuiltinId = if (is_fn) BuiltinId.Function else BuiltinId.Eval;
    const position = hir.replaced_callee_position(written.pos);
    lowering.set_position(position);
    const callee = lowering.get_free_binding(name);
    const function_val = lowering.emit_builtin_itself(id);
    const is_function = lowering.builder.strict_eq(callee, function_val);
    const in_place = lowering.create_block();
    const ordinary = lowering.create_block();
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    lowering.builder.branch_blocks(is_function, in_place, ordinary);

    lowering.continue_in(in_place);
    const value = written_cb.lower(lowering);
    const val_arr: [1]ValueId = [value];
    lowering.jump_with(join, val_arr[0..1]);

    lowering.continue_in(ordinary);
    lowering.set_position(position);
    let text_vals = std.array_list.Managed(ValueId).init(allocator);
    defer text_vals.deinit();
    for (text_atom of hir.ids(replaced.arguments)) {
        text_vals.append(lowering.emit_string_constant(text_atom))?;
    }
    const arguments = callee_mod.arguments_values(text_vals.items);
    const interned = lowering.file.intern_atom(name);
    const returned = if (replaced.invocation == .Construct)
        lowering.emit_construct(callee, arguments, interned)
    else
        call_mod.emit_call_of(lowering, callee_mod.without_key(callee, null, interned), arguments);
    const ret_arr: [1]ValueId = [returned];
    lowering.jump_with(join, ret_arr[0..1]);

    lowering.continue_in(join);
    return result;
}

pub fn emit_test_of_replaced_callee(lowering: auto, name: Atom, id: BuiltinId) {
    if (lowering.file.inputs.may_replace_evaluators) return;
    const callee = lowering.get_free_binding(name);
    const is_function = lowering.builder.strict_eq(callee, lowering.emit_builtin_itself(id));
    const same = lowering.create_block();
    const other = lowering.create_block();
    lowering.builder.branch_blocks(is_function, same, other);
    lowering.continue_in(other);
    const message = lowering.builder.string(lowering.file.intern_bytes(MESSAGE_OF_REPLACED_CALLEE));
    const ctor = lowering.emit_builtin_itself(BuiltinId.EvalError);
    const msg_arr: [1]ValueId = [message];
    lowering.emit_throw(lowering.builder.construct(ctor, null, msg_arr[0..1], null));
    lowering.continue_in(same);
}

pub fn lower_known_function_call(
    allocator: std.mem.Allocator,
    lowering: auto,
    call: ExprId,
    id: CallId,
    tail: auto,
    callee_mod: auto,
    call_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    let is_construct = false;
    switch (hir.exprAt(call).kind) {
        .New => is_construct = true,
        else => {}
    }
    const written = hir.callAt(id).callee;
    const callee = if (is_construct)
        callee_mod.without_key(lowering.lower_expression(written), null, lowering.file.find_callee_name(written))
    else
        lowering.lower_callee(written, null, null);
    const arguments = lowering.lower_arguments(hir.written_args(id));
    let known_list = list_known_functions(allocator, lowering.file, id)?;
    defer known_list.deinit();

    if (known_list.items.len == 0) {
        return emit_ordinary(lowering, call, is_construct, callee, arguments, tail);
    }
    const values_opt = arguments.as_values();
    if (values_opt == null) {
        return emit_ordinary(lowering, call, is_construct, callee, arguments, tail);
    }
    const values = values_opt.?;
    if (values.len == 0) {
        return emit_ordinary(lowering, call, is_construct, callee, arguments, tail);
    }
    const first = known_list.items[0];
    const is_script = first.kind == .IndirectEval;
    const body = if (is_script) values[0] else values[values.len - 1];
    const parameters = if (is_script) values[0..0] else values[0 .. values.len - 1];

    const builtin_id: BuiltinId = if (is_script) BuiltinId.Eval else BuiltinId.Function;
    const function_val = lowering.emit_builtin_itself(builtin_id);
    const is_function = lowering.builder.strict_eq(callee.function, function_val);
    const by_text = lowering.create_block();
    const ordinary = lowering.create_block();
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    lowering.builder.branch_blocks(is_function, by_text, ordinary);

    lowering.continue_in(by_text);
    const EvalType = @TypeOf(first);
    let body_atoms = std.array_list.Managed(Atom).init(allocator);
    defer body_atoms.deinit();
    let body_groups = std.array_list.Managed(std.array_list.Managed(EvalType)).init(allocator);
    defer {
        for (*g of body_groups.items) {
            g.deinit();
        }
        body_groups.deinit();
    }
    let places = std.AutoHashMap(Atom, usize).init(allocator);
    defer places.deinit();

    for (ev of known_list.items) {
        const text_opt = hir.last_id(ev.arguments);
        if (text_opt == null) {
            continue;
        }
        const text = text_opt.?;
        let place: usize = 0;
        if (existing := places.get(text)) {
            place = existing;
        } else {
            place = body_atoms.items.len;
            places.put(text, place)?;
            body_atoms.append(text)?;
            body_groups.append(std.array_list.Managed(EvalType).init(allocator))?;
        }
        body_groups.items[place].append(ev)?;
    }

    let strings = std.array_list.Managed(StringId).init(allocator);
    defer strings.deinit();
    let blocks = std.array_list.Managed(BlockId).init(allocator);
    defer blocks.deinit();
    for (atom of body_atoms.items) {
        strings.append(lowering.file.intern_atom(atom))?;
        blocks.append(lowering.create_block())?;
    }
    lowering.builder.switch_string_blocks(body, strings.items, blocks.items, ordinary);

    let gi: usize = 0;
    while (gi < body_groups.items.len) : (gi += 1) {
        lowering.continue_in(blocks.items[gi]);
        for (ev of body_groups.items[gi].items) {
            const other = lowering.create_block();
            let pi: usize = 0;
            for (text of hir.ids(ev.arguments)) {
                if (pi >= parameters.len) {
                    break;
                }
                const known_text = lowering.emit_string_constant(text);
                const is_known = lowering.builder.strict_eq(parameters[pi], known_text);
                const same = lowering.create_block();
                lowering.builder.branch_blocks(is_known, same, other);
                lowering.continue_in(same);
                pi += 1;
            }
            const pos = if (is_construct) lowering.file.construct_position(call) else lowering.file.call_position(hir.callAt(id));
            lowering.set_position(pos);
            lowering.builder.check_evaluation(!is_script);
            let value = lowering.lower_expression(ev.function);
            if (is_script) {
                const global = lowering.builder.builtin(BuiltinId.GlobalThis, false);
                lowering.set_position(lowering.file.call_position(hir.callAt(id)));
                value = call_mod.emit_call_by_eval(lowering, value, global);
            }
            const val_arr: [1]ValueId = [value];
            lowering.jump_with(join, val_arr[0..1]);
            lowering.continue_in(other);
        }
        lowering.jump(ordinary);
    }

    lowering.continue_in(ordinary);
    const made = emit_ordinary(lowering, call, is_construct, callee, arguments, lowering.tail_no());
    const made_arr: [1]ValueId = [made];
    lowering.jump_with(join, made_arr[0..1]);
    lowering.continue_in(join);
    return result;
}

fn emit_ordinary(lowering: auto, call: ExprId, is_construct: bool, callee: auto, arguments: auto, tail: auto): ValueId {
    return if (is_construct) lowering.emit_new_expression(call, callee, arguments) else lowering.emit_call_expression(call, callee, arguments, tail);
}
