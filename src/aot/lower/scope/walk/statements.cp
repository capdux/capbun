// Source: bun-v1.5.0 src/aot/lower/scope/walk/statements.rs | Eco: decouple

import walk_mod from "../walk.cp";

pub const Access = walk_mod.Access;
pub const WalkContext = walk_mod.WalkContext;
pub const PatternRole = walk_mod.PatternRole;
pub const Runs = walk_mod.Runs;
pub const WalkTask = walk_mod.WalkTask;
pub const WalkedLoop = walk_mod.WalkedLoop;
pub const WalkedTry = walk_mod.WalkedTry;
pub const StartSite = walk_mod.StartSite;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const StmtId = u32;
pub const ExprId = u32;
pub const BindingRef = u64;

enum DeclaredIn {
    Statement,
    LoopHead,
}

pub fn visit_statement(allocator: std.mem.Allocator, walker: auto, statement: StmtId, context: WalkContext)! {
    if (statement.is_none() || walker.decisions.is_dead_stmt(statement)) {
        return;
    }
    const is_module_body = walker.walk.functions.items[context.function.index()].creator == null;
    if (is_module_body && walker.input.modules.erased(walker.input.file, statement)) {
        note_functions_exported_early(allocator, walker, statement, context)?;
        return;
    }
    const hir = walker.hir;
    const bound = walker.bound;
    const own_scope = bound.own_scope(statement);
    const outer_scope = bound.scope_of_stmt(statement);
    walker.enter_scope(own_scope, context);

    switch (hir.stmtAt(statement).kind) {
        .Expr expression => {
            const is_always = switch (context.runs) {
                .Always => true,
                else => false,
            };
            if (is_always) {
                switch (hir.exprAt(expression).kind) {
                    .Call call_id => {
                        switch (hir.exprAt(hir.callAt(call_id).callee).kind) {
                            .Super => { walker.unconditional_calls_of_super.put(expression, {}) catch {}; }
                            else => {}
                        }
                    }
                    else => {}
                }
            }
        }
        else => {}
    }

    switch (hir.stmtAt(statement).kind) {
        .Expr expression, .Return expression, .Throw expression => {
            const single: [1]ExprId = [expression];
            walker.push_expressions(single[0..1], context);
        }
        .ExportNamed => {}
        .ExportDefault value => {
            const single: [1]ExprId = [value];
            walker.push_expressions(single[0..1], context);
            const symbol = bound.declared_symbol(.{ ExportExpr: statement });
            push_initialization(walker, symbol, context);
        }
        .ExportAssign value => {
            if (walker.walk.wrapper.slots().contains_module()) {
                walker.record_commonjs_module_slot_use(context.function, walker.file_scope);
            }
            const single: [1]ExprId = [value];
            walker.push_expressions(single[0..1], context);
        }
        .Var declarations => {
            visit_variables(walker, declarations, DeclaredIn.Statement, context);
        }
        .Fn function => {
            walker.visit_function_statement(statement, function, context);
        }
        .Class cls_id => {
            if (hir.classAt(cls_id).flags.is_ambient()) return;
            walker.visit_class(cls_id, context);
            push_initialization(walker, bound.declared_symbol(.{ Class: cls_id }), context);
        }
        .Enum enum_id => {
            if (hir.enumAt(enum_id).flags.is_ambient()) return;
            push_initialization(walker, bound.declared_symbol(.{ Enum: enum_id }), context);
            enter_container_scope(walker, bound.enum_scope[enum_id], context);
            for (member_id of hir.enumAt(enum_id).members.iter()) {
                const member = hir.enumMemberAt(member_id);
                const pair: [2]ExprId = [member.computed_name, member.init];
                walker.push_expressions(pair[0..2], context);
            }
        }
        .Module mod_id => {
            if (bound.makes_namespace_object(hir, mod_id)) {
                push_initialization(walker, bound.declared_symbol(.{ Module: mod_id }), context);
                enter_container_scope(walker, bound.module_scope[mod_id], context);
                walker.push_statement_ids(hir.moduleAt(mod_id).body, context);
            }
        }
        .ImportEquals imp => {
            const root_binding = bound.entity_root_binding(imp);
            walker.note_binding_is_looked_at(root_binding);
            walker.record_binding_use(context, root_binding, Access.Read);
            const symbol = bound.declared_symbol(.{ ImportEquals: imp });
            push_initialization(walker, symbol, context);
        }
        .If info => {
            walker.note_name_that_nobody_looks_at(info.test_expr);
            const single: [1]ExprId = [info.test_expr];
            walker.push_expressions(single[0..1], context);
            const arms: [2]StmtId = [info.yes, info.no];
            walker.push_statements(arms[0..2], context.conditional());
        }
        .Labeled info => {
            const single: [1]StmtId = [info.body];
            walker.push_statements(single[0..1], context.conditional());
        }
        .Block list => {
            walker.push_statement_ids(list, context);
        }
        .With info => {
            walker.record_with_slot_use(context.function, own_scope);
            const single: [1]ExprId = [info.object];
            walker.push_expressions(single[0..1], context);
            const body_arr: [1]StmtId = [info.body];
            walker.push_statements(body_arr[0..1], context.conditional());
        }
        .Switch info => {
            if (own_scope.is_some()) {
                walker.walk.is_switch_scope.items[own_scope] = true;
            }
            const single: [1]ExprId = [info.expr];
            walker.push_expressions(single[0..1], context);
            for (case_id of info.cases.iter()) {
                const test_arr: [1]ExprId = [hir.caseAt(case_id).test_expr];
                walker.push_expressions(test_arr[0..1], context);
            }
            for (case_id of info.cases.iter()) {
                walker.push_statement_ids(hir.caseAt(case_id).body, context.conditional());
            }
        }
        .For info => {
            const init_arr: [1]StmtId = [info.init];
            walker.push_statements(init_arr[0..1], context);
            const boundary = if (own_scope.is_some()) own_scope else outer_scope;
            const inner = enter_loop(allocator, walker, statement, boundary, context)?;
            const exprs: [2]ExprId = [info.test_expr, info.update];
            walker.push_expressions(exprs[0..2], inner);
            push_loop_body(walker, info.body, inner);
        }
        .ForIn info, .ForOf info => {
            switch (hir.stmtAt(info.left).kind) {
                .Var declarations => {
                    for (decl_id of declarations.iter()) {
                        const init_arr: [1]ExprId = [hir.varDeclAt(decl_id).init];
                        walker.push_expressions(init_arr[0..1], context);
                    }
                }
                else => {}
            }
            const expr_arr: [1]ExprId = [info.expr];
            walker.push_expressions(expr_arr[0..1], context);
            const inner = enter_loop(allocator, walker, statement, outer_scope, context)?;
            switch (hir.stmtAt(info.left).kind) {
                .Var declarations => visit_variables(walker, declarations, DeclaredIn.LoopHead, inner),
                else => {
                    const left_arr: [1]StmtId = [info.left];
                    walker.push_statements(left_arr[0..1], inner);
                }
            }
            push_loop_body(walker, info.body, inner);
        }
        .While info, .DoWhile info => {
            const inner = enter_loop(allocator, walker, statement, outer_scope, context)?;
            const test_arr: [1]ExprId = [info.test_expr];
            walker.push_expressions(test_arr[0..1], inner);
            push_loop_body(walker, info.body, inner);
        }
        .Try info => {
            const cond_ctx = context.conditional();
            const index = u32(walker.walk.tries.items.len);
            walker.walk.tries.append(WalkedTry{
                statement: statement,
                boundary: outer_scope,
                function: cond_ctx.function,
                parent: cond_ctx.enclosing_try,
                stored: std.array_list.Managed(BindingRef).init(allocator),
                size: walker.number_walked,
            })?;
            const covered = WalkContext{
                function: cond_ctx.function,
                lexical_scope: cond_ctx.lexical_scope,
                runs: cond_ctx.runs,
                enclosing_try: index,
                is_in_closure: cond_ctx.is_in_closure,
            };
            const blk_arr: [1]StmtId = [info.block];
            walker.push_statements(blk_arr[0..1], covered);
            const around_handler = if (info.finalizer.is_some()) covered else cond_ctx;
            if (info.param.is_some()) {
                const pattern = hir.paramAt(info.param).pat;
                walker.visit_pattern(pattern, PatternRole.LexicalDeclaration, around_handler);
            }
            const h_arr: [1]StmtId = [info.handler];
            walker.push_statements(h_arr[0..1], around_handler);
            const f_arr: [1]StmtId = [info.finalizer];
            walker.push_statements(f_arr[0..1], cond_ctx);
            walker.push_task(WalkTask{ EndTry: index }, cond_ctx);
        }
        .Empty, .Debugger, .Break, .Continue, .Interface, .TypeAlias, .Import, .ExportStar, .ExportAsNamespace, .Directive => {}
    }
}

