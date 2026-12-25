// Source: bun-v1.5.0 src/aot/lower/call.rs | Eco: decouple

pub import array_makers from "./call/array_makers.cp";
pub import assignment_of_literals from "./call/assignment_of_literals.cp";
pub import assignment_to_new_object from "./call/assignment_to_new_object.cp";
pub import callee_mod from "./call/callee.cp";
pub import copied_factory from "./call/copied_factory.cp";
pub import evaluated_text from "./call/evaluated_text.cp";
pub import intrinsic from "./call/intrinsic.cp";
pub import intrinsic_call from "./call/intrinsic_call.cp";
pub import intrinsic_operation from "./call/intrinsic_operation.cp";
pub import prototype_makers from "./call/prototype_makers.cp";
pub import written_operands from "./call/written_operands.cp";

import builtins_id from "../builtins/id.cp";
import ir_declared from "../ir/declared.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_ssa from "../ir/ssa.cp";
import ir_types from "../ir/types.cp";
import function_mod from "./function.cp";
import parameters_mod from "./parameters.cp";
import scope_mod from "./scope.cp";

pub const lower_intrinsic_expression = intrinsic.lower_intrinsic_expression;
pub const PrototypeMakers = prototype_makers.PrototypeMakers;

pub const BuiltinId = builtins_id.BuiltinId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const PositionFlags = ir_declared.PositionFlags;
pub const ExpectedResultId = ir_ids.ExpectedResultId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const PropertyKey = ir_pkeys.PropertyKey;
pub const Edge = ir_ssa.Edge;
pub const TypeTable = ir_types.TypeTable;
pub const EntryArguments = function_mod.EntryArguments;

pub const ExprId = u32;
pub const FnId = u32;

pub union(enum) Arguments {
    Values: std.array_list.Managed(ValueId),
    List: ValueId,

    static fn from_slice(allocator: std.mem.Allocator, slice: []const ValueId): Arguments {
        let list = std.array_list.Managed(ValueId).init(allocator);
        list.appendSlice(slice) catch unreachable;
        return Arguments{ Values: move list };
    }

    fn clone_args(allocator: std.mem.Allocator): Arguments {
        return switch (_) {
            .Values vals => Arguments.from_slice(allocator, vals.items),
            .List list_val => Arguments{ List: list_val },
        };
    }

    ~init() {
        switch (_) {
            .Values vals => {
                let owned = move vals;
                owned.deinit();
            },
            .List => {},
        }
    }
}

pub struct Callee {
    function: ValueId,
    receiver: ValueId?,
    key: PropertyKeyId?,
    name: StringId?,

    static fn without_key(function: ValueId, receiver: ValueId?, name: StringId?): Callee {
        return Callee{ function: function, receiver: receiver, key: null, name: name };
    }
}

pub enum Inlining {
    Allowed,
    Never,
    InPlace,
}

pub struct TailCastLink { position: DeclaredType, outer: (*const TailCastLink)?, breaks_no_int32_promise: bool }

pub union(enum) TailMode {
    No,
    Yes: (*const TailCastLink)?,
}

pub struct CallOptions { tail: TailMode, inlining: Inlining, call_number: u32? }

struct CalleeBranch { block: ir_ids.BlockId, function: ValueId }

pub fn lower_arguments(lowering: auto, allocator: std.mem.Allocator, arguments: auto): Arguments {
    const hir = lowering.file.hir;
    const ids = hir.ids(arguments);
    let has_spread = false;
    for (argument of ids) {
        switch (hir.exprAt(argument).kind) {
            .Spread => {
                has_spread = true;
                break;
            },
            else => {},
        }
    }
    if (has_spread) { return lower_argument_slice(lowering, allocator, ids); }
    let values = std.array_list.Managed(ValueId).init(allocator);
    for (argument of ids) {
        values.append(lowering.lower_expression(argument)) catch unreachable;
    }
    return Arguments{ Values: move values };
}

pub fn emit_construct(lowering: auto, callee: ValueId, move arguments: Arguments, name: StringId?): ValueId {
    defer arguments.~init();
    return switch (arguments) {
        .Values vals => lowering.builder.construct(callee, null, vals.items, name),
        .List list_val => lowering.builder.construct_list(callee, null, list_val, name),
    };
}

