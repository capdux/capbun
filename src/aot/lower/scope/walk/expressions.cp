// Source: bun-v1.5.0 src/aot/lower/scope/walk/expressions.rs | Eco: decouple
import builtins_id from "../../../builtins/id.cp";
import builtins_table from "../../../builtins/table.cp";
import ir_keys from "../../../ir/keys.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const BuiltinScope = builtins_table.Scope;
pub const ClassSlot = ir_keys.ClassSlot;

pub const CallId = u32;
pub const ExprId = u32;
pub const FnId = u32;
pub const JsxId = u32;
pub const MemberId = u32;
pub const PatId = u32;
pub const PropId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;

pub enum CommonJsVariable: u8 { Exports, Module, Require, Filename, Dirname, }

pub enum Access: u8 { Read, Store, }

pub enum PatternRole: u8 { UnstoredVar, StoredVar, LexicalDeclaration, Parameter, }

pub enum Runs: u8 { Always, Conditionally, }

pub union(enum) ArgumentRead {
    Count,
    At: u32,
}

pub struct DeclarationRead {
    symbol: SymbolId,
    function: FnId,
    owner: u32,
    reader: u32,
    runs: Runs,
    time: u32,
}

pub struct ScopeObjectSearch { start: ScopeId, until: ScopeId, declaring_scope: ScopeId, pos: u32, asks_with_objects_alone: bool, }

pub union(enum) PatternNode {
    Pattern: PatId,
    Expr: ExprId,
}

pub fn has_module_operation(site: auto, answer: auto, argument_count: usize, is_type_settled: bool): bool {
    switch (site.kind) {
        .Require, .ImportMetaRequire => {
            switch (answer) {
                .Computed => return argument_count <= 1 || is_type_settled,
                .Module, .Failed, .Erased => return true,
            }
        }
        .GetBuiltinModule => {
            switch (answer) {
                .Module, .Erased => return true,
                .Computed, .Failed => return false,
            }
        }
        .RequireResolve => return argument_count <= 1,
        .ImportMetaResolve => {
            switch (answer) {
                .Module mod_ref => {
                    switch (mod_ref) {
                        .External => return false,
                        else => return site.consults_resolver && argument_count == 1,
                    }
                }
                .Computed => {
                    if (argument_count != 1) return false;
                    switch (site.specifier) {
                        .Constant => return false,
                        else => return true,
                    }
                }
                .Failed, .Erased => return false,
            }
        }
        else => return false,
    }
}

pub fn visit_expression(walker: auto, expression: ExprId, context: auto, mods: auto)! {
    if (expression == walker.hir.EXPR_NONE || walker.decisions.is_dead_expr(expression)) return;
    switch (walker.decisions.decision(expression)) {
        .Unknown => {}
        else => { return; }
    }
    if (expression == walker.literal_of_bodies) return;
    const expr_kind = walker.hir.exprAt(expression).kind;
    switch (expr_kind) {
        .Cond cond => { * = note_name_that_nobody_looks_at(walker, cond.test_expr); }
        .Unary unary => { if (unary.op == .Not || unary.op == .Typeof) * = note_name_that_nobody_looks_at(walker, unary.operand); }
        .Binary bin => { if (bin.op == .And) * = note_name_that_nobody_looks_at(walker, bin.left); }
        else => {}
    }
    switch (expr_kind) {
        .Object properties => note_functions_laid_in_literal(walker, properties)?,
        else => {}
    }
    switch (expr_kind) {
        .Ident => visit_identifier(walker, expression, context, mods)?,
        .This => walker.use_this(context)?,
        .NewTarget => walker.use_new_target(context)?,
        .Dot dot => visit_member(walker, expression, dot.obj, walker.hir.EXPR_NONE, context, mods)?,
        .Index idx => visit_member(walker, expression, idx.obj, idx.index, context, mods)?,
        .PrivateIdentifier => record_private_name(walker, expression, context, mods)?,
        .Call call => visit_call(walker, expression, call, context, mods)?,
        .New call => visit_call(walker, expression, call, context, mods)?,
        .TaggedTemplate call => {
            const file = walker.input.file;
            const modules = walker.input.modules;
            if (modules.has_template_objects_of_each_run(file)) {
                const slot = .{ .TemplateObject = expression };
                walker.record_slot_use(context.function, walker.file_scope, slot)?;
                walker.record_slot_store(context, walker.file_scope, slot)?;
            }
            visit_call(walker, expression, call, context, mods)?;
        }
        .Unary unary => {
            const ops: [1]ExprId = [unary.operand];
            push_operands_of_store(walker, ops[0..1], context)?;
        }
        .Assign assign => {
            if (is_assignment_pattern(walker, assign.target)) {
                const ops: [2]ExprId = [assign.value, assign.target];
                push_operands_of_store(walker, ops[0..2], context)?;
            } else {
                const ops: [2]ExprId = [assign.target, assign.value];
                push_operands_of_store(walker, ops[0..2], context)?;
            }
        }
        .Fn function => {
            if (context.runs == .Always) walker.walk.makers_of_closures_in_every_run.append(context.function)?;
            walker.visit_function(function, context.function)?;
        }
        .Class cls_id => walker.visit_class(cls_id, context)?,
        .Jsx jsx => visit_jsx(walker, expression, jsx, context, mods)?,
        .Missing,
        .Super,
        .Null,
        .True,
        .False,
        .Number,
        .String,
        .BigInt,
        .Regex,
        .JsxText => {}
        .ImportMeta => { if (walker.input.modules.has_instances(walker.input.file)) walker.record_slot_use(context.function, walker.file_scope, .ModuleInstance)?; }
        .Binary bin => {
            const ops: [2]ExprId = [bin.left, bin.right];
            walker.push_present_expressions(ops[0..2], context)?;
        }
        .Cond cond => {
            const branches = walker.hir.branches(cond.branches);
            const ops: [3]ExprId = [cond.test_expr, branches.yes, branches.no];
            walker.push_present_expressions(ops[0..3], context)?;
        }
        .Spread operand => {
            const ops: [1]ExprId = [operand];
            walker.push_present_expressions(ops[0..1], context)?;
        }
        .Await operand => {
            const ops: [1]ExprId = [operand];
            walker.push_present_expressions(ops[0..1], context)?;
        }
        .As as_expr => {
            const ops: [1]ExprId = [as_expr.expr];
            walker.push_present_expressions(ops[0..1], context)?;
        }
        .NonNull operand => {
            const ops: [1]ExprId = [operand];
            walker.push_present_expressions(ops[0..1], context)?;
        }
        else => walker.push_evaluated_children(expression, context)?,
    }
}

