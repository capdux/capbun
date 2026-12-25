// Source: bun-v1.5.0 src/aot/lower/scope/eval.rs | Eco: decouple

import builtin_id from "../../builtins/id.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const BuiltinId = builtin_id.BuiltinId;
pub const ECMAMode = ir_generated.ECMAMode;
pub const EvalScope = ir_generated.EvalScope;
pub const EvalScopeFlags = ir_generated.EvalScopeFlags;
pub const FunctionKind = ir_generated.FunctionKind;
pub const RuntimeErrorKind = ir_generated.RuntimeErrorKind;
pub const BlockId = ir_ids.BlockId;
pub const EvalScopeId = ir_ids.EvalScopeId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const VariableKey = ir_keys.VariableKey;

pub const Atom = u32;
pub const CallId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;

pub struct NamesOfFileForEvals {
    listed_once: EvalScopeId? = null,
    handed_over: std.array_list.Managed(SymbolId),

    static fn initEmpty(allocator: std.mem.Allocator): NamesOfFileForEvals {
        return NamesOfFileForEvals{
            listed_once: null,
            handed_over: std.array_list.Managed(SymbolId).init(allocator),
        };
    }

    ~init() {
        _.handed_over.deinit();
    }
}

/// `left + "suffix"`
pub struct JoinedText {
    expression: ExprId,
    left: ExprId,
    right: ExprId,
    suffix: Atom,
}

pub struct EvalContext {
    flags: EvalScopeFlags,
    /// None where the file owns `this`.
    this_scope: ScopeId? = null,
    cls: ClassId? = null,
}

pub struct BindingNameMatch {
    binding_tag: u8,
    binding_id: u32,
    name: Atom,
}

pub fn lower_direct_eval(
    allocator: std.mem.Allocator,
    lowering: auto,
    call_expr: ExprId,
    tail: auto,
    call_mod: auto,
    expr_mod: auto,
    cjs_mod: auto,
): ValueId! {
    const hir = lowering.file.hir;
    const call_id = switch (hir.exprAt(call_expr).kind) {
        .Call id => id,
        else => unreachable,
    };
    const site = hir.callAt(call_id);
    const callee_expr = lowering.file.skip_type_syntax(site.callee);
    const callee_name = lowering.file.identifier_name(callee_expr);
    lowering.set_position(hir.exprAt(callee_expr).pos);
    const pair = lowering.lower_identifier_callee(callee_expr);
    const joined = find_joined_text(lowering.file, call_id);

    let arguments = if (j := joined)
        lowering.make_single_value_arguments(lowering.lower_expression(j.left))
    else
        lowering.lower_arguments(hir.written_args(call_id));

    lowering.set_position(hir.exprAt(call_expr).pos);
    const eval_fn = lowering.emit_builtin_itself(BuiltinId.Eval);
    const is_eval = lowering.builder.strict_eq(pair.function, eval_fn);

    const direct = lowering.create_block();
    const ordinary = lowering.create_block();
    const join = lowering.create_block();
    const result = lowering.builder.add_parameter(join, null);
    const other_function = lowering.builder.add_edge_result(ordinary);
    const proofs: [1]u32 = [0];
    lowering.builder.branch_with_proofs(is_eval, direct, ordinary, proofs[0..1]);

    lowering.continue_in(direct);
    let evaluated: ValueId = undefined;
    if (found := find_binding_named_by_text(@TypeOf(lowering.file.no_binding_and_atom().?), lowering.file, call_expr, site.args, expr_mod, cjs_mod)) {
        lowering.builder.check_evaluation(false);
        evaluated = lowering.read_binding(found.binding, found.name, .Value);
    } else {
        const eval_args = lower_known_evaluations(allocator, lowering, call_id, arguments, joined, join, call_mod)?;
        if (hir.is_settled_eval(call_id)) {
            evaluated = emit_settled_eval_end(allocator, lowering, call_id, eval_args, join)?;
        } else {
            evaluated = emit_direct_eval(allocator, lowering, call_expr, eval_args)?;
        }
    }
    const eval_vals: [1]ValueId = [evaluated];
    lowering.jump_with(join, eval_vals[0..1]);

    lowering.continue_in(ordinary);
    const name = lowering.file.intern_atom(callee_name);
    const callee_obj = call_mod.Callee.without_key(other_function, pair.receiver, name);
    const ordinary_args = if (j := joined) join_text(lowering, j, arguments) else arguments;
    const returned = lowering.emit_call_at_allowed(callee_obj, ordinary_args, tail);
    const ret_vals: [1]ValueId = [returned];
    lowering.jump_with(join, ret_vals[0..1]);

    lowering.continue_in(join);
    return result;
}

