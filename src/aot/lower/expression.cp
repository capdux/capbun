// Source: bun-v1.5.0 src/aot/lower/expression.rs | Eco: decouple

pub import array from "./expression/array.cp";
pub import assignment from "./expression/assignment.cp";
pub import builtin_path from "./expression/builtin_path.cp";
pub import chain from "./expression/chain.cp";
pub import global_path from "./expression/global_path.cp";
pub import logical from "./expression/logical.cp";
pub import unused from "./expression/unused.cp";

import async_function from "./async_function.cp";
import call from "./call.cp";
import control from "./control.cp";
import generator from "./generator.cp";
import member from "./member.cp";
import module_mod from "./module.cp";
import object from "./object.cp";
import operator from "./operator.cp";
import positions from "./positions.cp";
import scope from "./scope.cp";
import template from "./template.cp";

import builtins_id from "../builtins/id.cp";
import builtins_resolve from "../builtins/resolve.cp";
import builtins_table from "../builtins/table.cp";
import ir_declared from "../ir/declared.cp";
import ir_generated from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";

pub const AssignmentTarget = assignment.AssignmentTarget;
pub const ShortCircuit = chain.ShortCircuit;
pub const is_link_in_brackets = chain.is_link_in_brackets;
pub const is_written_as_boolean = logical.is_written_as_boolean;

pub const BuiltinId = builtins_id.BuiltinId;
pub const BuiltinFlags = builtins_table.BuiltinFlags;
pub const Mutability = builtins_table.Mutability;
pub const BlockId = ir_ids.BlockId;
pub const DeclaredType = ir_declared.DeclaredType;
pub const ValueId = ir_ids.ValueId;
pub const GivenName = member.GivenName;
pub const MAX_TRACKED_INTEGER = ir_generated.MAX_TRACKED_INTEGER;

pub const ExprId = u32;
pub const TypeNodeId = u32;
pub const Atom = u32;

/// Step direction for prefix and postfix `++` / `--`.
pub enum UpdateStep: u8 {
    Decrement,
    Increment,
}

/// The value that `++` or `--` yields.
pub enum UpdateValue: u8 {
    New,
    Old,

    fn pick(old: ValueId, new_val: ValueId): ValueId {
        return switch (_) {
            .Old => old,
            .New => new_val,
        };
    }
}

/// The operand of `++` or `--`, and the value one step from it.
pub struct Stepped {
    old: ValueId,
    updated: ValueId,
}

/// Linked stack of type assertions enclosing a tail expression.
pub struct TailCast {
    position: DeclaredType,
    outer: (*const TailCast)?,
    breaks_no_int32_promise: bool,
}

/// Whether an expression is evaluated in tail position.
pub union(enum) Tail {
    No,
    Yes: (*const TailCast)?,
}

/// Context carried down while lowering an expression for its value.
pub struct Evaluation {
    tail: Tail,
    chain_exit: BlockId?,
    name: GivenName?,

    static fn plain(): Evaluation {
        return Evaluation{
            tail: Tail{ No: {} },
            chain_exit: null,
            name: null,
        };
    }

    static fn at_tail(tail: Tail): Evaluation {
        return Evaluation{ tail: tail, chain_exit: null, name: null };
    }

    static fn in_chain(chain_exit: BlockId, tail: Tail): Evaluation {
        return Evaluation{ tail: tail, chain_exit: chain_exit, name: null };
    }

    static fn named(given: GivenName): Evaluation {
        return Evaluation{
            tail: Tail{ No: {} },
            chain_exit: null,
            name: given,
        };
    }
}

/// How the result of lowering an expression will be consumed.
pub enum ResultUsage: u8 {
    Value,
    Effect,
    EffectOfTakenValue,
}

/// Stack entry used by `reads_only_what_is_left_out` worklist traversal.
struct LeftOutWorkItem {
    expr: ExprId,
    is_below_void: bool,
}

/// Bounded inline stack for assertion chains without heap allocation in the common case.
struct AssertionStack {
    items: std.array_list.Managed(ExprId),

