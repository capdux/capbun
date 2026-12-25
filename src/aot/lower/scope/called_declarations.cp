// Source: bun-v1.5.0 src/aot/lower/scope/called_declarations.rs | Eco: decouple

import called_initializers from "./called_initializers.cp";

pub const ExprId = u32;
pub const FnId = called_initializers.FnId;
pub const SymbolId = called_initializers.SymbolId;

pub struct CalledByName {
    function: FnId,
    initialized: SymbolId?,
}

pub fn find_declaration_made_at_first_read(
    hir: auto,
    bound: auto,
    symbol: SymbolId,
): FnId? {
    const decl = bound.initializing_declaration(symbol) ?? return null;
    const function = switch (decl) {
        .Fn f => f,
        else => return null,
    };
    switch (bound.code_unit(bound.symbol_scope(symbol))) {
        .Function => {}
        else => return null,
    }
    const is_only_a_name = !bound.is_visible_to_eval(symbol)
        && bound.symbol(symbol).parent.is_none()
        && bound.is_stable_binding(symbol);
    const declared = hir.fnAt(function);
    if (!is_only_a_name || declared.kind != .Decl || declared.body == .None) {
        return null;
    }
    if (is_annex_b_function(bound.runtime.annex_b_functions(), function)) {
        return null;
    }
    return function;
}

pub fn find_declaration_called_by_name(
    hir: auto,
    bound: auto,
    expression: ExprId,
): CalledByName? {
    const call_id = switch (hir.exprAt(expression).kind) {
        .Call c => c,
        else => return null,
    };
    const call = hir.callAt(call_id);
    if (call.chain != .No) return null;
    const callee = hir.skip_type_assertions(call.callee);
    if (hir.exprAt(callee).kind != .Ident) return null;
    const symbol = switch (bound.binding(callee)) {
        .Symbol s => s,
        else => return null,
    };
    const is_found_by_name = bound.is_visible_to_eval(symbol)
        || bound.dynamic_lookup_scope(.{ Expr: callee }) != null;
    const is_member = bound.symbol(symbol).parent.is_some();
    if (is_found_by_name || is_member || !bound.is_stable_binding(symbol)) {
        return null;
    }
    let fn_opt: FnId? = null;
    if (decl := bound.initializing_declaration(symbol)) {
        switch (decl) {
            .Fn f => fn_opt = f,
            else => {}
        }
    }
    if (fn_opt == null) {
        if (has_spread_arg(hir, call.args)) return null;
        const init_fn = called_initializers.find_function_that_initializes(hir, bound, symbol) ?? return null;
        return CalledByName{ function: init_fn, initialized: symbol };
    }
    const function = fn_opt.?;
    switch (bound.code_unit(bound.symbol_scope(symbol))) {
        .Function => {}
        else => return null,
    }
    const declared = hir.fnAt(function);
    if (declared.kind != .Decl || !declared.is_strict() || declared.body == .None) {
        return null;
    }
    if (declared.flags.contains(.ASYNC) || declared.flags.contains(.GENERATOR)) {
        return null;
    }
    if (is_annex_b_function(bound.runtime.annex_b_functions(), function) || has_spread_arg(hir, call.args)) {
        return null;
    }
    return CalledByName{ function: function, initialized: null };
}

fn has_spread_arg(hir: auto, args: auto): bool {
    for (argument of hir.ids(args)) {
        if (hir.exprAt(argument).kind == .Spread) return true;
    }
    return false;
}

fn is_annex_b_function(entries: auto, target: FnId): bool {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].function == target) return true;
        if (entries[mid].function < target) lo = mid + 1 else hi = mid;
    }
    return false;
}