pub fn emit_builtin_call(lowering: auto, builtin: BuiltinId, arguments: []const ValueId): ValueId {
    const callee = lowering.emit_builtin_itself(builtin);
    return emit_call(lowering, callee, null, arguments);
}

pub fn lower_call(lowering: auto, call: ExprId, evaluation: auto): ValueId {
    if (!lowering.loose_loops.is_empty()) {
        if (value := lowering.try_lower_closing_call(call)) { return value; }
    }
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    const builtins = lowering.file.builtins;
    const site = hir.callAt(call_site_id(lowering.file, call));
    const exit = evaluation.chain_exit;
    const inner = lowering.file.skip_type_syntax(site.callee);

    if (bound.eval_scope(call) != null) { return scope_mod.lower_direct_eval(lowering, call, evaluation.tail); }
    switch (hir.exprAt(inner).kind) {
        .Fn fn_id => {
            if (hir.is_evaluated_function(fn_id)) {
                lowering.set_position(hir.replaced_callee_position(hir.fnAt(fn_id).start));
                lowering.emit_test_of_replaced_callee(
                    lowering.known_function_ctor_atom(),
                    BuiltinId.Function,
                );
            }
        },
        else => {},
    }
    switch (hir.exprAt(call).kind) {
        .Call call_id => {
            if (hir.is_settled_eval(call_id)) { return scope_mod.lower_direct_eval(lowering, call, evaluation.tail); }
            if (hir.known_evaluations_of(call_id).len > 0) {
                return lowering.lower_known_function_call(call, call_id, evaluation.tail);
            }
        },
        else => {},
    }
    switch (hir.exprAt(site.callee).kind) {
        .Super => return lowering.lower_super_call(call),
        else => {},
    }
    const is_plain_tail = switch (evaluation.tail) {
        .Yes casts => casts == null,
        .No => false,
    };
    if (is_plain_tail) {
        switch (hir.exprAt(call).kind) {
            .Call => {
                if (value := lowering.try_lower_self_tail_call(call, site)) { return value; }
            },
            else => {},
        }
    }
    const is_in_tail = switch (evaluation.tail) {
        .Yes => true,
        .No => false,
    };
    const outer_tail = lowering.is_call_in_tail_position;
    lowering.is_call_in_tail_position = is_in_tail;
    const loaded = lowering.try_lower_module_call(call, exit);
    lowering.is_call_in_tail_position = outer_tail;
    if (value := loaded) { return value; }
    if (function_id := lowering.file.scopes.function_called_by_name(call)) {
        if (value := lowering.try_lower_private_state_call(call)) { return value; }
        if (value := lowering.try_lower_certain_helper(call)) { return value; }
        return lower_call_of_declaration(lowering, call, site, function_id, evaluation.tail);
    }
    if (value := lowering.try_lower_export_definition(call)) { return value; }
    if (value := lowering.try_lower_definition_of_getters(call)) { return value; }
    if (value := lowering.try_lower_copy_of_getters(call)) { return value; }
    if (value := lowering.try_lower_known_call(call)) { return value; }
    if (value := try_lower_call_of_new_function(lowering, call, site, evaluation.tail)) { return value; }
    const resolved = builtins.of_expr(inner);
    let named: BuiltinId? = null;
    if (res := resolved) {
        switch (res) {
            .Intrinsic intr => { return intrinsic.lower_intrinsic_call(lowering, call, intr, evaluation); },
            .Builtin path => { named = path.id; },
            .DynamicGlobal => { named = null; },
        }
    }
    if (text := builtins.evaluated_text(call)) {
        return lowering.lower_evaluated_text_call(call, text, exit, evaluation.tail);
    }
    if (value := lowering.try_lower_builtin_call_in_place(call, site, evaluation.tail)) { return value; }
    let expected: BuiltinId? = null;
    if (resolved == null) { expected = find_callee_by_signature(lowering.file, call); }
    let callee = lowering.lower_callee(site.callee, exit, expected);
    callee.function = lowering.leave_chain_if_nullish(site, callee.function, exit);
    const behind_opt = lower_arguments_behind_parameters(lowering, lowering.allocator, site);
    let arguments = behind_opt ?? lower_arguments(lowering, lowering.allocator, site.args);
    return emit_call_of_named(lowering, call, site, named, callee, move arguments, evaluation.tail);
}