    static fn init(allocator: std.mem.Allocator): AssertionStack {
        return AssertionStack{
            items: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    fn push(*_, expr: ExprId) {
        _.items.append(expr) catch unreachable;
    }

    fn slice(): []const ExprId {
        return _.items.items;
    }

    ~init() {
        _.items.deinit();
    }
}

/// Owned worklist for iterative traversal of removable expressions.
struct LeftOutWorklist {
    items: std.array_list.Managed(LeftOutWorkItem),

    static fn init(allocator: std.mem.Allocator): LeftOutWorklist {
        return LeftOutWorklist{
            items: std.array_list.Managed(LeftOutWorkItem).init(allocator),
        };
    }

    fn push(*_, expr: ExprId, is_below_void: bool) {
        _.items.append(LeftOutWorkItem{ expr: expr, is_below_void: is_below_void }) catch unreachable;
    }

    fn pop(*_): LeftOutWorkItem? {
        return _.items.pop();
    }

    ~init() {
        _.items.deinit();
    }
}

/// Lowers `expression` for its value in plain (non-tail, non-chain) context.
pub fn lower_expression(lowering: auto, expression: ExprId): ValueId {
    return lower_expression_in(lowering, expression, Evaluation.plain());
}

/// Lowers `expression` purely for its side effects, discarding any result.
pub fn lower_expression_for_effect(lowering: auto, expression: ExprId) {
    lower_for_effect(lowering, expression, .Effect);
}

/// Lowers `expression` whose value was taken and then discarded (e.g. `void expr`).
pub fn lower_taken_value_for_effect(lowering: auto, expression: ExprId) {
    lower_for_effect(lowering, expression, .EffectOfTakenValue);
}

/// Lowers the operand of a `void` unary expression whose result is taken.
pub fn lower_operand_of_taken_void(lowering: auto, operand: ExprId) {
    if (!reads_only_what_bun_run_leaves_out_below_void(lowering.file, operand)) {
        lower_taken_value_for_effect(lowering, operand);
    }
}

/// Core effect-lowering entry point honoring folding decisions and nesting limits.
fn lower_for_effect(lowering: auto, expression: ExprId, usage: ResultUsage) {
    const position = lowering.file.hir.exprAt(expression).pos;
    std.debug.assert(!lowering.file.hir.is_in_jsdoc(position));
    if (!lowering.enter_nesting(position)) return;
    lowering.set_position(position);
    const counted = lowering.enter_counted_expression(expression);
    const decision = lowering.file.decisions().decision(expression);
    switch (decision) {
        .Constant => {},
        .Data => {},
        .DeferredData => {},
        .GlobalPath => { * = lower_by_decision(lowering, expression, Evaluation.plain()); },
        .Unknown => {
            if (usage == .Effect && reads_only_what_bun_run_leaves_out(lowering.file, expression, true)) {
                // Omitted read: produces no observable effect under bun run.
            } else if (lowering.file.decisions().is_truthy_without_effects(expression)) {
                lower_member_reads(lowering, expression);
            } else { lower_for_effect_by_kind(lowering, expression, usage); }
        },
    }
    lowering.leave_counted_expression(counted);
    lowering.leave_nesting();
}

/// Walks an otherwise side-effect-free expression to preserve observable member reads.
pub fn lower_member_reads(lowering: auto, expression: ExprId) {
    const hir = lowering.file.hir;
    const decisions = lowering.file.decisions();
    if (hir.is_expr_none(expression)
        || decisions.is_dead_expr(expression)
        || !decisions.reads_member(expression)
        || !lowering.enter_nesting(hir.exprAt(expression).pos))
    {
        return;
    }
    const kind = hir.exprAt(expression).kind;
    switch (kind) {
        .Dot => {
            if (hangs_below_builtin(lowering.file, expression)) {
                lower_read_of_locked_path(lowering, expression);
            } else { * = lower_expression(lowering, expression); }
        },
        .Index => {
            if (hangs_below_builtin(lowering.file, expression)) {
                lower_read_of_locked_path(lowering, expression);
            } else { * = lower_expression(lowering, expression); }
        },
        .Call => { * = lower_expression(lowering, expression); },
        .Binary bin => {
            if (bin.op == .In) {
                if (found_member := find_member_looked_for(lowering.file, bin.left, bin.right)) {
                    * = builtin_path.emit_locked_builtin(lowering, found_member);
                } else { * = operator.lower_binary(lowering, expression); }
            } else if (bin.op == .Comma) {
                lower_expression_for_effect(lowering, bin.left);
                lower_member_reads(lowering, bin.right);
            } else { lower_member_reads_children(lowering, expression); }
        },
        .Unary un => {
            if (un.op == .Void) {
                lower_expression_for_effect(lowering, un.operand);
            } else { lower_member_reads_children(lowering, expression); }
        },
        else => {
            lower_member_reads_children(lowering, expression);
        },
    }
    lowering.leave_nesting();
}

/// Traverses child HIR nodes of `expression` and lowers member reads for each child expression.
fn lower_member_reads_children(lowering: auto, expression: ExprId) {
    const hir = lowering.file.hir;
    let parts = std.array_list.Managed(@TypeOf(hir.tree_node_expr(expression))).init(lowering.allocator);
    defer parts.deinit();
    hir.push_children(hir.tree_node_expr(expression), &parts);
    for (part of parts.items) {
        if (child_expr := hir.tree_node_as_expr(part)) {
            lower_member_reads(lowering, child_expr);
        }
    }
}

/// Lowers a read of a path rooted at a locked builtin constant, preserving property checks.
pub fn lower_read_of_locked_path(lowering: auto, path: ExprId) {
    const resolved_opt = lowering.file.builtins.of_pure_expr(path);
    if (resolved_opt == null) {
        const kind = lowering.file.hir.exprAt(path).kind;
        switch (kind) {
            .Dot d => { lower_member_reads(lowering, d.obj); },
            .Index idx => {
                lower_member_reads(lowering, idx.obj);
                lower_member_reads(lowering, idx.index);
            },
            else => {},
        }
        return;
    }
    const resolved = resolved_opt.?;
    let member_path = undefined;
    switch (resolved) {
        .Builtin b => member_path = b,
        .DynamicGlobal => { return; },
        .Intrinsic => { return; },
    }
    if (locked := member_path.locked_builtin()) {
        * = builtin_path.emit_locked_builtin(lowering, locked);
        return;
    }
    const entry = builtins_table.entry(member_path.id);
    if (entry.mutability != .AlwaysLocked) return;
    if (builtins_table.is_legal_builtin_constant(member_path.id)) {
        if (!lowering.file.builtins.is_unlocked(member_path.id)) {
            * = builtin_path.emit_locked_builtin(lowering, member_path.id);
        }
    } else if (holder := entry.holder) {
        if (builtins_table.is_legal_builtin_constant(holder)
            && !builtins_table.is_symbol_name(entry.name))
        {
            const obj = builtin_path.emit_locked_builtin(lowering, holder);
            const key = lowering.file.text_key_of_name(entry.name);
            * = lowering.builder.prop_get(obj, key, false, false);
        }
    }
}

/// Lowers `expression` in tail position when control flow permits tail calls.
pub fn lower_tail_expression(lowering: auto, expression: ExprId): ValueId {
    const tail = if (control.allows_tail_call_of(lowering, expression))
        Tail{ Yes: null }
    else
        Tail{ No: {} };
    return lower_expression_in(lowering, expression, Evaluation.at_tail(tail));
}

/// Lowers `expression` with an inferred `GivenName` for anonymous function/class naming.
pub fn lower_named_evaluation(lowering: auto, expression: ExprId, given_name: GivenName): ValueId {
    return lower_expression_in(lowering, expression, Evaluation.named(given_name));
}

/// Emits a folded compile-time constant into the IR builder.
pub fn emit_constant(lowering: auto, constant: auto): ValueId {
    return switch (constant) {
        .Undefined => lowering.builder.@"undefined"(),
        .Null => lowering.builder.null(),
        .Boolean value => lowering.builder.boolean(value),
        .Number number => emit_number(lowering, number),
        .String text => lowering.builder.string(lowering.file.intern_atom(text)),
        .BigInt digits => lowering.builder.big_int(lowering.file.intern_atom(digits)),
    };
}

/// Emits a JS numeric literal as either a tracked integer or IEEE-754 double.
pub fn emit_number(lowering: auto, number: f64): ValueId {
    const neg_zero: f64 = -0.0;
    const is_tracked_integer = number == @trunc(number)
        && @abs(number) < @as(f64, @floatFromInt(MAX_TRACKED_INTEGER))
        && @as(u64, @bitCast(number)) != @as(u64, @bitCast(neg_zero));
    if (is_tracked_integer) return lowering.builder.integer(@as(i64, @intFromFloat(number)));
    return lowering.builder.double(number);
}

/// Lowers `expression` with explicit `Evaluation` context (tail/chain/name).
pub fn lower_expression_in(lowering: auto, expression: ExprId, evaluation: Evaluation): ValueId {
    const position = lowering.file.reported_position(expression);
    std.debug.assert(!lowering.file.hir.is_in_jsdoc(position));
    if (step_expr := lowering.step_before_test) {
        if (step_expr == expression) {
            switch (lowering.file.hir.exprAt(expression).kind) {
                .Unary un => { return lowering.lower_identifier(un.operand); },
                else => {},
            }
        }
    }
    if (lowering.loose_loops.items.len != 0) {
        if (val := lowering.try_lower_in_loose_loop(expression)) return val;
    }
    if (!lowering.enter_nesting(position)) return lowering.builder.@"undefined"();
    lowering.set_position(position);
    const counted = if (lowering.file.counted_places != null)
        lowering.enter_counted_expression(expression)
    else
        lowering.counted_expression;
    let value = lower_by_decision(lowering, expression, evaluation);
    const expr_kind = lowering.file.hir.exprAt(expression).kind;
    const is_read = expr_kind == .Dot || expr_kind == .Index;
    const is_no_tail = switch (evaluation.tail) {
        .No => true,
        .Yes => false,
    };
    if (is_read
        && positions.has_int32_promise(lowering.file)
        && is_no_tail
        && !is_statically_resolved(lowering.file, expression))
    {
        value = lowering.state_int32_of_read(expression, value);
    }
    lowering.leave_counted_expression(counted);
    lowering.leave_nesting();
    return value;
}

/// Applies every `as` type assertion wrapping `expression` from innermost to outermost.
pub fn convert_through_assertions(lowering: auto, expression: ExprId, innermost: ValueId): ValueId {
    const hir = lowering.file.hir;
    let assertions = AssertionStack.init(lowering.allocator);
    let current = expression;
    while (operand := hir.type_assertion_operand(current)) {
        if (hir.exprAt(current).kind == .As) assertions.push(current);
        current = operand;
    }
    let value = innermost;
    const items = assertions.slice();
    let idx: usize = items.len;
    while (idx > 0) {
        idx -= 1;
        const assertion = items[idx];
        lowering.set_position(hir.exprAt(assertion).pos);
        value = lowering.convert_assertion(assertion, value);
    }
    rebind_if_local(lowering, expression, innermost, value);
    return value;
}

/// Rebinds a local variable to its converted value when an assertion narrows it in place.
fn rebind_if_local(lowering: auto, expression: ExprId, before: ValueId, after: ValueId) {
    if (before.raw == after.raw) return;
    const sym_opt = scope.find_tested_local(lowering, expression);
    if (sym_opt == null) return;
    const sym = sym_opt.?;
    const position = lowering.local_position(sym);
    if (lowering.is_converted_within(after, position)) lowering.rebind_local(sym, after);
}

/// Dispatches lowering based on sema fold decisions and builtin resolution before AST kind.
fn lower_by_decision(lowering: auto, expression: ExprId, evaluation: Evaluation): ValueId {
    const decision = lowering.file.decisions().decision(expression);
    switch (decision) {
        .Constant constant => return emit_constant(lowering, constant),
        .Data => return lowering.lower_decided_data(expression),
        .DeferredData => return lowering.lower_decided_data(expression),
        .GlobalPath path => return global_path.lower_global_path(lowering, expression, path),
        .Unknown => {},
    }
    const expr_kind = lowering.file.hir.exprAt(expression).kind;
    const may_be_mention = expr_kind == .Ident
        || expr_kind == .Dot
        || expr_kind == .Index
        || lowering.file.builtins.module_object_mentions().len != 0;
    if (may_be_mention) if (val := lowering.try_lower_mention(expression)) return val;
    const resolved = lowering.file.builtins.of_expr(expression);
    if (resolved != null) {
        if (pure_resolved := lowering.file.builtins.of_pure_expr(expression)) {
            switch (pure_resolved) {
                .Builtin path => {
                    if (locked := path.locked_builtin()) {
                        if (!lowering.file.names_source_path(expression)) return builtin_path.emit_locked_builtin(lowering, locked);
                    }
                },
                else => {},
            }
        }
    }
    if (res := resolved) {
        switch (res) {
            .Builtin path => {
                if (number := path.locked_number()) {
                    if (lowering.file.builtins.of_pure_expr(expression) != null
                        && !lowering.file.names_source_path(expression))
                    {
                        return emit_number(lowering, number);
                    }
                }
            },
            else => {},
        }
    }
    if (res := resolved) {
        switch (res) {
            .Builtin path => {
                if (expr_kind != .Ident) {
                    const value = lower_by_kind(lowering, expression, evaluation);
                    return builtin_path.expect_path(lowering, path, value);
                }
                return lower_by_kind(lowering, expression, evaluation);
            },
            .Intrinsic intrinsic => {
                return call.lower_intrinsic_expression(
                    lowering,
                    expression,
                    intrinsic,
                    evaluation.chain_exit,
                );
            },
            .DynamicGlobal => { return lower_by_kind(lowering, expression, evaluation); },
        }
    }
    return lower_by_kind(lowering, expression, evaluation);
}

/// Main AST kind dispatch for lowering an expression for its value.
fn lower_by_kind(lowering: auto, expression: ExprId, evaluation: Evaluation): ValueId {
    const hir = lowering.file.hir;
    const kind = hir.exprAt(expression).kind;
    switch (kind) {
        .Missing => return lowering.builder.@"undefined"(),
        .Super => return lowering.builder.@"undefined"(),
        .PrivateIdentifier => return lowering.builder.@"undefined"(),
        .Ident => return lower_ident_unless_constant(lowering, expression),
        .This => return lowering.lower_this_expression(),
        .NewTarget => return lowering.get_new_target(),
        .Null => return lowering.builder.null(),
        .True => return lowering.builder.boolean(true),
        .False => return lowering.builder.boolean(false),
        .Number index => return emit_number(lowering, hir.numbers[@as(usize, index)]),
        .String text => return lowering.builder.string(lowering.file.intern_atom(text)),
        .JsxText text => return lowering.builder.string(lowering.file.intern_atom(text)),
        .BigInt digits => return lowering.builder.big_int(lowering.file.intern_atom(digits)),
        .Regex rx => return array.lower_regexp_literal(lowering, expression, rx.pattern, rx.flags),
        .Template => return lower_template_unless_constant(lowering, expression),
        .TaggedTemplate tagged => {
            return template.lower_tagged_template(lowering, expression, tagged, evaluation.tail);
        },
        .Object properties => {
            if (lowering.file.is_literal_of_bodies(expression)) {
                const empty_keys: [0]ir_ids.PropertyKeyId = undefined;
                const layout = lowering.file.untyped_layout(empty_keys[0..0]);
                const obj = lowering.begin_object(layout);
                return object.finish_object(lowering, obj);
            }
            if (properties.len == 0) {
                if (found := lowering.file.find_emitted_enum_born_at(expression)) return lowering.lower_object_of_emitted_enum(&found);
                if (lowering.file.decisions().is_data_literal(expression)
                    && !lowering.file.is_built_by_code(expression))
                {
                    return lowering.lower_decided_data(expression);
                }
                return object.lower_object_literal(lowering, expression, properties);
            }
            if (lowering.file.decisions().is_data_literal(expression)
                && !object.is_born_level_by_level(lowering, expression)
                && !lowering.file.is_built_by_code(expression))
            {
                return lowering.lower_decided_data(expression);
            }
            return object.lower_object_literal(lowering, expression, properties);
        },
        .Array elements => {
            if (lowering.file.decisions().is_data_literal(expression)
                && !object.is_born_level_by_level(lowering, expression)
                && !lowering.file.is_built_by_code(expression))
            {
                return lowering.lower_decided_data(expression);
            }
            return array.lower_array_literal(lowering, expression, elements);
        },
        .Fn fn_id => return lowering.lower_function_expression(fn_id, evaluation.name),
        .Class cls_id => return lowering.lower_class_expression(cls_id, evaluation.name),
        .Dot dot => {
            if (evaluation.chain_exit == null && chain.is_chain_root(lowering.file, expression)) return lower_chain_root_expr(lowering, expression, evaluation.tail);
            if (read := lowering.file.decisions().length_of_named_text(hir, expression)) {
                if (read.name_runs_for_its_check) lower_taken_value_for_effect(lowering, read.name);
                return emit_constant(lowering, read.length);
            }
            const exit: BlockId? = if (dot.chain == .No) null else evaluation.chain_exit;
            return member.lower_member(lowering, expression, exit);
        },
        .Index idx => {
            if (evaluation.chain_exit == null && chain.is_chain_root(lowering.file, expression)) return lower_chain_root_expr(lowering, expression, evaluation.tail);
            const exit: BlockId? = if (idx.chain == .No) null else evaluation.chain_exit;
            return member.lower_member(lowering, expression, exit);
        },
        .Call site_id => {
            if (evaluation.chain_exit == null && chain.is_chain_root(lowering.file, expression)) return lower_chain_root_expr(lowering, expression, evaluation.tail);
            const site = hir.callAt(site_id);
            switch (site.chain) {
                .No => {
                    if (found := lowering.file.find_emitted_enum(expression)) return lowering.lower_call_of_emitted_enum(&found);
                    return lower_call_unless_constant(lowering, expression, site, evaluation.tail);
                },
                .Start => return lowering.lower_call(expression, evaluation),
                .Continue => return lowering.lower_call(expression, evaluation),
            }
        },
        .New => return lowering.lower_new(expression, evaluation.tail),
        .Unary un => {
            switch (un.op) {
                .PreInc => return assignment.lower_update(lowering, expression, un.op, un.operand, .Value),
                .PreDec => return assignment.lower_update(lowering, expression, un.op, un.operand, .Value),
                .PostInc => return assignment.lower_update(lowering, expression, un.op, un.operand, .Value),
                .PostDec => return assignment.lower_update(lowering, expression, un.op, un.operand, .Value),
                else => return lower_unary_unless_constant(lowering, expression),
            }
        },
        .Binary bin => {
            switch (bin.op) {
                .And => return logical.lower_logical(lowering, expression, .Value, evaluation.tail),
                .Or => return logical.lower_logical(lowering, expression, .Value, evaluation.tail),
                .Nullish => return logical.lower_logical(lowering, expression, .Value, evaluation.tail),
                .Comma => {
                    if (copied := hir.copied_factory_of(expression)) return lowering.lower_call_of_copied_factory(copied);
                    logical.lower_comma_prefix(lowering, bin.left, .Value);
                    return lower_expression_in(lowering, bin.right, Evaluation.at_tail(evaluation.tail));
                },
                else => return lower_binary_unless_constant(lowering, expression),
            }
        },
        .Assign asgn => {
            return assignment.lower_assignment(
                lowering,
                expression,
                asgn.op,
                asgn.target,
                asgn.value,
                .Value,
            );
        },
        .Cond => return logical.lower_conditional(lowering, expression, .Value, evaluation.tail),
        .Spread operand => return lower_expression(lowering, operand),
        .Await operand => return async_function.lower_await(lowering, expression, operand),
        .Yield y => {
            if (y.star) return lowering.lower_yield_star(expression, y.value);
            return generator.lower_yield(lowering, expression, y.value);
        },
        .Jsx => return lowering.lower_jsx(expression, evaluation.tail),
        .ImportCall ic => return module_mod.lower_import_call(lowering, expression, ic.args),
        .ImportMeta => return lowering.lower_import_meta(),
        .As as_expr => return lower_assertion(lowering, expression, as_expr.expr, as_expr.ty, evaluation),
        .Satisfies sat => {
            return lower_expression_in(lowering, sat.expr, Evaluation{
                tail: evaluation.tail,
                chain_exit: null,
                name: evaluation.name,
            });
        },
        .AsConst operand => {
            return lower_expression_in(lowering, operand, Evaluation{
                tail: evaluation.tail,
                chain_exit: null,
                name: evaluation.name,
            });
        },
        .NonNull operand => {
            return lower_expression_in(lowering, operand, Evaluation{
                tail: evaluation.tail,
                chain_exit: null,
                name: evaluation.name,
            });
        },
        .Instantiation inst => {
            return lower_expression_in(lowering, inst.expr, Evaluation{
                tail: evaluation.tail,
                chain_exit: null,
                name: evaluation.name,
            });
        },
    }
}

/// Lowers an optional-chaining root expression inside a `ShortCircuit.Undefined` block.
fn lower_chain_root_expr(lowering: auto, expression: ExprId, tail: Tail): ValueId {
    const exit = lowering.builder.create_block();
    const value = lower_by_kind(lowering, expression, Evaluation.in_chain(exit, tail));
    return chain.finish_chain_with_value(lowering, .Undefined, exit, value);
}

/// Shared constant-folding check used by ident, template, unary, and binary lowering.
enum ConstantFallbackKind: u8 {
    Ident,
    Template,
    Unary,
    Binary,
}

fn lower_ident_unless_constant(lowering: auto, expression: ExprId): ValueId {
    return lower_unless_constant_kind(lowering, expression, .Ident);
}

fn lower_template_unless_constant(lowering: auto, expression: ExprId): ValueId {
    return lower_unless_constant_kind(lowering, expression, .Template);
}

fn lower_unary_unless_constant(lowering: auto, expression: ExprId): ValueId {
    return lower_unless_constant_kind(lowering, expression, .Unary);
}

fn lower_binary_unless_constant(lowering: auto, expression: ExprId): ValueId {
    return lower_unless_constant_kind(lowering, expression, .Binary);
}

fn run_constant_fallback(lowering: auto, expression: ExprId, fallback: ConstantFallbackKind): ValueId {
    return switch (fallback) {
        .Ident => lowering.lower_identifier(expression),
        .Template => template.lower_template_literal(lowering, expression),
        .Unary => operator.lower_unary(lowering, expression),
        .Binary => operator.lower_binary(lowering, expression),
    };
}

fn lower_unless_constant_kind(lowering: auto, expression: ExprId, fallback: ConstantFallbackKind): ValueId {
    const inner = skip_type_syntax(lowering.file, expression);
    const decisions = lowering.file.decisions();
    const is_ident = lowering.file.hir.exprAt(inner).kind == .Ident;
    const read = if (is_ident) decisions.constant_read(inner) else null;
    const folded = decisions.constant(lowering.file.hir, inner);
    let constant_val = switch (folded) {
        .Constant c => c,
        .ConstantOutsideDeadZone c => c,
        .Unknown => blk: {
            if (r := read) break :blk r;
            return run_constant_fallback(lowering, expression, fallback);
        },
    };
    const has_dead_zone = switch (folded) {
        .Constant => false,
        .ConstantOutsideDeadZone => read == null,
        .Unknown => false,
    };
    if (!passes_every_assertion(lowering.file, expression, constant_val)) return run_constant_fallback(lowering, expression, fallback);
    switch (constant_val) {
        .String text => {
            const bytes = lowering.file.queries.atom_bytes(text);
            for (byte of bytes) {
                if (byte > 0xc3) return run_constant_fallback(lowering, expression, fallback);
            }
        },
        else => {},
    }
    const runs_for_its_checks = has_dead_zone && !lowering.file.decisions().reads_member(inner);
    if (runs_for_its_checks) {
        const lowered = run_constant_fallback(lowering, expression, fallback);
        if (lowering.builder.is_constant(lowered)) return lowered;
    } else { lower_member_reads(lowering, inner); }
    return emit_constant(lowering, constant_val);
}

/// Lowers a call expression unless sema folded it to a compile-time constant.
fn lower_call_unless_constant(lowering: auto, call_expr: ExprId, site: auto, tail: Tail): ValueId {
    const hir = lowering.file.hir;
    const folded = lowering.file.decisions().constant(hir, call_expr);
    const constant_val = switch (folded) {
        .Constant c => c,
        .ConstantOutsideDeadZone c => c,
        .Unknown => return lowering.lower_call(call_expr, Evaluation.at_tail(tail)),
    };
    const has_dead_zone = switch (folded) {
        .Constant => false,
        .ConstantOutsideDeadZone => true,
        .Unknown => false,
    };
    if (has_dead_zone) {
        if (pair := hir.member_key(skip_type_syntax(lowering.file, site.callee))) {
            lower_taken_value_for_effect(lowering, pair[0]);
        }
        let arg_i: u32 = 0;
        while (arg_i < site.args.len) : (arg_i += 1) {
            const argument = hir.id_at(site.args, @as(usize, arg_i));
            lower_taken_value_for_effect(lowering, argument);
        }
    }
    return emit_constant(lowering, constant_val);
}

/// Lowers a TypeScript `expr as T` assertion, chaining `TailCast` in checked mode.
fn lower_assertion(
    lowering: auto,
    assertion: ExprId,
    operand: ExprId,
    ty: TypeNodeId,
    evaluation: Evaluation,
): ValueId {
    let cast = TailCast{ position: DeclaredType.any(), outer: null, breaks_no_int32_promise: false };
    let tail = evaluation.tail;
    switch (evaluation.tail) {
        .Yes casts => {
            if (lowering.file.is_checked()) {
                cast = TailCast{
                    position: lowering.file.assertion_position(ty),
                    outer: casts,
                    breaks_no_int32_promise: false,
                };
                tail = Tail{ Yes: unsafe { &cast } };
            }
        },
        .No => {},
    }
    const operand_evaluation = Evaluation{ tail: tail, chain_exit: null, name: evaluation.name };
    const inner = lower_expression_in(lowering, operand, operand_evaluation);
    lowering.set_position(lowering.file.hir.exprAt(assertion).pos);
    const converted = lowering.convert_assertion(assertion, inner);
    rebind_if_local(lowering, operand, inner, converted);
    return converted;
}

/// Lowers an expression for its side effects by inspecting its HIR kind.
fn lower_for_effect_by_kind(lowering: auto, expression: ExprId, usage: ResultUsage) {
    if (usage == .Effect && lowering.file.is_simplified(expression)) {
        unused.lower_simplified_expression(lowering, expression);
        return;
    }
    const kind = lowering.file.hir.exprAt(expression).kind;
    switch (kind) {
        .Assign asgn => {
            * = assignment.lower_assignment(
                lowering,
                expression,
                asgn.op,
                asgn.target,
                asgn.value,
                .Effect,
            );
        },
        .Cond => {
            * = logical.lower_conditional(lowering, expression, usage, Tail{ No: {} });
        },
        .Binary bin => {
            switch (bin.op) {
                .And => {
                    * = logical.lower_logical(lowering, expression, usage, Tail{ No: {} });
                },
                .Or => {
                    * = logical.lower_logical(lowering, expression, usage, Tail{ No: {} });
                },
                .Nullish => {
                    * = logical.lower_logical(lowering, expression, usage, Tail{ No: {} });
                },
                .Comma => {
                    logical.lower_comma_prefix(lowering, bin.left, usage);
                    lower_for_effect(lowering, bin.right, usage);
                },
                .EqEqEq => {
                    if (usage == .Effect) {
                        lower_expression_for_effect(lowering, bin.left);
                        lower_expression_for_effect(lowering, bin.right);
                    } else { * = lower_by_decision(lowering, expression, Evaluation.plain()); }
                },
                .NotEqEq => {
                    if (usage == .Effect) {
                        lower_expression_for_effect(lowering, bin.left);
                        lower_expression_for_effect(lowering, bin.right);
                    } else { * = lower_by_decision(lowering, expression, Evaluation.plain()); }
                },
                else => {
                    * = lower_by_decision(lowering, expression, Evaluation.plain());
                },
            }
        },
        .Unary un => {
            switch (un.op) {
                .PreInc => { * = assignment.lower_update(lowering, expression, un.op, un.operand, .Effect); },
                .PreDec => { * = assignment.lower_update(lowering, expression, un.op, un.operand, .Effect); },
                .PostInc => {
                    * = assignment.lower_update(lowering, expression, un.op, un.operand, .Effect);
                },
                .PostDec => {
                    * = assignment.lower_update(lowering, expression, un.op, un.operand, .Effect);
                },
                .Void => {
                    if (usage == .Effect) {
                        lower_expression_for_effect(lowering, un.operand);
                    } else { lower_operand_of_taken_void(lowering, un.operand); }
                },
                .Not => { lower_for_effect(lowering, un.operand, usage); },
                .Typeof => {
                    if (usage == .Effect && !is_name_below_typeof(lowering.file, un.operand)) {
                        lower_expression_for_effect(lowering, un.operand);
                    } else { * = lower_by_decision(lowering, expression, Evaluation.plain()); }
                },
                else => {
                    * = lower_by_decision(lowering, expression, Evaluation.plain());
                },
            }
        },
        .Satisfies sat => lower_for_effect(lowering, sat.expr, usage),
        .AsConst operand => lower_for_effect(lowering, operand, usage),
        .NonNull operand => lower_for_effect(lowering, operand, usage),
        .Instantiation inst => lower_for_effect(lowering, inst.expr, usage),
        .Null => {},
        .True => {},
        .False => {},
        .Number => {},
        .String => {},
        .BigInt => {},
        .JsxText => {},
        else => {
            * = lower_by_decision(lowering, expression, Evaluation.plain());
        },
    }
}

/// Skips wrapping TypeScript type assertion syntax nodes.
pub fn skip_type_syntax(file: auto, expression: ExprId): ExprId {
    return file.hir.skip_type_assertions(expression);
}

/// The operand of type syntax that hands its value on as it is. `as` converts in a checked file.
pub fn unconverted_operand(file: auto, expression: ExprId): ExprId? {
    if (file.hir.exprAt(expression).kind == .As && file.is_checked()) return null;
    return file.hir.type_assertion_operand(expression);
}

/// Reports whether `expression` is statically decided by sema or resolves to a builtin.
pub fn is_statically_resolved(file: auto, expression: ExprId): bool {
    return is_decided(file, expression) || file.builtins.of_expr(expression) != null;
}

/// Reports whether `expression` is a global path read omitted by `bun run`.
fn is_read_left_out_by_bun_run(file: auto, expression: ExprId): bool {
    const path_opt = file.builtins.global_path(file.hir, file.bound, expression);
    if (path_opt == null) return false;
    const steps = path_opt.?;
    if (steps.len == 0) return false;
    let is_below_global_object = false;
    if (steps.len > 1) {
        const root = steps[steps.len - 1];
        is_below_global_object = builtins_table.has_flag(root.id, BuiltinFlags.IS_GLOBAL_OBJECT);
    }
    return !is_below_global_object && file.is_read_left_out_by_bun_run_id(steps[0].id);
}

/// Reports whether `expression` only performs reads omitted by `bun run`.
pub fn reads_only_what_bun_run_leaves_out(file: auto, expression: ExprId, names_below_top_level: bool): bool {
    return reads_only_what_is_left_out(file, expression, names_below_top_level, false);
}

/// Reports whether `expression` under `void` only performs reads omitted by `bun run`.
pub fn reads_only_what_bun_run_leaves_out_below_void(file: auto, expression: ExprId): bool {
    return reads_only_what_is_left_out(file, expression, true, true);
}

/// Reports whether an empty `if (test) {}` condition only performs omitted reads.
pub fn reads_only_what_bun_run_leaves_out_of_empty_if(file: auto, test_expr: ExprId): bool {
    let asked = skip_type_syntax(file, test_expr);
    while (true) {
        switch (file.hir.exprAt(asked).kind) {
            .Unary un => {
                if (un.op == .Not) {
                    asked = skip_type_syntax(file, un.operand);
                    continue;
                }
                break;
            },
            else => break,
        }
    }
    const truth_is_never_known = switch (file.hir.exprAt(asked).kind) {
        .Ident => true,
        .Binary bin => bin.op == .EqEqEq || bin.op == .NotEqEq,
        else => false,
    };
    return reads_only_what_is_left_out(file, test_expr, true, truth_is_never_known);
}

/// Iterative worklist check verifying that every sub-expression is removable under `bun run`.
fn reads_only_what_is_left_out(
    file: auto,
    expression: ExprId,
    names_below_top_level: bool,
    initial_below_void: bool,
): bool {
    if (file.counts_executions() || file.is_in_known_evaluation(expression)) return false;
    const hir = file.hir;
    const top_scope = file.bound.top_scope(hir, .File);
    const decisions = file.decisions();
    let reads_member = false;
    let parts = LeftOutWorklist.init(file.allocator);
    parts.push(expression, initial_below_void);
    while (item := parts.pop()) {
        const part = item.expr;
        const is_below_void = item.is_below_void;
        const decision = decisions.decision(part);
        switch (decision) {
            .Constant => continue,
            .Data => continue,
            .GlobalPath => return false,
            .DeferredData => return false,
            .Unknown => {},
        }
        switch (decisions.constant(hir, part)) {
            .Constant => continue,
            else => {},
        }
        switch (hir.exprAt(part).kind) {
            .Unary un => {
                if (un.op == .Void) {
                    parts.push(un.operand, true);
                } else if (un.op == .Not || un.op == .Typeof) {
                    parts.push(un.operand, is_below_void);
                } else if (is_read_left_out_by_bun_run(file, part)) {
                    reads_member = true;
                } else { return false; }
            },
            .Binary bin => {
                const is_pure_op = bin.op == .EqEqEq
                    || bin.op == .NotEqEq
                    || bin.op == .Comma
                    || bin.op == .And
                    || bin.op == .Or
                    || bin.op == .Nullish;
                if (is_pure_op) {
                    parts.push(bin.left, is_below_void);
                    parts.push(bin.right, is_below_void);
                } else if (is_read_left_out_by_bun_run(file, part)) {
                    reads_member = true;
                } else { return false; }
            },
            .Cond cond => {
                const branches = hir.branches(cond.branches);
                parts.push(cond.test_expr, is_below_void);
                parts.push(branches.yes, is_below_void);
                parts.push(branches.no, is_below_void);
            },
            .Satisfies sat => parts.push(sat.expr, is_below_void),
            .AsConst operand => parts.push(operand, is_below_void),
            .NonNull operand => parts.push(operand, is_below_void),
            .Instantiation inst => parts.push(inst.expr, is_below_void),
            .Array elements => {
                let elem_i: u32 = 0;
                while (elem_i < elements.len) : (elem_i += 1) {
                    const element = hir.id_at(elements, @as(usize, elem_i));
                    switch (hir.exprAt(element).kind) {
                        .Missing => {},
                        .Spread => return false,
                        else => parts.push(element, is_below_void),
                    }
                }
            },
            .Object properties => {
                let prop_i: u32 = 0;
                while (prop_i < properties.len) : (prop_i += 1) {
                    const prop_id = hir.id_at(properties, @as(usize, prop_i));
                    const property = hir.propAt(prop_id);
                    const is_named_key = property.key == .Name;
                    if (!is_named_key) return false;
                    switch (property.kind) {
                        .Init => parts.push(property.value, is_below_void),
                        .Shorthand => parts.push(property.value, is_below_void),
                        .Method => {},
                        .Getter => {},
                        .Setter => {},
                        else => return false,
                    }
                }
            },
            .Ident name => {
                const dyn_none = file.bound.dynamic_lookup_scope_expr(part) == null;
                const binding = file.bound.binding(part);
                let matched_ident = false;
                switch (binding) {
                    .Symbol sym => {
                        const ok_import = is_below_void || file.bound.binding_kind(sym) != .Import;
                        const ok_scope = names_below_top_level
                            || file.bound.symbol_scope(sym) == top_scope;
                        if (ok_import && ok_scope && dyn_none) {
                            reads_member = true;
                            matched_ident = true;
                        }
                    },
                    .Free => {
                        if (file.bound.is_evaluated_ident(part)
                            && dyn_none
                            && file.is_name_left_out_by_bun_run(file.queries.atom_bytes(name))
                            && names_below_top_level)
                        {
                            reads_member = true;
                            matched_ident = true;
                        }
                    },
                    else => {},
                }
                if (!matched_ident) {
                    if (is_read_left_out_by_bun_run(file, part)) {
                        reads_member = true;
                    } else { return false; }
                }
            },
            else => {
                if (is_read_left_out_by_bun_run(file, part)) {
                    reads_member = true;
                } else { return false; }
            },
        }
    }
    return reads_member;
}

/// Checks whether the operand of `typeof` is a bare identifier or decided expression.
fn is_name_below_typeof(file: auto, operand: ExprId): bool {
    const name = skip_type_syntax(file, operand);
    return file.hir.exprAt(name).kind == .Ident || is_decided(file, name);
}

/// Checks whether a member path hangs below a pure builtin expression.
fn hangs_below_builtin(file: auto, path: ExprId): bool {
    let current = skip_type_syntax(file, path);
    while (true) {
        if (file.builtins.of_pure_expr(current) != null) return true;
        switch (file.hir.exprAt(current).kind) {
            .Dot d => current = skip_type_syntax(file, d.obj),
            .Index idx => current = skip_type_syntax(file, idx.obj),
            else => return false,
        }
    }
}

/// Resolves `"member" in Builtin` to a legal builtin constant when statically known.
fn find_member_looked_for(file: auto, name_expr: ExprId, object_expr: ExprId): BuiltinId? {
    const name_const_opt = find_constant(file, name_expr);
    if (name_const_opt == null) return null;
    const name_atom = switch (name_const_opt.?) {
        .String s => s,
        else => return null,
    };
    const holder_opt = file.builtins.of_pure_expr(skip_type_syntax(file, object_expr));
    if (holder_opt == null) return null;
    const holder = switch (holder_opt.?) {
        .Builtin b => b,
        else => return null,
    };
    const table_name_opt = builtins_table.find_name(file.queries.atom_bytes(name_atom));
    if (table_name_opt == null) return null;
    const member_id_opt = builtins_table.own_member(
        builtins_table.canonical_id(holder.id),
        table_name_opt.?,
    );
    if (member_id_opt == null) return null;
    const member_id = member_id_opt.?;
    if (builtins_table.is_legal_builtin_constant(member_id)) return member_id;
    return null;
}

/// Checks whether a folded constant satisfies every wrapping type assertion in checked mode.
pub fn passes_every_assertion(file: auto, expression: ExprId, constant: auto): bool {
    return !file.is_checked()
        || builtins_resolve.passes_every_assertion(file.hir, expression, constant);
}

/// Reports whether sema reached a non-Unknown decision for `expression`.
pub fn is_decided(file: auto, expression: ExprId): bool {
    return switch (file.decisions().decision(expression)) {
        .Unknown => false,
        else => true,
    };
}

/// Returns the folded constant for `expression` when valid inside all wrapping assertions.
pub fn find_constant(file: auto, expression: ExprId): (@TypeOf(file.decisions().constant_payload_type()))? {
    const inner = skip_type_syntax(file, expression);
    switch (file.decisions().constant(file.hir, inner)) {
        .Constant constant => {
            if (passes_every_assertion(file, expression, constant)) return constant;
            return null;
        },
        .ConstantOutsideDeadZone => return null,
        .Unknown => return null,
    }
}

/// Returns a constant that is valid outside a temporal dead zone (TDZ).
pub fn find_constant_outside_dead_zone(file: auto, expression: ExprId): (@TypeOf(file.decisions().constant_payload_type()))? {
    const inner = skip_type_syntax(file, expression);
    switch (file.decisions().constant(file.hir, inner)) {
        .ConstantOutsideDeadZone constant => {
            if (passes_every_assertion(file, expression, constant)) return constant;
            return null;
        },
        .Unknown => {
            if (file.hir.exprAt(inner).kind != .Ident) return null;
            const decisions = file.decisions();
            let constant_opt = decisions.constant_read(inner);
            if (constant_opt == null) constant_opt = decisions.constant_outside_dead_zone(inner);
            if (constant_opt == null) return null;
            const constant = constant_opt.?;
            if (passes_every_assertion(file, expression, constant)) return constant;
            return null;
        },
        .Constant => return null,
    }
}

/// Reports whether `expression` is printed as a number or string literal by bun run.
pub fn is_printed_as_number_or_text(file: auto, expression: ExprId): bool {
    const inner = skip_type_syntax(file, expression);
    const minifies_syntax = file.inputs.options.removable.minifies_syntax();
    if (!minifies_syntax && holds_written_numbers_alone(file, inner)) return true;
    const decisions = file.decisions();
    const is_number_or_text = switch (decisions.constant(file.hir, inner)) {
        .Constant constant => is_non_nan_number_or_string(constant),
        .ConstantOutsideDeadZone constant => is_non_nan_number_or_string(constant),
        .Unknown => false,
    };
    if (!is_number_or_text) return false;
    if (minifies_syntax) return decisions.is_constant_under_minify_syntax(file.hir, inner);
    return decisions.is_constant_in_bun_run(file.hir, inner);
}

fn is_non_nan_number_or_string(constant: auto): bool {
    return switch (constant) {
        .String => true,
        .Number number => !std.math.isNan(number),
        .Undefined => false,
        .Null => false,
        .Boolean => false,
        .BigInt => false,
    };
}

/// Checks whether an expression tree consists solely of numeric literals and arithmetic ops.
fn holds_written_numbers_alone(file: auto, start_expr: ExprId): bool {
    let expression = start_expr;
    while (true) {
        const kind = file.hir.exprAt(skip_type_syntax(file, expression)).kind;
        switch (kind) {
            .Number => return true,
            .Unary un => {
                if (un.op == .Plus || un.op == .Minus || un.op == .BitNot) {
                    expression = un.operand;
                } else { return false; }
            },
            .Binary bin => {
                const is_arith = bin.op == .Add
                    || bin.op == .Sub
                    || bin.op == .Mul
                    || bin.op == .Div
                    || bin.op == .Rem
                    || bin.op == .Pow
                    || bin.op == .Shl
                    || bin.op == .Shr
                    || bin.op == .UShr
                    || bin.op == .BitAnd
                    || bin.op == .BitOr
                    || bin.op == .BitXor;
                if (is_arith && holds_written_numbers_alone(file, bin.right)) {
                    expression = bin.left;
                } else { return false; }
            },
            else => return false,
        }
    }
}
