// Source: bun-v1.5.0 src/aot/lower/scope/walk/functions.rs | Eco: decouple

import ir_keys from "../../../ir/keys.cp";

pub const FunctionKey = ir_keys.FunctionKey;
pub const ClassSlot = ir_keys.ClassSlot;
pub const ExprId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const WalkedFunctionId = u32;

pub const MODULE_BODY_WALKED_ID: WalkedFunctionId = 0;
pub const SCOPE_ID_NONE: ScopeId = 0xFFFF_FFFF;

pub enum AccessKind {
    Read,
    Store,
}

pub struct EvalUseRecord {
    function: WalkedFunctionId,
    binding: u64,
    time: u32,
}

pub struct ScopeObjectSearchRequest {
    start: ScopeId,
    until: ScopeId,
    declaring_scope: ScopeId,
    pos: u32,
    asks_with_objects_alone: bool,
}

fn contains_member(list: []const MemberId, needle: MemberId): bool {
    for (item of list) {
        if (item == needle) return true;
    }
    return false;
}

fn contains_scope(list: []const ScopeId, needle: ScopeId): bool {
    for (item of list) {
        if (item == needle) return true;
    }
    return false;
}

pub fn is_live_function(walker: auto, function: FnId): bool {
    if (!walker.hir.is_some_fn(function)) return false;
    const is_none_body = switch (walker.hir.fnAt(function).body) {
        .None => true,
        else => false,
    };
    return !is_none_body && !walker.decisions.is_dead_function(function);
}

pub fn visit_function(allocator: std.mem.Allocator, walker: auto, function: FnId, creator: WalkedFunctionId, params_mod: auto)! {
    if (id := declare_function(walker, function, creator)) {
        push_function(allocator, walker, function, id, params_mod)?;
    }
}

pub fn declare_function(walker: auto, function: FnId, creator: WalkedFunctionId): WalkedFunctionId? {
    if (!is_live_function(walker, function)) return null;
    if (walker.walk.function_of_fn.items[usize(function)] != null) {
        return null;
    }
    const file = walker.input.file;
    const key = FunctionKey.make_source(file, function);
    const id = walker.add_function(key, creator);
    walker.walk.function_of_fn.items[usize(function)] = id;
    return id;
}

/// The table of closures keeps a function that captures nothing, with its prototype. A constructor of a test file that
/// may run again captures the instance, so it goes when the run goes.
pub fn hold_run_of_test_file(walker: auto, constructor: WalkedFunctionId) {
    const modules = walker.input.modules;
    const file = walker.input.file;
    if (modules.is_test_file(file) && modules.has_instances(file)) {
        walker.record_module_instance_slot_use(constructor, walker.file_scope);
    }
}

fn push_function(
    allocator: std.mem.Allocator,
    walker: auto,
    function: FnId,
    id: WalkedFunctionId,
    params_mod: auto,
)! {
    const context = walker.enter_unit(id, walker.bound.fns[usize(function)].scope);
    walker.push_mark_created_work(id, context);
    const fn_node = walker.hir.fnAt(function);
    const can_be_suspended = fn_node.flags.is_async() || fn_node.flags.is_generator();
    if (!can_be_suspended) {
        const is_decl_or_expr = switch (fn_node.kind) {
            .Decl, .Expr => true,
            else => false,
        };
        if (is_decl_or_expr) {
            hold_run_of_test_file(walker, id);
        }
    }
    const is_strict = walker.bound.is_strict_scope(context.lexical_scope);
    const is_arrow = walker.hir.runtime_function_kind(function) == .Arrow;
    if (can_be_suspended && is_strict && !is_arrow) {
        use_this(walker, context);
    }
    if (can_be_suspended) {
        let param_syms = params_mod.parameter_symbols(allocator, walker.hir, walker.bound, function)?;
        defer param_syms.deinit();
        for (symbol of param_syms.items) {
            walker.record_symbol_use(context, symbol);
        }
    }
    push_function_code(walker, function, context);
}