fn is_only_mention_of_arguments(lowering: auto, list_expr: ExprId): bool {
    const hir = lowering.file.hir;
    const bound = lowering.file.bound;
    switch (lowering.key) {
        .Source src => {
            const function_id = src.function;
            const stripped = lowering.file.skip_type_syntax(list_expr);
            let is_ident = false;
            switch (hir.exprAt(stripped).kind) {
                .Ident => { is_ident = true; },
                else => {},
            }
            return is_ident
                && bound.is_arguments_binding(stripped, function_id)
                && bound.dynamic_lookup_scope_expr(stripped) == null
                && !bound.has_direct_eval_or_arguments_var(function_id)
                && !hir.fnAt(function_id).is_async_or_generator()
                && lowering.file.scopes.names_arguments_once(function_id);
        },
        else => return false,
    }
}

fn lower_arguments_behind_parameters(lowering: auto, allocator: std.mem.Allocator, site: auto): Arguments? {
    const hir = lowering.file.hir;
    const callee = lowering.file.skip_type_syntax(site.callee);
    let obj_expr: ExprId = 0;
    switch (hir.exprAt(callee).kind) {
        .Dot dot => {
            if (dot.name != lowering.known_call_atom() || dot.chain != .No) { return null; }
            obj_expr = dot.obj;
        },
        else => return null,
    }
    const written = hir.ids(site.args);
    if (written.len == 0 || written.len > 2) { return null; }
    const list_expr = written[0];
    let start_opt: u32? = null;
    if (written.len == 2) {
        const parsed = parameters_mod.literal_position(hir, written[1]);
        if (parsed == null) { return null; }
        start_opt = parsed.?;
    }
    if (!is_only_mention_of_arguments(lowering, list_expr)) { return null; }
    const locked = written_operands.find_locked_builtin(lowering.file, obj_expr);
    if (locked == null || locked.? != BuiltinId.ArrayPrototypeSlice) { return null; }
    const rest_opt = lowering.builder.hidden_rest();
    if (rest_opt == null) { return null; }
    const rest = rest_opt.?;
    const param_count: u32 = u32(lowering.builder.function().parameters.len);
    const start_val = start_opt ?? 0;
    if (start_val < param_count) { return null; }
    const first = start_val - param_count;
    let values = std.array_list.Managed(ValueId).init(allocator);
    values.append(rest) catch unreachable;
    if (start_opt != null) { values.append(lowering.builder.integer(i64(first))) catch unreachable; }
    return Arguments{ Values: move values };
}

fn try_lower_call_of_new_function(lowering: auto, call: ExprId, site: auto, tail: TailMode): ValueId? {
    const hir = lowering.file.hir;
    const access = lowering.file.skip_type_syntax(site.callee);
    let obj_expr: ExprId = 0;
    switch (hir.exprAt(access).kind) {
        .Dot dot => {
            if (dot.name != lowering.known_call_atom() || dot.chain != .No) { return null; }
            obj_expr = dot.obj;
        },
        else => return null,
    }
    const arguments = hir.ids(site.args);
    const is_replaced = lowering.file.is_builtin_replaced(BuiltinId.FunctionPrototypeCall);
    const fn_expr = lowering.file.skip_type_syntax(obj_expr);
    let is_fn_expr = false;
    switch (hir.exprAt(fn_expr).kind) {
        .Fn => { is_fn_expr = true; },
        else => {},
    }
    const is_tail_no = switch (tail) {
        .No => true,
        .Yes => false,
    };
    if (!is_fn_expr
        || site.chain != .No
        || !is_tail_no
        || intrinsic.has_spread(hir, arguments)
        || is_replaced)
    {
        return null;
    }
    lowering.file.inputs.fixed_builtins.note(BuiltinId.FunctionPrototypeCall);
    const fn_val = lowering.lower_expression(obj_expr);
    let values = std.array_list.Managed(ValueId).init(lowering.allocator);
    for (arg of arguments) {
        values.append(lowering.lower_expression(arg)) catch unreachable;
    }
    let receiver: ValueId = lowering.builder.@"undefined"();
    if (values.items.len > 0) { receiver = values.orderedRemove(0); }
    const options = CallOptions{ tail: TailMode.No, inlining: Inlining.Allowed, call_number: null };
    const expected = lowering.find_expected_result(call);
    lowering.set_position(lowering.file.call_position(site));
    const callee = Callee.without_key(fn_val, receiver, null);
    const value = emit_call_with_expected_result(
        lowering,
        callee,
        Arguments{ Values: move values },
        options,
        expected,
    );
    lowering.set_position(hir.exprAt(call).pos);
    return lowering.claim_call_result(call, value);
}