fn enter_container_scope(walker: auto, scope: ScopeId, context: WalkContext) {
    const parameter = walker.bound.container_parameter(scope);
    walker.push_task(WalkTask{ InitializeParameter: parameter }, context);
    walker.enter_scope(scope, context);
}

pub fn push_initialization(walker: auto, symbol: SymbolId, context: WalkContext) {
    walker.push_task(WalkTask{ InitializeSymbol: symbol }, context);
}

fn push_loop_body(walker: auto, body: StmtId, inner: WalkContext) {
    const arr: [1]StmtId = [body];
    walker.push_statements(arr[0..1], inner);
    switch (inner.runs) {
        .InLoop index => walker.push_task(WalkTask{ EndLoop: index }, inner),
        else => {}
    }
}

fn enter_loop(
    allocator: std.mem.Allocator,
    walker: auto,
    statement: StmtId,
    boundary: ScopeId,
    outer: WalkContext,
): WalkContext! {
    const index = u32(walker.walk.loops.items.len);
    const around = outer.runs.enclosing_loop();
    const entered_at = walker.tick();
    const outermost = if (a := around) walker.walk.loops.items[a].outermost else index;
    walker.walk.loops.append(WalkedLoop{
        statement: statement,
        boundary: boundary,
        function: outer.function,
        parent: around,
        entered_at: entered_at,
        outermost: outermost,
        stored: std.array_list.Managed(BindingRef).init(allocator),
        symbols_stored_within: std.array_list.Managed(SymbolId).init(allocator),
    })?;
    const inner = WalkContext{
        function: outer.function,
        lexical_scope: outer.lexical_scope,
        runs: Runs{ InLoop: index },
        enclosing_try: outer.enclosing_try,
        is_in_closure: outer.is_in_closure,
    };
    walker.enter_scope(walker.bound.own_scope(statement), inner);
    return inner;
}