fn push_operands_of_store(walker: auto, operands: []const ExprId, context: auto)! {
    const first_pending: u32 = @intCast(walker.pending_stores.items.len);
    walker.push_expressions(operands, context)?;
    walker.push_task(.{ .EndStores = .{ .first_pending = first_pending } }, context)?;
}

fn is_assignment_pattern(walker: auto, target_raw: ExprId): bool {
    const target = walker.hir.skip_type_assertions(target_raw);
    switch (walker.hir.exprAt(target).kind) {
        .Array, .Object => return true,
        else => return false,
    }
}

pub fn note_name_that_nobody_looks_at(walker: auto, expression: ExprId): SymbolId? {
    if (expression == walker.hir.EXPR_NONE) return null;
    const name = walker.hir.skip_type_assertions(expression);
    switch (walker.hir.exprAt(name).kind) {
        .Ident => {}
        else => return null,
    }
    walker.is_only_called_or_tested[name] = true;
    switch (walker.bound.binding(name)) {
        .Symbol symbol => return symbol,
        else => return null,
    }
}

fn note_functions_laid_in_literal(walker: auto, properties: auto)! {
    let idx: u32 = 0;
    while (idx < properties.len) : (idx += 1) {
        const value = walker.hir.propAt(properties.at(idx)).value;
        if (value == walker.hir.EXPR_NONE) continue;
        let func_opt: FnId? = null;
        switch (walker.hir.exprAt(value).kind) {
            .Fn function => func_opt = function,
            .Ident => {
                switch (walker.bound.binding(value)) {
                    .Symbol symbol => {
                        if (init_decl := walker.bound.initializing_declaration(symbol)) {
                            switch (init_decl) {
                                .Fn function => func_opt = function,
                                else => {}
                            }
                        }
                    }
                    else => {}
                }
            }
            else => {}
        }
        if (function := func_opt) walker.walk.functions_laid_in_literals.append(function)?;
    }
}

fn visit_identifier(walker: auto, identifier: ExprId, context: auto, mods: auto)! {
    visit_name(walker, identifier, walker.bound.binding(identifier), context, mods)?;
}