pub fn emit_call_of_declaration(
    lowering: auto,
    call: ExprId,
    function_id: FnId,
    move arguments: Arguments,
): ValueId {
    defer arguments.~init();
    switch (arguments) {
        .Values vals => {
            let owned = move vals;
            lowering.convert_arguments(call, *owned);
            const id = function_mod.declare_source_function(lowering.file, function_id, null);
            const entry = EntryArguments{ receiver: null, new_target: null, parameters: owned.items };
            const value = lowering.emit_direct_call(id, entry);
            owned.deinit();
            return lowering.claim_call_result(call, value);
        },
        .List => {
            std.debug.assert(false);
            return lowering.builder.@"undefined"();
        },
    }
}

fn lower_call_of_declaration(
    lowering: auto,
    call: ExprId,
    site: auto,
    function_id: FnId,
    tail: TailMode,
): ValueId {
    let arguments = lower_arguments(lowering, lowering.allocator, site.args);
    switch (arguments) {
        .Values vals => {
            let owned = move vals;
            defer owned.deinit();
            lowering.convert_arguments(call, *owned);
            const id = function_mod.declare_source_function(lowering.file, function_id, null);
            lowering.set_position(lowering.file.call_position(site));
            lowering.quote_call_if_callee_fails(call, site);
            const entry = EntryArguments{ receiver: null, new_target: null, parameters: owned.items };
            const value = lowering.emit_direct_call(id, entry);
            switch (tail) {
                .No => {
                    lowering.set_position(lowering.file.hir.exprAt(call).pos);
                    return lowering.claim_call_result(call, value);
                },
                .Yes casts => {
                    const cast_link = TailCastLink{
                        position: lowering.file.find_position_of_returned_call(call),
                        outer: casts,
                        breaks_no_int32_promise: enters_int32_promise_behind_return(lowering, casts)
                            && lowering.file.breaks_no_int32_promise(call),
                    };
                    return return_call_in_tail_position(
                        lowering,
                        value,
                        TailMode{ Yes: &cast_link },
                    );
                },
            }
        },
        .List => {
            std.debug.assert(false);
            return lowering.builder.@"undefined"();
        },
    }
}

fn hand_global_object_to_stub(lowering: auto, allocator: std.mem.Allocator, arguments: *Arguments) {
    let values = std.array_list.Managed(ValueId).init(allocator);
    switch (arguments.*) {
        .Values vals => { values.appendSlice(vals.items) catch unreachable; },
        .List list_val => {
            let idx: i64 = 0;
            while (idx < 2) : (idx += 1) {
                const idx_val = lowering.builder.integer(idx);
                values.append(lowering.builder.elem_get(list_val, idx_val)) catch unreachable;
            }
        },
    }
    while (values.items.len < 2) {
        values.append(lowering.builder.@"undefined"()) catch unreachable;
    }
    if (values.items.len > 2) { values.items.len = 2; }
    values.append(lowering.builder.builtin(BuiltinId.GlobalThis, false)) catch unreachable;
    arguments.~init();
    arguments.* = Arguments{ Values: move values };
}

pub fn lower_new(lowering: auto, expression: ExprId, tail: TailMode): ValueId {
    const hir = lowering.file.hir;
    const builtins = lowering.file.builtins;
    switch (hir.exprAt(expression).kind) {
        .New new_id => {
            if (hir.known_evaluations_of(new_id).len > 0) {
                return lowering.lower_known_function_call(expression, new_id, tail);
            }
        },
        else => {},
    }
    if (text := builtins.evaluated_text(expression)) {
        return lowering.lower_evaluated_text_call(expression, text, null, tail);
    }
    const site = hir.callAt(call_site_id(lowering.file, expression));
    if (value := lowering.try_lower_builtin_construct_in_place(expression, site)) { return value; }
    const fn_val = lowering.lower_expression(site.callee);
    const callee = Callee.without_key(fn_val, null, lowering.file.find_callee_name(site.callee));
    const args_ids = hir.ids(site.args);
    let only: ExprId? = null;
    if (args_ids.len == 1) { only = hir.skip_type_assertions(args_ids[0]); }
    const around = lowering.only_argument_of_construction;
    lowering.only_argument_of_construction = only;
    let arguments = lower_arguments_of_construction(lowering, lowering.allocator, site);
    lowering.only_argument_of_construction = around;
    const value = emit_new_expression(lowering, expression, callee, move arguments);
    lowering.record_state_creation(expression, fn_val, value);
    return value;
}