/// What `call` evaluates, where every known string ends as it does: the strings are told apart by the left operand.
pub fn find_joined_text(file: auto, call_id: CallId): JoinedText? {
    const hir = file.hir;
    const known = hir.known_evaluations_of(call_id);
    if (known.len == 0) {
        return null;
    }
    const written = hir.ids(hir.written_args(call_id));
    if (written.len != 1) {
        return null;
    }
    const expression = written[0];
    const bin = switch (hir.exprAt(expression).kind) {
        .Binary b => if (b.op == .Add) b else return null,
        else => return null,
    };
    const suffix = switch (hir.exprAt(bin.right).kind) {
        .String s => s,
        else => return null,
    };
    const end = file.queries.atom_bytes(suffix);
    if (end.len == 0) {
        return null;
    }
    for (it of known) {
        const texts = hir.ids(it.arguments);
        if (texts.len == 0) {
            return null;
        }
        const bytes = file.queries.atom_bytes(texts[0]);
        if (!std.mem.endsWith(u8, bytes, end)) {
            return null;
        }
    }
    return JoinedText{
        expression: expression,
        left: bin.left,
        right: bin.right,
        suffix: suffix,
    };
}

pub fn find_binding_named_by_text(
    comptime MatchT: type,
    file: auto,
    call_expr: ExprId,
    arguments: auto,
    expr_mod: auto,
    cjs_mod: auto,
): MatchT? {
    const hir = file.hir;
    const bound = file.bound;
    const arg_ids = hir.ids(arguments);
    if (arg_ids.len == 0) {
        return file.no_binding_and_atom();
    }
    const text = expr_mod.find_constant(file, arg_ids[0]) ?? return file.no_binding_and_atom();
    const name = switch (text) {
        .String s => s,
        else => return file.no_binding_and_atom(),
    };
    // Sloppy code further out may declare a name that means something else in the text.
    if (name == file.known_arguments_atom() || file.is_strict_mode_reserved_word(file.queries.atom_bytes(name))) {
        return file.no_binding_and_atom();
    }
    for (entry of bound.runtime.eval_scopes()) {
        if (entry.eval.is_sloppy) {
            return file.no_binding_and_atom();
        }
    }
    const eval_scope = bound.eval_scope(call_expr) ?? return file.no_binding_and_atom();
    let scope_opt: ScopeId? = eval_scope.scope;
    while (scope := scope_opt) {
        switch (bound.scope_kind(scope)) {
            .With => return file.no_binding_and_atom(),
            else => {},
        }
        scope_opt = bound.runtime_parent_scope(hir, scope);
    }

    for (symbol of bound.ids(eval_scope.constructor_symbols)) {
        if (file.find_spelled_name(symbol) == name) {
            return file.no_binding_and_atom();
        }
    }

    let found_symbol: SymbolId? = null;
    for (symbol of bound.ids(eval_scope.symbols)) {
        if (file.find_spelled_name(symbol) == name) {
            found_symbol = symbol;
            break;
        }
    }
    if (found_symbol == null) {
        found_symbol = find_name_of_file(file, eval_scope, name);
    }
    if (symbol := found_symbol) {
        if (file.scopes.form(symbol) == .Stored) {
            return file.some_binding_and_atom(file.make_symbol_binding(symbol), name);
        }
        return file.no_binding_and_atom();
    }

    if (!file.is_commonjs_module()) {
        return file.no_binding_and_atom();
    }
    for (variable of cjs_mod.undeclared_wrapper_parameters(bound)) {
        if (variable.name() == name) {
            return file.some_binding_and_atom(file.make_commonjs_binding(variable), name);
        }
    }
    return file.no_binding_and_atom();
}