pub fn push_function_code(walker: auto, function: FnId, context: auto) {
    const hir = walker.hir;
    const fn_node = hir.fnAt(function);
    let iter = fn_node.params.iter();
    while (parameter := iter.next()) {
        const param_node = hir.paramAt(parameter);
        const defaults: [1]ExprId = [param_node.default];
        walker.push_expressions(defaults[0..], context);
        walker.visit_parameter_pattern(param_node.pat, context);
    }
    record_copy_of_arguments(walker, function, context);
    switch (fn_node.body) {
        .Block statements => walker.push_statements(hir.ids(statements), context),
        .Expr expression => {
            const exprs: [1]ExprId = [expression];
            walker.push_expressions(exprs[0..], context);
        }
        .None => {}
    }
}

fn record_copy_of_arguments(walker: auto, function: FnId, context: auto) {
    const copies = walker.bound.runtime.parameter_var_copies();
    let idx: usize = 0;
    while (idx < copies.len && copies[idx].function < function) : (idx += 1) {}
    while (idx < copies.len && copies[idx].function == function) : (idx += 1) {
        const copy = copies[idx];
        if (!walker.bound.is_some_param(copy.parameter)) {
            walker.record_function_arguments_read(context, function);
            walker.record_symbol_store(context, copy.variable);
        }
    }
}

pub fn visit_function_statement(
    allocator: std.mem.Allocator,
    walker: auto,
    statement: StmtId,
    function: FnId,
    context: auto,
    params_mod: auto,
)! {
    const bound = walker.bound;
    const id_opt = declare_function(walker, function, context.function);
    if (id_opt == null) return;
    const id = id_opt.?;

    const symbol = bound.declared_fn_symbol(function);
    if (bound.is_some_symbol(symbol)) {
        const outer_scope = bound.scope_of_stmt(statement);
        const sym_scope_opt = bound.symbol_scope(symbol).some();
        const scope = if (sym_scope_opt != null) sym_scope_opt.? else outer_scope;
        walker.walk.push_hoisted_function(scope, symbol, function);
        walker.walk.functions.items[usize(id)].hoisted_to = scope;
        if (walker.walk.symbol_initializations.items[usize(symbol)] == null) {
            walker.walk.symbol_initializations.items[usize(symbol)] =
                walker.make_hoisted_initialization();
        }
    }

    const annex_b_functions = bound.runtime.annex_b_functions();
    let low: usize = 0;
    let high: usize = annex_b_functions.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const entry = annex_b_functions[mid];
        if (entry.function == function) {
            walker.record_symbol_use(context, entry.block_symbol);
            if (owner := entry.arguments_of) {
                use_arguments_binding(walker, owner, AccessKind.Store, context);
            } else {
                walker.record_symbol_store(context, entry.var_symbol);
                walker.record_symbol_use(context, entry.var_symbol);
                walker.push_initialization(entry.var_symbol, context);
            }
            break;
        } else if (entry.function < function) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    push_function(allocator, walker, function, id, params_mod)?;
}

fn use_lexical_slot(walker: auto, context: auto, slot: auto) {
    walker.record_slot_use(context.function, context.lexical_scope, slot);
}

pub fn use_this(walker: auto, context: auto) {
    const has_this = switch (walker.bound.code_unit(context.lexical_scope)) {
        .File => walker.is_commonjs,
        .Function, .FieldInitializer => true,
    };
    if (has_this) {
        use_lexical_slot(walker, context, walker.slot_this());
    }
}

pub fn use_new_target(walker: auto, context: auto) {
    let function: FnId = 0;
    switch (walker.bound.code_unit(context.lexical_scope)) {
        .Function f => function = f,
        .FieldInitializer member => {
            if (contains_member(walker.fields_evaluated_in_constructors.items, member)) {
                use_lexical_slot(walker, context, walker.slot_new_target());
            }
            return;
        }
        .File => { return; }
    }
    switch (walker.hir.runtime_function_kind(function)) {
        .Decl, .Expr, .Constructor => use_lexical_slot(walker, context, walker.slot_new_target()),
        else => {}
    }
}