fn visit_name(walker: auto, identifier: ExprId, binding: auto, context: auto, mods: auto)! {
    const bound = walker.bound;
    const function = context.function;
    const is_store = bound.is_store_target(identifier);
    switch (binding) {
        .Symbol symbol => {
            if (!walker.is_only_called_or_tested[identifier] || is_store) walker.walk.is_looked_at[symbol] = true;
            if (is_store) {
                walker.walk.symbol_stores.append(.{
                    .symbol = symbol,
                    .identifier = identifier,
                    .function = function,
                })?;
                walker.walk.last_store_times[symbol] = std.math.maxInt(u32);
                walker.pending_stores.append(symbol)?;
            }
        }
        else => {}
    }
    const access: Access = if (is_store) .Store else .Read;
    record_binding_use(walker, context, binding, access, mods)?;
    if (variable := find_value_of_run_behind(walker, identifier, binding, mods)) {
        record_binding_use(walker, context, .{ .CommonJs = variable }, .Read, mods)?;
    }
    if (start := bound.dynamic_lookup_scope(.{ .Expr = identifier })) {
        const looked_for = mods.lexical_owners.find_binding_looked_for(bound, start, binding);
        const decl_scope = declaring_scope(walker, looked_for);
        const search = ScopeObjectSearch{
            start: start,
            until: bound.dynamic_lookup_end(identifier, decl_scope),
            declaring_scope: decl_scope,
            pos: walker.hir.exprAt(identifier).pos,
            asks_with_objects_alone: false,
        };
        walker.record_scope_objects(function, search)?;
    }
}

fn find_value_of_run_behind(walker: auto, identifier: ExprId, binding: auto, mods: auto): CommonJsVariable? {
    const builtins = walker.input.builtins;
    const has_values_of_run = walker.walk.has_values_of_each_run
        || walker.walk.wrapper.keeps_first_exports();
    if (!has_values_of_run) return null;
    switch (binding) {
        .Symbol => {}
        else => return null,
    }
    const resolved = builtins.of_pure_expr(identifier) ?? return null;
    switch (resolved) {
        .Builtin path => {
            const locked = path.locked_builtin() ?? return null;
            const found = mods.commonjs.find_wrapper_path(builtins, locked) ?? return null;
            return found.variable;
        }
        else => return null,
    }
}

fn is_value_of_run(walker: auto, variable: auto, context: auto, mods: auto): bool {
    if (variable == .Exports && walker.walk.wrapper.keeps_first_exports()) return true;
    if (!walker.walk.has_values_of_each_run) return false;
    switch (variable) {
        .Exports => return true,
        .Module, .Require => {
            const key = walker.walk.functions.items[context.function].key;
            return !mods.commonjs.runs_within_file_body(walker.hir, walker.bound, key);
        }
        .Filename, .Dirname => return false,
    }
}

pub fn note_binding_is_looked_at(walker: auto, binding: auto) {
    switch (binding) {
        .Symbol symbol => walker.walk.is_looked_at[symbol] = true,
        else => {}
    }
}

pub fn record_binding_use(walker: auto, context: auto, binding: auto, access: Access, mods: auto)! {
    switch (binding) {
        .Symbol symbol => {
            walker.record_symbol_use(context, symbol)?;
            const hir = walker.hir;
            const bound = walker.bound;
            let owner_fn: FnId? = null;
            if (init_decl := bound.initializing_declaration(symbol)) {
                switch (init_decl) {
                    .Fn => {
                        switch (bound.code_unit(bound.symbol_scope(symbol))) {
                            .Function func_id => owner_fn = func_id,
                            else => {}
                        }
                    }
                    else => {}
                }
            }
            let owner_idx: u32? = null;
            if (func_id := owner_fn) {
                if (mapped := walker.walk.function_of_fn[func_id]) {
                    if (walker.walk.functions.items[mapped].creator != null) owner_idx = mapped;
                }
            }
            const wrapped = walker.input.modules.wrapped();
            if (owner := owner_idx) {
                const req_fn = wrapped.require_function(walker.input.file);
                let is_req_fn = false;
                if (r := req_fn) is_req_fn = (r == symbol);
                if (!is_req_fn) {
                    if (function := mods.scope.find_declaration_made_at_first_read(hir, bound, symbol)) {
                        const time = walker.tick();
                        walker.walk.declaration_reads.append(DeclarationRead{
                            symbol: symbol,
                            function: function,
                            owner: owner,
                            reader: context.function,
                            runs: context.runs,
                            time: time,
                        })?;
                        const is_made_at_entry = (context.runs != .Conditionally);
                        if (is_made_at_entry && owner == context.function) {
                            walker.walk.declarations_read_by_every_run.append(symbol)?;
                            walker.walk.makers_of_closures_in_every_run.append(owner)?;
                        }
                    }
                }
            }
            if (access == .Store) {
                walker.record_store(context, .{ .Symbol = symbol })?;
            }
        }
        .Arguments owner => walker.use_arguments_binding(owner, access, context)?,
        .CommonJs variable => {
            if (walker.walk.wrapper.slots().contains(variable)
                || is_value_of_run(walker, variable, context, mods))
            {
                const slot = .{ .CommonJs = variable };
                walker.record_slot_use(context.function, walker.file_scope, slot)?;
                if (access == .Store) walker.record_slot_store(context, walker.file_scope, slot)?;
            }
        }
        .Free => {}
    }
}