fn lower_arguments_of_construction(lowering: auto, allocator: std.mem.Allocator, site: auto): Arguments {
    const file = lowering.file;
    const arguments = file.hir.ids(site.args);
    let worker_text_opt: ([]const u8)? = null;
    if (arguments.len > 0) {
        const first_arg = arguments[0];
        let is_string_lit = false;
        switch (file.hir.exprAt(first_arg).kind) {
            .String => { is_string_lit = true; },
            else => {},
        }
        if (!is_string_lit && !intrinsic.has_spread(file.hir, arguments)) {
            if (file.is_worker_constructor_callee(site.callee)) {
                worker_text_opt = file.find_text_made_of_own_path(first_arg);
            }
        }
    }
    if (text := worker_text_opt) {
        let values = std.array_list.Managed(ValueId).init(allocator);
        values.append(lowering.emit_text(text)) catch unreachable;
        let idx: usize = 1;
        while (idx < arguments.len) : (idx += 1) {
            values.append(lowering.lower_expression(arguments[idx])) catch unreachable;
        }
        return Arguments{ Values: move values };
    }
    return lower_argument_slice(lowering, allocator, arguments);
}

pub fn lower_argument_slice(lowering: auto, allocator: std.mem.Allocator, arguments: []const ExprId): Arguments {
    if (intrinsic.has_spread(lowering.file.hir, arguments)) {
        const position = lowering.file.hir.exprAt(arguments[0]).pos;
        const empty_prefix: [0]ValueId = undefined;
        return Arguments{ List: lowering.lower_argument_list(empty_prefix[0..0], arguments, position) };
    }
    let values = std.array_list.Managed(ValueId).init(allocator);
    for (argument of arguments) {
        values.append(lowering.lower_expression(argument)) catch unreachable;
    }
    return Arguments{ Values: move values };
}

pub fn emit_call_at(lowering: auto, callee: Callee, move arguments: Arguments, options: CallOptions): ValueId {
    return emit_call_with_expected_result(lowering, callee, move arguments, options, null);
}

fn emit_call_with_expected_result(
    lowering: auto,
    callee: Callee,
    move arguments: Arguments,
    options: CallOptions,
    expected_result: ExpectedResultId?,
): ValueId {
    let on_answer_opt: ValueId? = null;
    if (lowering.callees_read_on_answers.count() > 0) {
        if (entry := lowering.callees_read_on_answers.fetchRemove(callee.function)) { on_answer_opt = entry.value; }
    }
    if (on_answer := on_answer_opt) {
        defer arguments.~init();
        const split = lowering.split_on_type(on_answer, TypeTable.ABSENT);
        const result = lowering.builder.create_variable(null);
        const join = lowering.create_block();
        const branches: [2]CalleeBranch = [
            CalleeBranch{ block: split.taken, function: callee.function },
            CalleeBranch{ block: split.not_taken, function: split.not_taken_value },
        ];
        for (branch of branches) {
            lowering.builder.switch_to(branch.block);
            let branch_args = arguments.clone_args(lowering.allocator);
            const branch_callee = Callee{
                function: branch.function,
                receiver: callee.receiver,
                key: callee.key,
                name: callee.name,
            };
            const value = emit_call_of_one_callee(
                lowering,
                branch_callee,
                move branch_args,
                options,
                expected_result,
            );
            lowering.builder.write_variable(result, value);
            lowering.jump(join);
        }
        lowering.continue_in(join);
        return lowering.builder.read_variable(result);
    }
    return emit_call_of_one_callee(lowering, callee, move arguments, options, expected_result);
}