fn note_functions_exported_early(
    allocator: std.mem.Allocator,
    walker: auto,
    statement: StmtId,
    context: WalkContext,
)! {
    const src_ref = switch (walker.walk.functions.items[context.function.index()].key) {
        .Source info => info,
        else => { return; }
    };
    if (!walker.input.modules.half_inner(src_ref.file, src_ref.function)) {
        return;
    }
    const hir = walker.hir;
    const bound = walker.bound;
    const time = walker.tick();
    let stack = std.array_list.Managed(u64).init(allocator);
    defer stack.deinit();
    stack.append(walker.encode_stmt_node(statement))?;
    while (stack.items.len > 0) {
        const node = stack.pop();
        if (name := walker.decode_ident_expr_node(node)) {
            switch (bound.binding(name)) {
                .Symbol symbol => {
                    if (exported := bound.initializing_fn_decl(symbol)) {
                        walker.walk.sites_that_start.append(StartSite{
                            function: exported,
                            owner: context.function,
                            time: time,
                        })?;
                    }
                }
                else => {}
            }
        }
        walker.push_tree_children(node, *stack)?;
    }
}

fn visit_variables(walker: auto, list: auto, place: DeclaredIn, context: WalkContext) {
    for (id of list.iter()) {
        const decl = walker.hir.varDeclAt(id);
        if (decl.flags.is_ambient()) continue;
        const role: PatternRole = switch (walker.bound.variable_kind(walker.hir, id)) {
            .Var => if (place == .LoopHead || decl.init.is_some()) .StoredVar else .UnstoredVar,
            .Let, .Const, .Using, .AwaitUsing => .LexicalDeclaration,
        };
        if (place == .Statement) {
            const init_arr: [1]ExprId = [decl.init];
            walker.push_expressions(init_arr[0..1], context);
        }
        walker.visit_pattern(decl.pat, role, context);
    }
}