fn find_name_of_file(file: auto, eval_scope: auto, name: Atom): SymbolId? {
    return file.find_file_name_by_text(eval_scope, name);
}

pub fn compute_eval_context(file: auto, scope: ScopeId): EvalContext {
    const hir = file.hir;
    const bound = file.bound;
    let unit = bound.code_unit(scope);
    switch (unit) {
        .FieldInitializer member => {
            if (bound.is_field_assigned_behind_class(member)) {
                const cls_id = bound.member_class(member).?;
                unit = bound.code_unit(bound.class_scope_of(cls_id));
            }
        }
        else => {},
    }

    let arrow_flags = EvalScopeFlags.empty();
    switch (unit) {
        .Function function => {
            if (hir.fnAt(function).kind == .Arrow) {
                arrow_flags = EvalScopeFlags.IS_IN_ARROW_FUNCTION;
            }
        }
        else => {},
    }

    const this_scope = file.scopes.lexical_owner(scope);
    let flags = EvalScopeFlags.empty();
    let out_this_scope: ScopeId? = null;
    let out_class: ClassId? = null;

    switch (bound.code_unit(this_scope)) {
        .File => {
            if (file.inputs.modules.kind(file.file) == .CommonJs) {
                flags = compute_function_flags(.Expr, false);
            }
        }
        .Function function => {
            const is_derived = file.is_derived_constructor(function);
            const kind = hir.runtime_function_kind(function);
            flags = compute_function_flags(kind, is_derived);
            if (kind == .Constructor && !arrow_flags.contains(EvalScopeFlags.IS_IN_ARROW_FUNCTION)) {
                flags = flags.unionWith(EvalScopeFlags.ALLOWS_SUPER_CALL);
            }
            out_this_scope = this_scope;
            out_class = bound.function_class(function);
        }
        .FieldInitializer member => {
            flags = if (file.is_code_of_constructor(this_scope))
                compute_function_flags(.Method, false)
            else
                compute_initializer_flags();
            out_this_scope = this_scope;
            out_class = bound.member_class(member);
        }
    }

    return EvalContext{
        flags: arrow_flags.unionWith(flags),
        this_scope: out_this_scope,
        cls: out_class,
    };
}

fn join_text(lowering: auto, joined: JoinedText, left_args: auto): @TypeOf(left_args) {
    const left_val = left_args.first_value();
    const right = lowering.lower_expression(joined.right);
    lowering.set_position(lowering.file.hir.exprAt(joined.expression).pos);
    const text = lowering.emit_binary(.Add, left_val, right);
    return lowering.make_single_value_arguments(text);
}