fn emit_call_of_one_callee(
    lowering: auto,
    callee: Callee,
    move arguments: Arguments,
    options: CallOptions,
    expected_result: ExpectedResultId?,
): ValueId {
    defer arguments.~init();
    const called_builtin: BuiltinId? = null;
    const value = switch (arguments) {
        .Values vals => lowering.builder.call(
            callee.function,
            callee.receiver,
            vals.items,
            callee.key,
            callee.name,
            expected_result,
            called_builtin,
            options.call_number,
            options.inlining == Inlining.Never,
            options.inlining == Inlining.InPlace,
        ),
        .List list_val => lowering.builder.call_list(
            callee.function,
            callee.receiver,
            list_val,
            callee.key,
            callee.name,
            expected_result,
        ),
    };
    return return_call_in_tail_position(lowering, value, options.tail);
}

pub fn return_call_in_tail_position(lowering: auto, call_val: ValueId, tail: TailMode): ValueId {
    switch (tail) {
        .No => return call_val,
        .Yes casts => {
            let cast_positions = std.array_list.Managed(DeclaredType).init(lowering.allocator);
            defer cast_positions.deinit();
            let next = casts;
            while (link := next) {
                cast_positions.append(link.position) catch unreachable;
                next = link.outer;
            }
            let owes_no_proof = false;
            if (head := casts) { owes_no_proof = head.breaks_no_int32_promise; }
            lowering.emit_return_call(call_val, cast_positions.items, owes_no_proof);
            return lowering.builder.@"undefined"();
        },
    }
}

fn enters_int32_promise_behind_return(lowering: auto, casts: (*const TailCastLink)?): bool {
    let next = casts;
    while (link := next) {
        if (link.position.flags.contains(PositionFlags.IS_INT32_PROMISE)) { return true; }
        next = link.outer;
    }
    return lowering.returned.flags.contains(PositionFlags.IS_INT32_PROMISE);
}

pub fn emit_call_expression(
    lowering: auto,
    call: ExprId,
    callee: Callee,
    move arguments: Arguments,
    tail: TailMode,
): ValueId {
    const site = lowering.file.hir.callAt(call_site_id(lowering.file, call));
    const stripped = lowering.file.skip_type_syntax(site.callee);
    const named = lowering.file.builtins.builtin_of_expression(stripped);
    return emit_call_of_named(lowering, call, site, named, callee, move arguments, tail);
}

fn emit_call_of_named(
    lowering: auto,
    call: ExprId,
    site: auto,
    named: BuiltinId?,
    callee_in: Callee,
    move arguments_in: Arguments,
    tail: TailMode,
): ValueId {
    const hir = lowering.file.hir;
    let callee = callee_in;
    let arguments = move arguments_in;
    convert_argument_values(lowering, call, *arguments);
    const is_of_program = lowering.file.inputs.sources.is_program_source(lowering.file.file);
    if (named != null && named.? == BuiltinId.NodeModuleCreateRequire && is_of_program) {
        callee.receiver = emit_this_by_which_the_program_vouches(lowering, callee);
    }
    let is_call_kind = false;
    switch (hir.exprAt(call).kind) {
        .Call => { is_call_kind = true; },
        else => {},
    }
    if (is_call_kind && named != null && lowering.file.stubs_global(named.?)) {
        hand_global_object_to_stub(lowering, lowering.allocator, *arguments);
    }
    intern_key_written_at_definition(lowering.file, site, named);
    intern_keys_passed_to_callback(lowering.file, site);
    let options = CallOptions{
        tail: TailMode.No,
        inlining: Inlining.Allowed,
        call_number: number_symbol_call(lowering.file, call, named),
    };
    const expected = lowering.find_expected_result(call);
    lowering.set_position(lowering.file.call_position(site));
    lowering.quote_call_if_callee_fails(call, site);
    let is_tail_no = true;
    let cast_link: TailCastLink = undefined;
    switch (tail) {
        .No => {},
        .Yes casts => {
            is_tail_no = false;
            cast_link = TailCastLink{
                position: lowering.file.find_position_of_returned_call(call),
                outer: casts,
                breaks_no_int32_promise: enters_int32_promise_behind_return(lowering, casts)
                    && lowering.file.breaks_no_int32_promise(call),
            };
            options.tail = TailMode{ Yes: &cast_link };
        },
    }
    const value = emit_call_with_expected_result(
        lowering,
        callee,
        move arguments,
        options,
        expected,
    );
    if (is_tail_no) {
        lowering.set_position(hir.exprAt(call).pos);
        return lowering.claim_call_result(call, value);
    }
    return value;
}

