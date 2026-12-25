// Source: bun-v1.5.0 src/aot/lower/function/body.rs | Eco: decouple

import builtins_resolve from "../../builtins/resolve.cp";
import ir_ids from "../../ir/ids.cp";
import ir_gen from "../../ir/generated.cp";

pub const SourceDialect = builtins_resolve.SourceDialect;
pub const FunctionId = ir_ids.FunctionId;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const ExprId = u32;
pub const FnId = u32;

pub fn lower_source_function(file: auto, function: FunctionId, source: FnId, module_mod: auto) {
    const returned = file.function_positions(source).returned;
    const top = file.bound.fns[source.idx()].scope;
    let lowering = file.begin_function_in_place(function);
    lowering.returned = returned;
    lowering.count_function(source);
    if (form := module_mod.library_function_form(lowering.file, source)) {
        switch (form) {
            .NakedConstructor => {
                const new_target = lowering.builder.new_target() ?? unreachable;
                lowering.scopes.entry_this = new_target;
            }
            .Method, .Constructor => {}
        }
    }
    lowering.lower_parameters(source);
    lowering.emit_coroutine_start();
    lowering.count_generator_body(source);
    lowering.emit_fast_path(source);
    lowering.begin_self_tail_loop(source);
    lower_function_body(&lowering, source);
    lowering.end_self_tail_loop();
    lowering.leave_scope(top);
    lowering.finish_in_place();
}

pub fn lower_left_out_function(file: auto, function: FunctionId) {
    const name = file.function_header(function).name;
    const kind: RuntimeErrorKind = switch (file.source.dialect()) {
        .Program => .OmittedFromExecutable,
        .Runtime => .FunctionNotCompiled,
    };
    let lowering = file.begin_function(function);
    const err_val = lowering.builder.new_runtime_error(kind, name);
    lowering.builder.throw(err_val);
    lowering.finish();
}

pub fn lower_function_body(lowering: auto, source: FnId) {
    switch (lowering.file.hir.fnAt(source).body) {
        .Block statements => {
            lowering.give_list_to_scope(lowering.file.bound.fns[source.idx()].scope, statements);
            lowering.lower_statements(statements);
            lowering.emit_empty_return();
        }
        .Expr expression => {
            const value = if (is_body_of_evaluation(lowering, source, expression))
                lowering.lower_expression(expression)
            else
                lowering.lower_tail_expression(expression);
            lowering.emit_return(value, expression);
        }
        .None => {}
    }
}

/// The loader writes an arrow function around the text of a direct eval. Nothing in a text is in a tail position.
fn is_body_of_evaluation(lowering: auto, source: FnId, body: ExprId): bool {
    const hir = lowering.file.hir;
    const known = hir.known_evaluations;
    let lo: usize = 0;
    let hi: usize = known.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (known[mid].first_expression <= body) { lo = mid + 1; } else { hi = mid; }
    }
    if (lo == 0) return false;
    const entry = known[lo - 1];
    const root = hir.skip_type_assertions(entry.function);
    if (!entry.is_called()) return false;
    return switch (hir.exprAt(root).kind) {
        .Fn fn_id => fn_id == source,
        else => false,
    };
}