pub fn use_home_object(walker: auto, context: auto) {
    let function: FnId = 0;
    switch (walker.bound.code_unit(context.lexical_scope)) {
        .Function f => function = f,
        .File, .FieldInitializer => { use_class_object(walker, context); return; }
    }
    switch (walker.bound.fns[usize(function)].owner) {
        .Expr => {}
        else => { use_class_object(walker, context); return; }
    }
    switch (walker.hir.fnAt(function).kind) {
        .Method, .Getter, .Setter => use_lexical_slot(walker, context, walker.slot_home_object()),
        else => {}
    }
}

pub fn use_class_object(walker: auto, context: auto) {
    const cls_opt = switch (walker.bound.code_unit(context.lexical_scope)) {
        .File => null,
        .Function function => walker.bound.function_class(function),
        .FieldInitializer member => walker.bound.member_class(member),
    };
    if (cls := cls_opt) {
        walker.record_slot_use(context.function, walker.bound.class_scope[usize(cls)], walker.slot_class_object());
    }
}

pub fn use_arguments_binding(walker: auto, owner: auto, access: AccessKind, context: auto) {
    let creator_opt: WalkedFunctionId? = null;
    switch (owner) {
        .File => {
            if (walker.walk.wrapper.has_parameters()) {
                creator_opt = MODULE_BODY_WALKED_ID;
            } else {
                return;
            }
        }
        .FieldInitializer => { return; }
        .Function function => {
            walker.walk.functions_that_name_arguments.append(function) catch {};
            creator_opt = walker.walk.function_of_fn.items[usize(function)];
        }
    }
    const scope = walker.bound.top_scope(walker.hir, owner);
    walker.record_slot_use(context.function, scope, walker.slot_arguments_binding());
    if (creator := creator_opt) {
        walker.record_slot_use(creator, scope, walker.slot_arguments());
    }
    if (access == AccessKind.Store) {
        walker.record_slot_store(context, scope, walker.slot_arguments_binding());
    }
}

fn record_eval_use(walker: auto, context: auto, binding: auto, time: u32) {
    walker.walk.record_use_and_eval(context.function, binding, time);
}

pub fn visit_direct_eval(
    allocator: std.mem.Allocator,
    walker: auto,
    call: ExprId,
    eval_scope: auto,
    context: auto,
    commonjs_mod: auto,
    class_mod: auto,
)! {
    const hir = walker.hir;
    const bound = walker.bound;
    const time = walker.tick();
    for (symbol of bound.ids(eval_scope.symbols)) {
        const sym_binding = walker.make_symbol_binding_ref(symbol);
        record_eval_use(walker, context, sym_binding, time);
        walker.record_store(context, sym_binding);
    }
    walker.walk.push_eval_under_names_of_file(context.function, time);

    const is_repeated_or_guarded = context.enclosing_try != null || context.runs.is_in_loop();
    if (is_repeated_or_guarded && context.function == MODULE_BODY_WALKED_ID) {
        for (symbol of bound.ids(eval_scope.names_of_file())) {
            walker.record_symbol_store(context, symbol);
        }
    }
    visit_constructor_symbols(allocator, walker, eval_scope, context)?;

    const first_use = walker.walk.uses.items.len;
    use_this(walker, context);
    use_new_target(walker, context);
    use_home_object(walker, context);
    let use_idx = first_use;
    while (use_idx < walker.walk.uses.items.len) : (use_idx += 1) {
        const entry = walker.walk.uses.items[use_idx];
        walker.walk.push_eval_use(entry.function, entry.binding, time);
    }

    record_eval_function_slots(walker, eval_scope, context, time);
    if (walker.walk.wrapper.has_parameters()) {
        for (variable of commonjs_mod.undeclared_wrapper_parameters(bound)) {
            const slot = walker.slot_commonjs(variable);
            const binding = walker.make_slot_binding_ref(walker.file_scope, slot);
            record_eval_use(walker, context, binding, time);
            walker.record_slot_store(context, walker.file_scope, slot);
        }
    }

    const search = ScopeObjectSearchRequest{
        start: eval_scope.scope,
        until: SCOPE_ID_NONE,
        declaring_scope: SCOPE_ID_NONE,
        pos: hir.exprAt(call).pos,
        asks_with_objects_alone: false,
    };
    walker.record_scope_objects(context.function, search);

    let prev_kind = bound.block_scope_kind();
    let cur_opt = eval_scope.scope.some();
    while (scope := cur_opt) {
        const cur_kind = bound.scopes[usize(scope)].kind;
        const inside = prev_kind;
        prev_kind = cur_kind;
        cur_opt = bound.runtime_parent_scope(hir, scope).some();

        const cls = switch (cur_kind) {
            .Class c => c,
            else => continue,
        };
        if (inside == .BaseExpression) {
            continue;
        }
        const compiled = walker.input.compiled;
        const signed = walker.input.fields_under_signed_members;
        for (slot of class_mod.class_slots(hir, bound, compiled, signed, cls)) {
            switch (slot) {
                .ComputedKey, .DecoratorState => {}
                else => {
                    const binding = walker.make_class_slot_binding_ref(scope, slot);
                    record_eval_use(walker, context, binding, time);
                }
            }
        }
    }
}