fn visit_member(walker: auto, access: ExprId, object: ExprId, index: ExprId, context: auto, mods: auto)! {
    const counted = mods.parameters.find_function_whose_arguments_are_counted(walker.hir, walker.bound, access);
    if (function := counted) {
        if (mapped := walker.walk.function_of_fn[function]) {
            if (mapped == context.function) {
                walker.walk.argument_reads.append(.{
                    .function = context.function,
                    .read = ArgumentRead{ Count: {} },
                })?;
                return;
            }
        }
    }
    if (module_expr := mods.import_sites.find_module_printed_as_require(walker.hir, walker.bound, access)) {
        visit_name(walker, module_expr, .{ .CommonJs = .Require }, context, mods)?;
    }
    if (walker.hir.exprAt(object).kind == .Super) {
        walker.use_this(context)?;
        walker.use_home_object(context)?;
    } else if (names_variable_of_inner_module(walker, access)) {
        return;
    } else {
        record_private_name(walker, access, context, mods)?;
        walker.push_task(.{ .Expression = object }, context)?;
    }
    if (index != walker.hir.EXPR_NONE) {
        walker.push_task(.{ .Expression = index }, context)?;
    } else {
        walker.number_walked += 1;
    }
}

fn names_variable_of_inner_module(walker: auto, access: ExprId): bool {
    if (walker.inner_module_parameters.len == 0) return false;
    const hir = walker.hir;
    let root = access;
    while (member := hir.member_key(root)) {
        root = hir.skip_type_assertions(member.object);
    }
    let is_parameter = false;
    switch (walker.bound.binding(root)) {
        .Symbol symbol => { if (hir.exprAt(root).kind == .Ident) is_parameter = binary_search_symbol(walker.inner_module_parameters, symbol); }
        else => {}
    }
    if (!is_parameter) return false;
    if (member := walker.input.modules.member(walker.input.file, access)) {
        switch (member) {
            .OnObject => return false,
            .Variable, .Copy, .Binding, .Undefined, .Marker => return true,
        }
    }
    return false;
}

fn binary_search_symbol(sorted: []const SymbolId, target: SymbolId): bool {
    let low: usize = 0;
    let high: usize = sorted.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = sorted[mid];
        if (cur == target) return true;
        if (cur < target) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return false;
}

fn note_names_handed_to_declaration(walker: auto, expression: ExprId, call: auto, callee: FnId)! {
    if (walker.hir.exprAt(expression).kind != .Call) return;
    const arguments = walker.hir.ids(call.args);
    for (argument of arguments) {
        if (walker.hir.exprAt(argument).kind == .Spread) return;
    }
    let idx: u32 = 0;
    while (idx < arguments.len) : (idx += 1) {
        if (name := note_name_that_nobody_looks_at(walker, arguments[idx])) {
            walker.walk.names_handed_to_declarations.append(.{
                .symbol = name,
                .callee = callee,
                .index = idx,
            })?;
        }
    }
}