fn emit_this_by_which_the_program_vouches(lowering: auto, callee: Callee): ValueId {
    const this_var = lowering.builder.create_variable(null);
    const written = callee.receiver ?? lowering.builder.@"undefined"();
    lowering.builder.write_variable(this_var, written);
    const real = lowering.emit_builtin_itself(BuiltinId.NodeModuleCreateRequire);
    const is_real = lowering.builder.strict_eq(callee.function, real);
    const by_real = lowering.create_block();
    const done = lowering.create_block();
    lowering.builder.branch(is_real, Edge.to(by_real), Edge.to(done));

    lowering.continue_in(by_real);
    const word = lowering.emit_builtin_itself(BuiltinId.PrivateGlobalsCreateCommonJSModule);
    lowering.builder.write_variable(this_var, word);
    lowering.jump(done);

    lowering.continue_in(done);
    return lowering.builder.read_variable(this_var);
}

fn emit_new_expression(lowering: auto, expression: ExprId, callee: Callee, move arguments_in: Arguments): ValueId {
    let arguments = move arguments_in;
    convert_argument_values(lowering, expression, *arguments);
    lowering.set_position(lowering.file.construct_position(expression));
    lowering.quote_if_next_fails(expression);
    if (start := lowering.file.construction_start(expression)) { lowering.builder.set_construction_start(start); }
    const value = emit_construct(lowering, callee.function, move arguments, callee.name);
    lowering.set_position(lowering.file.hir.exprAt(expression).pos);
    return lowering.claim_call_result(expression, value);
}

fn convert_argument_values(lowering: auto, call: ExprId, arguments: *Arguments) {
    switch (arguments.*) {
        .Values vals => {
            let owned = move vals;
            lowering.convert_arguments(call, *owned);
            arguments.* = Arguments{ Values: move owned };
        },
        .List list_val => { lowering.convert_argument_list(call, list_val); },
    }
}

pub fn emit_call(lowering: auto, function_val: ValueId, receiver: ValueId?, arguments: []const ValueId): ValueId {
    const callee = Callee.without_key(function_val, receiver, null);
    let args = Arguments.from_slice(lowering.allocator, arguments);
    return emit_call_of(lowering, callee, move args);
}

pub fn emit_call_by_eval(lowering: auto, function_val: ValueId, receiver: ValueId?): ValueId {
    const empty_args: [0]ValueId = undefined;
    return lowering.builder.call(
        function_val,
        receiver,
        empty_args[0..0],
        null,
        null,
        null,
        BuiltinId.Eval,
        null,
        false,
        false,
    );
}

pub fn emit_call_of(lowering: auto, callee: Callee, move arguments: Arguments): ValueId {
    const options = CallOptions{ tail: TailMode.No, inlining: Inlining.Allowed, call_number: null };
    return emit_call_at(lowering, callee, move arguments, options);
}

fn find_number_of_symbol_call(file: auto, call: ExprId): u32? {
    switch (file.hir.exprAt(call).kind) {
        .Call number => {
            const callee = file.skip_type_syntax(file.hir.callAt(number).callee);
            if (file.builtins.builtin_of_expression(callee) == BuiltinId.Symbol) { return u32(number); }
            return null;
        },
        else => return null,
    }
}

fn number_symbol_call(file: auto, call: ExprId, named: BuiltinId?): u32? {
    if (b := named) {
        if (b == BuiltinId.Symbol || b == BuiltinId.SymbolFor) { return number_symbol_made_by(file, call); }
    }
    return null;
}