/// Where the string is one that the build has compiled, jumps to `join` with what it evaluates to. Returns the arguments.
fn lower_known_evaluations(
    allocator: std.mem.Allocator,
    lowering: auto,
    call_id: CallId,
    arguments_in: auto,
    joined: JoinedText?,
    join: BlockId,
    call_mod: auto,
): @TypeOf(arguments_in)! {
    const hir = lowering.file.hir;
    const all = hir.known_evaluations_of(call_id);
    let known = std.array_list.Managed(@TypeOf(all[0])).init(allocator);
    defer known.deinit();
    for (it of all) {
        if (hir.is_valid_evaluation(it)) {
            known.append(it)?;
        }
    }

    const first_opt: ValueId? = if (known.items.len == 0)
        null
    else
        emit_evaluated_string(lowering, arguments_in);

    const first = first_opt ?? {
        if (j := joined) {
            return join_text(lowering, j, arguments_in);
        }
        return arguments_in;
    };

    let texts = std.array_list.Managed(Atom).init(allocator);
    defer texts.deinit();
    let blocks = std.array_list.Managed(BlockId).init(allocator);
    defer blocks.deinit();
    for (it of known.items) {
        const ids = hir.ids(it.arguments);
        if (ids.len > 0) {
            texts.append(ids[0])?;
        }
        blocks.append(lowering.create_block())?;
    }

    const other = lowering.create_block();
    let arguments = arguments_in;
    let text = first;

    if (j := joined) {
        const suffix_len = lowering.file.queries.atom_bytes(j.suffix).len;
        let prefix_strings = std.array_list.Managed(StringId).init(allocator);
        defer prefix_strings.deinit();
        for (t of texts.items) {
            const bytes = lowering.file.queries.atom_bytes(t);
            const left_bytes = bytes[0 .. bytes.len - suffix_len];
            prefix_strings.append(lowering.file.intern_bytes(left_bytes))?;
        }
        const unmatched = lowering.create_block();
        lowering.builder.switch_string_blocks(first, prefix_strings.items, blocks.items, unmatched);
        lowering.continue_in(unmatched);
        arguments = join_text(lowering, j, arguments);
        if (v := arguments.try_first_value()) {
            text = v;
        }
    }

    let strings = std.array_list.Managed(StringId).init(allocator);
    defer strings.deinit();
    for (t of texts.items) {
        strings.append(lowering.file.intern_atom(t))?;
    }
    lowering.builder.switch_string_blocks(text, strings.items, blocks.items, other);

    let idx: usize = 0;
    while (idx < known.items.len) : (idx += 1) {
        const evaluation = known.items[idx];
        const block = blocks.items[idx];
        lowering.continue_in(block);
        lowering.set_position(hir.exprAt(hir.callAt(call_id).callee).pos);
        lowering.builder.check_evaluation(false);
        let value = lowering.lower_expression(evaluation.function);
        if (evaluation.is_called()) {
            lowering.set_position(hir.exprAt(hir.callAt(call_id).callee).pos);
            value = call_mod.emit_call_by_eval(lowering, value, null);
        }
        const vals: [1]ValueId = [value];
        lowering.jump_with(join, vals[0..1]);
    }

    lowering.continue_in(other);
    return arguments;
}

fn emit_settled_eval_end(
    allocator: std.mem.Allocator,
    lowering: auto,
    call_id: CallId,
    arguments: auto,
    join: BlockId,
): ValueId! {
    const hir = lowering.file.hir;
    const all = hir.known_evaluations_of(call_id);
    lowering.set_position(hir.exprAt(hir.callAt(call_id).callee).pos);
    lowering.builder.check_evaluation(false);
    const name = lowering.file.intern_atom(lowering.file.known_eval_atom());

    let refused = std.array_list.Managed(@TypeOf(all[0])).init(allocator);
    defer refused.deinit();
    for (it of all) {
        if (!hir.is_valid_evaluation(it)) {
            refused.append(it)?;
        }
    }

    const text_opt: ValueId? = if (refused.items.len == 0)
        null
    else
        emit_evaluated_string(lowering, arguments);

    if (text := text_opt) {
        let strings = std.array_list.Managed(StringId).init(allocator);
        defer strings.deinit();
        let blocks = std.array_list.Managed(BlockId).init(allocator);
        defer blocks.deinit();
        for (it of refused.items) {
            const ids = hir.ids(it.arguments);
            if (ids.len > 0) {
                strings.append(lowering.file.intern_atom(ids[0]))?;
            }
            blocks.append(lowering.create_block())?;
        }
        const other = lowering.create_block();
        lowering.builder.switch_string_blocks(text, strings.items, blocks.items, other);

        const flags = if (lowering.builder.function().kind == FunctionKind.Arrow)
            EvalScopeFlags.IS_IN_ARROW_FUNCTION
        else
            EvalScopeFlags.empty();
        const scope = lowering.file.fragment.add_eval_scope_simple(lowering.mode(), flags);

        let idx: usize = 0;
        while (idx < refused.items.len) : (idx += 1) {
            const evaluation = refused.items[idx];
            lowering.continue_in(blocks.items[idx]);
            const this_value = lowering.builder.@"undefined"();
            const value = lowering.builder.direct_eval(scope, text, this_value, null, []);
            if (lowering.file.needs_no_scope(evaluation)) {
                const vals: [1]ValueId = [value];
                lowering.jump_with(join, vals[0..1]);
            } else {
                lowering.jump(other);
            }
        }
        lowering.continue_in(other);
    }

    lowering.emit_throw_runtime_error(RuntimeErrorKind.OmittedFromExecutable, name);
    return lowering.builder.@"undefined"();
}