fn visit_call(walker: auto, expression: ExprId, call_id: CallId, context: auto, mods: auto)! {
    const call = walker.hir.callAt(call_id);
    if (requests_inner_module(walker, expression, &call)) return;
    let binds_this_for_what_follows = false;
    if (walker.hir.exprAt(call.callee).kind == .Super) {
        const scope = context.lexical_scope;
        walker.use_this(context)?;
        walker.use_new_target(context)?;
        walker.record_slot_store(context, scope, .This)?;
        switch (walker.bound.code_unit(scope)) {
            .Function constructor => {
                let is_same_fn = false;
                if (mapped := walker.walk.function_of_fn[constructor]) is_same_fn = (mapped == context.function);
                binds_this_for_what_follows = is_same_fn
                    && walker.unconditional_calls_of_super.contains(expression);
                walker.record_slot_use(context.function, scope, .Callee)?;
                if (!binds_this_for_what_follows) {
                    const param_props = walker.hir.parameter_properties(constructor);
                    for (parameter of param_props) {
                        const decl = .{ .Param = walker.hir.paramAt(parameter).pat };
                        const symbol = walker.bound.declared_symbol(decl);
                        record_binding_use(walker, context, .{ .Symbol = symbol }, .Read, mods)?;
                    }
                }
                walker.walk.function_references.append(.{
                    .caller = context.function,
                    .callee = constructor,
                })?;
            }
            else => {}
        }
        walker.walk.this_bindings.append(.{
            .scope = scope,
            .unconditional = binds_this_for_what_follows,
        })?;
    } else {
        if (eval_scope := walker.bound.eval_scope(expression)) walker.visit_direct_eval(expression, eval_scope, context)?;
        record_argument_read(walker, &call, context, mods)?;
        if (written := mods.check_aot.find_super_call(walker.hir, walker.bound, expression)) {
            walker.use_new_target(context)?;
            walker.record_symbol_use(context, written.name)?;
        }
        const eval_inner = evaluates_inner_module(walker, expression, &call);
        const bound_mod = (walker.walk.wrapper.has_parameters() || walker.walk.has_values_of_each_run)
            && is_bound_module_call(walker, expression, &call, mods);
        const loads_module = eval_inner || bound_mod;
        const analysis = &walker.input.compiled.analysis;
        let is_site_of_require = false;
        if (site_idx := analysis.import_site_of_call(expression)) {
            switch (analysis.import_sites[site_idx].kind) {
                .Require => is_site_of_require = true,
                else => {}
            }
        }
        if ((loads_module || is_site_of_require)
            && is_value_of_run(walker, .Module, context, mods)
            && is_require_seen(walker, expression))
        {
            walker.record_slot_use(context.function, walker.file_scope, .{ .CommonJs = .Module })?;
        }
        const compares_callee = is_site_of_require && !loads_module;
        if (compares_callee && is_value_of_run(walker, .Require, context, mods)) {
            walker.record_slot_use(context.function, walker.file_scope, .{ .CommonJs = .Require })?;
        }
        if (self_call := mods.self_tail_calls.function_named_by_call(walker.hir, walker.bound, &call)) {
            if (mapped := walker.walk.function_of_fn[self_call.function]) {
                if (mapped == context.function) walker.walk.functions_calling_themselves.append(self_call.function)?;
            }
        }
        if (!loads_module) {
            const called_opt = mods.scope.find_declaration_called_by_name(walker.hir, walker.bound, expression);
            let matched_called = false;
            if (called := called_opt) {
                if (runs_behind_initialization(walker, &called, context)) {
                    matched_called = true;
                    walker.walk.function_references.append(.{
                        .caller = context.function,
                        .callee = called.function,
                    })?;
                    walker.walk.calls_by_name.append(.{
                        .expression = expression,
                        .function = called.function,
                    })?;
                    note_names_handed_to_declaration(walker, expression, &call, called.function)?;
                    const tick_now = walker.tick();
                    walker.walk.sites_that_start.append(.{
                        .function = called.function,
                        .caller = context.function,
                        .time = tick_now,
                    })?;
                    if (init_sym := called.initialized) walker.walk.names_called.append(init_sym)?;
                }
            }
            if (!matched_called) {
                if (walker.hir.exprAt(expression).kind == .Call) * = note_name_that_nobody_looks_at(walker, call.callee);
                walker.push_task(.{ .Expression = call.callee }, context)?;
            }
        }
    }
    walker.push_expressions(walker.hir.ids(call.args), context)?;
    if (binds_this_for_what_follows) {
        const scope = context.lexical_scope;
        walker.push_task(.{ .InitializeSlot = .{ .scope = scope, .slot = .This } }, context)?;
    }
}

fn runs_behind_initialization(walker: auto, called: auto, context: auto): bool {
    const symbol = called.initialized ?? return true;
    const scope = walker.bound.symbol_scope(symbol);
    let owner_fn: FnId = 0;
    switch (walker.bound.code_unit(scope)) {
        .Function f => owner_fn = f,
        else => return false,
    }
    const owner = walker.walk.function_of_fn[owner_fn];
    const callee = walker.walk.function_of_fn[called.function];
    let is_behind = (walker.walk.symbol_initializations[symbol] != null);
    let current = context.function;
    while (true) {
        if (o := owner) if (current == o) break;
        if (c := callee) if (current == c) return true;
        const walked = walker.walk.functions.items[current];
        let same_creator = false;
        if (cr := walked.creator) if (o := owner) same_creator = (cr == o);
        const is_hoisted_in_owner = (walked.hoisted_to != null && same_creator);
        if (is_hoisted_in_owner) is_behind = false;
        if (creator := walked.creator) {
            current = creator;
        } else {
            return false;
        }
    }
    return is_behind;
}