fn visit_constructor_symbols(
    allocator: std.mem.Allocator,
    walker: auto,
    eval_scope: auto,
    context: auto,
)! {
    const hir = walker.hir;
    const bound = walker.bound;
    if (eval_scope.constructor_symbols.is_empty()) {
        return;
    }
    const in_constructors = walker.fields_evaluated_in_constructors.items;
    let scopes = std.array_list.Managed(ScopeId).init(allocator);
    defer scopes.deinit();

    let cur_opt = eval_scope.scope.some();
    while (scope := cur_opt) {
        cur_opt = bound.runtime_parent_scope(hir, scope).some();
        const field = switch (bound.scopes[usize(scope)].kind) {
            .FieldInitializer f => f,
            else => continue,
        };
        if (constructor := bound.constructor_of_field_value(hir, scope)) {
            if (contains_member(in_constructors, field)) {
                scopes.append(bound.fns[usize(constructor)].scope)?;
            }
        }
    }

    for (symbol of bound.ids(eval_scope.constructor_symbols)) {
        if (contains_scope(scopes.items, bound.symbol_scope(symbol))) {
            const binding = walker.make_symbol_binding_ref(symbol);
            record_eval_use(walker, context, binding, 0);
            walker.record_store(context, binding);
            walker.walk.symbol_initializations.items[usize(symbol)] = null;
        }
    }
}

fn record_eval_arguments_slots(walker: auto, eval_scope: auto, context: auto, time: u32) {
    const scope = context.lexical_scope;
    const arg_binding = walker.make_slot_binding_ref(scope, walker.slot_arguments());
    const arg_bind_ref = walker.make_slot_binding_ref(scope, walker.slot_arguments_binding());
    record_eval_use(walker, context, arg_binding, time);
    record_eval_use(walker, context, arg_bind_ref, time);
    if (eval_scope.is_sloppy) {
        walker.record_slot_store(context, scope, walker.slot_arguments_binding());
    }
}

fn record_eval_function_slots(walker: auto, eval_scope: auto, context: auto, time: u32) {
    const scope = context.lexical_scope;
    let function: FnId = 0;
    switch (walker.bound.code_unit(scope)) {
        .Function f => function = f,
        .File => {
            if (walker.walk.wrapper.has_parameters()) {
                record_eval_arguments_slots(walker, eval_scope, context, time);
            }
            return;
        }
        .FieldInitializer member => {
            if (contains_member(walker.fields_evaluated_in_constructors.items, member)) {
                record_eval_arguments_slots(walker, eval_scope, context, time);
            }
            return;
        }
    }
    const kind = walker.hir.runtime_function_kind(function);
    record_eval_arguments_slots(walker, eval_scope, context, time);
    if (kind == .Constructor) {
        walker.record_slot_store(context, scope, walker.slot_this());
        walker.walk.push_this_binding(scope, false);
        use_lexical_slot(walker, context, walker.slot_callee());
        walker.walk.push_function_reference(context.function, function);
    }
}