fn emit_evaluated_string(lowering: auto, arguments: auto): ValueId? {
    return switch (arguments) {
        .Values values => if (values.len > 0) values[0] else null,
        .List list => blk: {
            const index = lowering.builder.integer(0);
            break :blk lowering.builder.elem_get(list, index);
        },
    };
}

fn emit_direct_eval(
    allocator: std.mem.Allocator,
    lowering: auto,
    call_expr: ExprId,
    arguments: auto,
): ValueId! {
    * = allocator;
    const text = emit_evaluated_string(lowering, arguments) ?? return lowering.builder.@"undefined"();
    const eval_scope = lowering.file.bound.eval_scope(call_expr).?;
    const context = compute_eval_context(lowering.file, eval_scope.scope);
    const flags = context.flags;
    const this_value = if (flags.contains(EvalScopeFlags.IS_IN_DERIVED_CONSTRUCTOR))
        lowering.builder.@"undefined"()
    else
        lowering.get_this();

    let has_new_target = flags.contains(EvalScopeFlags.IS_IN_FUNCTION);
    if (!has_new_target) {
        if (ts := context.this_scope) {
            has_new_target = lowering.file.is_code_of_constructor(ts);
        }
    }
    const new_target: ValueId? = if (has_new_target) lowering.get_new_target() else null;
    const names_of_file = lowering.get_or_list_names_of_file(eval_scope);
    const collected = lowering.collect_eval_bindings(call_expr, eval_scope, context, names_of_file.handed_over);
    const mode = if (eval_scope.is_sloppy) ECMAMode.Sloppy else ECMAMode.Strict;
    const scope = lowering.file.fragment.add_eval_scope_full(
        mode,
        flags,
        collected.bindings,
        names_of_file.listed_once,
    );

    const own_file = lowering.file.file;
    const mark = lowering.file.ensure_variable(VariableKey.makeEvaluationMark(own_file));
    const yes = lowering.builder.boolean(true);
    lowering.builder.put_module_variable(mark, yes);
    return lowering.builder.direct_eval(scope, text, this_value, new_target, collected.operands);
}

pub fn compute_function_flags(kind: auto, is_derived: bool): EvalScopeFlags {
    const func_flags = EvalScopeFlags.IS_IN_FUNCTION.unionWith(EvalScopeFlags.ALLOWS_NEW_TARGET);
    const method_flags = func_flags.unionWith(EvalScopeFlags.ALLOWS_SUPER_PROPERTY);
    return switch (kind) {
        .Decl, .Expr => func_flags,
        .Method, .Getter, .Setter, .StaticBlock => method_flags,
        .Constructor => if (is_derived)
            method_flags
                .unionWith(EvalScopeFlags.IS_IN_DERIVED_CONSTRUCTOR)
                .unionWith(EvalScopeFlags.ALLOWS_SUPER_CALL)
        else
            method_flags,
        else => EvalScopeFlags.empty(),
    };
}

pub fn compute_initializer_flags(): EvalScopeFlags {
    return EvalScopeFlags.IS_IN_FIELD_INITIALIZER
        .unionWith(EvalScopeFlags.ALLOWS_SUPER_PROPERTY)
        .unionWith(EvalScopeFlags.ALLOWS_NEW_TARGET);
}