fn is_require_seen(walker: auto, call: ExprId): bool {
    const modules = walker.input.modules;
    const file = walker.input.file;
    if (site := modules.site(file, call)) {
        switch (site) {
            .Evaluate eval_site => return eval_site.records,
            .AsToday => return modules.keeps_module_object(.{ .File = file }),
        }
    }
    return modules.keeps_module_object(.{ .File = file });
}

fn requests_inner_module(walker: auto, expression: ExprId, call: auto): bool {
    const modules = walker.input.modules;
    const file = walker.input.file;
    return call.args.len == 2
        && modules.inner_modules(file).len > 0
        && modules.requested_module(file, expression) != null;
}

fn evaluates_inner_module(walker: auto, expression: ExprId, call: auto): bool {
    const modules = walker.input.modules;
    const file = walker.input.file;
    if (modules.inner_modules(file).len == 0) return false;
    const wrapped = modules.wrapped();
    if (call.args.len > 1 && !wrapped.is_start_of_bundle(file, expression)) return false;
    if (site := modules.stored_site(file, expression)) {
        switch (site) {
            .Evaluate eval_site => {
                switch (eval_site.target) {
                    .Inner => return true,
                    else => return false,
                }
            }
            .AsToday => return false,
        }
    }
    return false;
}

fn is_bound_module_call(walker: auto, expression: ExprId, call: auto, mods: auto): bool {
    const hir = walker.hir;
    const bound = walker.bound;
    const analysis = &walker.input.compiled.analysis;
    if (hir.exprAt(expression).kind != .Call) return false;
    const site_idx = analysis.import_site_of_call(expression) ?? return false;
    const site = analysis.import_sites[site_idx];
    for (argument of hir.ids(call.args)) {
        if (hir.exprAt(argument).kind == .Spread) return false;
    }
    let given = call.args;
    switch (site.kind) {
        .Require => {
            if (found := mods.import_sites.find_require_call(
                hir,
                bound,
                walker.decisions,
                call.callee,
                call.args,
            )) {
                switch (found.form) {
                    .Direct => given = found.args,
                    .Call, .Apply => return false,
                }
            }
        }
        else => {}
    }
    const modules = walker.input.modules;
    const answer = modules.find_site_answer(walker.input.file, site.kind) ?? return false;
    const names = analysis.alternatives_of(&site.specifier);
    const is_type_settled = mods.module.has_settled_type(hir, &site, names, given);
    return has_module_operation(&site, answer, given.len, is_type_settled)
        && is_bound_module_callee(walker, call.callee, mods);
}

fn is_bound_module_callee(walker: auto, callee_raw: ExprId, mods: auto): bool {
    const hir = walker.hir;
    const bound = walker.bound;
    const builtins = walker.input.builtins;
    const callee = hir.skip_type_assertions(callee_raw);
    const callee_res = builtins.of_expr(callee) ?? return false;
    switch (callee_res) {
        .Builtin => {}
        else => return false,
    }
    const printed_as_require = mods.import_sites.find_module_printed_as_require(hir, bound, callee);
    let root = callee;
    if (printed_as_require == null) {
        if (member := hir.member_key(callee)) root = hir.skip_type_assertions(member.object);
    }
    const root_res = builtins.of_expr(root) ?? return false;
    const root_path = switch (root_res) {
        .Builtin path => path,
        else => return false,
    };
    const name = printed_as_require ?? root;
    if (hir.exprAt(name).kind != .Ident) return false;
    switch (bound.binding(name)) {
        .CommonJs => {}
        else => return false,
    }
    if (bound.dynamic_lookup_scope(.{ .Expr = name }) != null) {
        return false;
    }
    if (builtins_table.entry(root_path.id).scope != .Module) return false;
    if (root_path.mutability != .AlwaysLocked) return false;
    if (root != callee && root_path.id == .ModuleRequire
        && mods.import_sites.may_require_get_members(hir, bound))
    {
        return false;
    }
    return true;
}

fn record_argument_read(walker: auto, call: auto, context: auto, mods: auto)! {
    const callee = walker.hir.skip_type_assertions(call.callee);
    const resolved = walker.input.builtins.of_expr(callee) ?? return;
    let read_opt: ArgumentRead? = null;
    switch (resolved) {
        .Intrinsic intr => {
            switch (intr) {
                .ArgumentCount => {
                    read_opt = ArgumentRead{ Count: {} };
                }
                .Argument => {
                    if (pos := mods.parameters.literal_argument_position(walker.hir, call)) {
                        read_opt = ArgumentRead{ At: pos };
                    }
                }
                else => {}
            }
        }
        else => {}
    }
    if (read := read_opt) {
        walker.walk.argument_reads.append(.{
            .function = context.function,
            .read = read,
        })?;
    }
}