fn number_symbol_made_by(file: auto, call: ExprId): u32? {
    intern_key_of_registered_symbol(file, call);
    const number_opt = find_number_of_symbol_call(file, call);
    if (number_opt == null) { return null; }
    const number = number_opt.?;
    const args = file.hir.ids(file.hir.callAt(call_site_id(file, call)).args);
    let has_desc = false;
    let desc_id: StringId? = null;
    if (args.len == 0) {
        has_desc = true;
        desc_id = null;
    } else {
        if (c := file.find_constant_expr(args[0])) {
            switch (c) {
                .String text => {
                    has_desc = true;
                    desc_id = file.intern_atom(text);
                },
                else => {},
            }
        }
    }
    if (has_desc) {
        const mod_id = file.fragment.declare_module_file(file.file);
        const key = PropertyKey.from_created_symbol(mod_id, number, desc_id);
        * = file.fragment.property_keys.intern(key);
    }
    return number;
}

fn intern_key_written_at_definition(file: auto, site: auto, named: BuiltinId?) {
    let place: usize = 0;
    if (b := named) {
        if (b == BuiltinId.ObjectDefineProperty || b == BuiltinId.ReflectDefineProperty) {
            place = 1;
        } else if (b == BuiltinId.ObjectPrototype__defineGetter__
            || b == BuiltinId.ObjectPrototype__defineSetter__)
        {
            place = 0;
        } else {
            return;
        }
    } else {
        return;
    }
    const args = file.hir.ids(site.args);
    if (place < args.len) {
        if (key := file.find_constant_key(args[place])) { file.fragment.note_key_laid_by_descriptor(key); }
    }
}

fn intern_keys_passed_to_callback(file: auto, site: auto) {
    const hir = file.hir;
    const member_opt = hir.member_key(file.skip_type_syntax(site.callee));
    if (member_opt == null) { return; }
    const member = member_opt.?;
    if (!member.is_name_key()) { return; }
    const args = hir.ids(site.args);
    if (args.len == 0) { return; }
    switch (hir.exprAt(file.skip_type_syntax(args[0])).kind) {
        .Fn => { intern_keys_of_written_list(file, member.list); },
        else => {},
    }
}

pub fn intern_keys_of_written_list(file: auto, list_expr: ExprId) {
    const hir = file.hir;
    switch (hir.exprAt(file.skip_type_syntax(list_expr)).kind) {
        .Array elements => {
            const elem_ids = hir.ids(elements);
            for (raw_elem of elem_ids) {
                const elem = file.skip_type_syntax(raw_elem);
                switch (hir.exprAt(elem).kind) {
                    .Array row => {
                        for (part of hir.ids(row)) {
                            intern_key_of_constant_string(file, part);
                        }
                    },
                    else => {
                        intern_key_of_constant_string(file, elem);
                    },
                }
            }
        },
        else => {},
    }
}

fn intern_key_of_constant_string(file: auto, value: ExprId) {
    let const_opt = file.find_constant_expr(value);
    if (const_opt == null) { const_opt = file.find_constant_outside_dead_zone(value); }
    if (c := const_opt) {
        switch (c) {
            .String text => { * = file.atom_key(text); },
            else => {},
        }
    }
}

fn intern_key_of_registered_symbol(file: auto, call: ExprId) {
    switch (file.hir.exprAt(call).kind) {
        .Call site_id => {
            const site = file.hir.callAt(site_id);
            const callee = file.skip_type_syntax(site.callee);
            if (file.builtins.builtin_of_expression(callee) != BuiltinId.SymbolFor) { return; }
            const args = file.hir.ids(site.args);
            if (args.len == 0) { return; }
            if (c := file.find_constant_expr(args[0])) {
                switch (c) {
                    .String text => {
                        const text_id = file.intern_atom(text);
                        const key = PropertyKey.from_registered_symbol(text_id);
                        * = file.fragment.property_keys.intern(key);
                    },
                    else => {},
                }
            }
        },
        else => {},
    }
}

fn find_callee_by_signature(file: auto, call: ExprId): BuiltinId? {
    let decl_opt = file.queries.only_declaration_called(call);
    if (decl_opt == null) { decl_opt = file.queries.resolved_call_declaration(call); }
    if (declaration := decl_opt) {
        const types = file.inputs.builtin_types;
        if (index := types.value_of_call_signature(file.queries.files(), declaration)) {
            return file.builtin_value_of(index);
        }
    }
    return null;
}

fn call_site_id(file: auto, call: ExprId): u32 {
    const hir = file.hir;
    return switch (hir.exprAt(call).kind) {
        .Call site => site,
        .New site => site,
        .TaggedTemplate site => site,
        else => unreachable,
    };
}