fn use_jsx_import(walker: auto, imp: auto, context: auto, mods: auto)! {
    if (mods.plan.is_instance_jsx_import(walker.input, imp)) {
        const file_scope = walker.bound.top_scope(walker.hir, .File);
        walker.record_slot_use(context.function, file_scope, .ModuleInstance)?;
    }
}

fn visit_jsx(walker: auto, expression: ExprId, jsx_id: JsxId, context: auto, mods: auto)! {
    const hir = walker.hir;
    const callee = mods.import_sites.jsx_callee(hir, walker.input.compiled.jsx_mode, jsx_id);
    if (callee.isJsxDev()) walker.use_this(context)?;
    switch (callee) {
        .Import imp => use_jsx_import(walker, imp, context, mods)?,
        else => {}
    }
    const jsx = hir.jsxAt(jsx_id);
    if (jsx.tag == hir.EXPR_NONE) use_jsx_import(walker, .Fragment, context, mods)?;
    for (binding of mods.walker.bindings_of(&walker.jsx_uses, expression)) {
        note_binding_is_looked_at(walker, binding);
        record_binding_use(walker, context, binding, .Read, mods)?;
    }
    const key_argument = mods.jsx.find_key_argument(hir, callee, jsx_id);
    const tag_ops: [1]ExprId = [jsx.tag];
    walker.push_expressions(tag_ops[0..1], context)?;
    let idx: u32 = 0;
    while (idx < jsx.attrs.len) : (idx += 1) {
        const attr_id = jsx.attrs.at(idx);
        const attr = hir.propAt(attr_id);
        if (key_argument != null && mods.import_sites.is_named_key(&attr)) continue;
        switch (hir.runtime_property_key(attr_id)) {
            .Computed key_expr => {
                const key_ops: [1]ExprId = [key_expr];
                walker.push_expressions(key_ops[0..1], context)?;
            }
            else => {}
        }
        const val_ops: [1]ExprId = [attr.value];
        walker.push_expressions(val_ops[0..1], context)?;
    }
    walker.push_expressions(hir.ids(jsx.children), context)?;
    if (key_prop := key_argument) {
        const k_ops: [1]ExprId = [hir.propAt(key_prop).value];
        walker.push_expressions(k_ops[0..1], context)?;
    }
}

fn record_private_name(walker: auto, reference: ExprId, context: auto, mods: auto)! {
    const hir = walker.hir;
    const bound = walker.bound;
    const function = context.function;
    const id = bound.private_name_of_reference(reference) ?? return;
    const name = bound.private_name(id);
    const scope = bound.class_scope[name.class_id];
    const brand: ClassSlot = switch (name.side) {
        .Static => ClassSlot{ ClassObject: {} },
        .Instance => blk: {
            const first: MemberId? = switch (name.members) {
                .Field member => mods.class_mod.find_first_of_more_private_names(hir, name.class_id, member),
                .AutoAccessor member => mods.class_mod.find_first_of_more_private_names(hir, name.class_id, member),
                .Method, .Accessor => null,
            };
            if (f := first) {
                break :blk ClassSlot{ TokenOfMorePrivateNames: f };
            }
            break :blk ClassSlot{ ClassToken: {} };
        },
    };
    walker.record_slot_use(function, scope, .{ .Class = brand })?;
    let fn0: MemberId? = null;
    let fn1: MemberId? = null;
    let field: MemberId? = null;
    switch (name.members) {
        .Field member => field = member,
        .Method member => fn0 = member,
        .Accessor acc => {
            fn0 = acc.getter;
            fn1 = acc.setter;
        }
        .AutoAccessor member => {
            if (mods.class_mod.has_decorators(hir, hir.memberAt(member).modifiers)) fn0 = member;
            field = member;
        }
    }
    if (m0 := fn0) {
        walker.record_slot_use(function, scope, .{ .Class = ClassSlot{ PrivateMethod: m0 } })?;
    }
    if (m1 := fn1) {
        walker.record_slot_use(function, scope, .{ .Class = ClassSlot{ PrivateMethod: m1 } })?;
    }
    if (f := field) {
        if (mods.class_mod.has_private_static_storage(hir, f)) {
            walker.record_slot_use(function, scope, .{ .Class = ClassSlot{ StaticField: f } })?;
        }
    }
}

fn declaring_scope(walker: auto, binding: auto): ScopeId {
    switch (binding) {
        .Symbol symbol => return walker.bound.symbol_scope(symbol),
        .Arguments owner => {
            if (owner.isFile() && !walker.walk.wrapper.has_parameters()) return walker.bound.SCOPE_NONE;
            return walker.bound.top_scope(walker.hir, owner);
        }
        .CommonJs, .Free => return walker.bound.SCOPE_NONE,
    }
}

pub fn visit_pattern(allocator: std.mem.Allocator, walker: auto, pattern: PatId, role: PatternRole, context: auto)! {
    const hir = walker.hir;
    if (pattern != hir.PAT_NONE && hir.patAt(pattern).kind == .Ident) {
        switch (role) {
            .UnstoredVar => { return; }
            .StoredVar => record_declarator_store(walker, pattern, context)?,
            .LexicalDeclaration, .Parameter => {}
        }
        switch (walker.bound.initialized_binding(pattern)) {
            .Symbol symbol => {
                if (role == .Parameter) {
                    walker.push_task(.{ .InitializeParameter = symbol }, context)?;
                } else {
                    walker.push_task(.{ .InitializeSymbol = symbol }, context)?;
                }
            }
            else => {}
        }
        return;
    }
    let initialized = std.array_list.Managed(SymbolId).init(allocator);
    defer initialized.deinit();
    let pending = std.array_list.Managed(PatternNode).init(allocator);
    defer pending.deinit();
    if (pattern != hir.PAT_NONE) {
        pending.append(PatternNode{ Pattern: pattern })?;
    }
    while (pending.items.len > 0) {
        const node = pending.pop().?;
        let cur_pat: PatId = 0;
        switch (node) {
            .Pattern p => cur_pat = p,
            .Expr expression => {
                const ops: [1]ExprId = [expression];
                walker.push_expressions(ops[0..1], context)?;
                continue;
            }
        }
        const first_part = pending.items.len;
        switch (hir.patAt(cur_pat).kind) {
            .Ident => {
                switch (role) {
                    .UnstoredVar => continue,
                    .StoredVar => record_declarator_store(walker, cur_pat, context)?,
                    .LexicalDeclaration, .Parameter => {}
                }
                switch (walker.bound.initialized_binding(cur_pat)) {
                    .Symbol symbol => initialized.append(symbol)?,
                    else => {}
                }
            }
            .Missing => {}
            .Object properties => {
                let idx: u32 = 0;
                while (idx < properties.len) : (idx += 1) {
                    const prop_id = properties.at(idx);
                    switch (hir.runtime_binding_key(prop_id)) {
                        .Computed key_expr => {
                            pending.append(PatternNode{ Expr: key_expr })?;
                        }
                        else => {}
                    }
                    const prop = hir.bindingPropAt(prop_id);
                    pending.append(PatternNode{ Expr: prop.default })?;
                    if (prop.value != hir.PAT_NONE) {
                        pending.append(PatternNode{ Pattern: prop.value })?;
                    }
                }
            }
            .Array elements => {
                let idx: u32 = 0;
                while (idx < elements.len) : (idx += 1) {
                    const elem = hir.arrayPatElemAt(elements.at(idx));
                    pending.append(PatternNode{ Expr: elem.default })?;
                    if (elem.pat != hir.PAT_NONE) {
                        pending.append(PatternNode{ Pattern: elem.pat })?;
                    }
                }
            }
        }
        reverse_pattern_nodes(pending.items[first_part..]);
    }
    for (symbol of initialized.items) {
        if (role == .Parameter) {
            walker.push_task(.{ .InitializeParameter = symbol }, context)?;
        } else {
            walker.push_task(.{ .InitializeSymbol = symbol }, context)?;
        }
    }
}

fn reverse_pattern_nodes(slice: []PatternNode) {
    if (slice.len < 2) return;
    let left: usize = 0;
    let right: usize = slice.len - 1;
    while (left < right) {
        const tmp = slice[left];
        slice[left] = slice[right];
        slice[right] = tmp;
        left += 1;
        right -= 1;
    }
}

fn record_declarator_store(walker: auto, name: PatId, context: auto)! {
    const bound = walker.bound;
    const binding = bound.initialized_binding(name);
    switch (binding) {
        .Symbol symbol => {
            walker.record_store(context, .{ .Symbol = symbol })?;
        }
        .Arguments owner => walker.use_arguments_binding(owner, .Store, context)?,
        .CommonJs, .Free => {}
    }
    if (start := bound.dynamic_lookup_scope(.{ .Pat = name })) {
        const decl_scope = declaring_scope(walker, binding);
        const search = ScopeObjectSearch{
            start: start,
            until: decl_scope,
            declaring_scope: decl_scope,
            pos: walker.hir.patAt(name).pos,
            asks_with_objects_alone: false,
        };
        walker.record_scope_objects(context.function, search)?;
    }
}
