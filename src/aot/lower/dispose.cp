// Source: bun-v1.5.0 src/aot/lower/dispose.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_ssa from "../ir/ssa.cp";
import ir_types from "../ir/types.cp";
import ir_pkeys from "../ir/property_keys.cp";
import member_mod from "./member.cp";
import statement_mod from "./statement.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const RuntimeErrorKind = ir_gen.RuntimeErrorKind;
pub const ValueId = ir_ids.ValueId;
pub const Edge = ir_ssa.Edge;
pub const HandlerRole = ir_ssa.HandlerRole;
pub const LocalVariable = ir_ssa.LocalVariable;
pub const TypeTable = ir_types.TypeTable;
pub const WellKnownSymbol = ir_pkeys.WellKnownSymbol;
pub const PropertyName = member_mod.PropertyName;

pub const ExprId = u32;
pub const StmtId = u32;
pub const VarDeclId = u32;

const HAS_AWAIT_STATE: string = "a scope with an asynchronous resource has its await state";

pub enum DisposeHint {
    Sync,
    Async,
}

pub struct AwaitState {
    needs_await: LocalVariable,
    has_awaited: LocalVariable,
}

pub struct Resource {
    value: ValueId,
    method: ValueId,
    hint: DisposeHint,
    position: u32,
}

pub struct ResourceScope {
    awaits: AwaitState?,
    resources: std.array_list.Managed(Resource),

    static fn init(allocator: std.mem.Allocator, awaits: AwaitState?): ResourceScope {
        return ResourceScope{
            awaits: awaits,
            resources: std.array_list.Managed(Resource).init(allocator),
        };
    }

    ~init() {
        _.resources.deinit();
    }
}

fn get_dispose_hint(kind: auto): DisposeHint? {
    return switch (kind) {
        .Using => DisposeHint.Sync,
        .AwaitUsing => DisposeHint.Async,
        .Var, .Let, .Const => null,
    };
}

pub fn find_resource_declarations(hir: auto, statement: StmtId): (@TypeOf(hir.empty_var_decls()))? {
    if (hir.is_stmt_none(statement)) return null;
    switch (hir.stmtAt(statement).kind) {
        .Var declarations => {
            const first_id = declarations.first() ?? return null;
            const first = hir.varDeclAt(first_id);
            if (first.flags.isAmbient()) return null;
            return if (get_dispose_hint(first.kind) != null) declarations else null;
        }
        else => return null,
    }
}

fn has_async_resource(hir: auto, declarations: auto): bool {
    let idx: u32 = 0;
    while (idx < declarations.len) : (idx += 1) {
        if (get_dispose_hint(hir.varDeclAt(declarations.at(idx)).kind) == DisposeHint.Async) return true;
    }
    return false;
}

pub fn lower_statements_with_resources(lowering: auto, statements: auto) {
    const hir = lowering.file.hir;
    const decisions = lowering.file.decisions();
    let is_async = false;
    let scan_idx: u32 = 0;
    while (scan_idx < statements.len) : (scan_idx += 1) {
        const stmt = hir.id_at(statements, @as(usize, scan_idx));
        if (!decisions.is_dead_stmt(stmt)) {
            if (decls := find_resource_declarations(hir, stmt)) {
                if (has_async_resource(hir, decls)) {
                    is_async = true;
                    break;
                }
            }
        }
    }
    let scope_res = begin_resource_scope(lowering, is_async);
    let idx: u32 = 0;
    while (idx < statements.len) : (idx += 1) {
        const stmt = hir.id_at(statements, @as(usize, idx));
        if (decisions.is_dead_stmt(stmt)) {
            lowering.count_statement(stmt);
            continue;
        }
        if (lowering.lower_store_at_birth(stmt)) {
            continue;
        }
        const decls_opt = find_resource_declarations(hir, stmt);
        if (decls_opt == null) {
            lowering.lower_statement_in_list(stmt, statement_mod.statements_behind(statements, idx));
            continue;
        }
        const decls = decls_opt.?;
        lowering.count_statement(stmt);
        let d_idx: u32 = 0;
        while (d_idx < decls.len) : (d_idx += 1) {
            lower_resource_declaration(lowering, &scope_res, decls.at(d_idx));
        }
    }
    end_resource_scope(lowering, move scope_res);
}

pub fn lower_head_resources(lowering: auto, declarations: auto, body: auto) {
    const is_async = has_async_resource(lowering.file.hir, declarations);
    let scope_res = begin_resource_scope(lowering, is_async);
    let idx: u32 = 0;
    while (idx < declarations.len) : (idx += 1) {
        lower_resource_declaration(lowering, &scope_res, declarations.at(idx));
    }
    body.call(lowering);
    end_resource_scope(lowering, move scope_res);
}

pub fn lower_loop_resource(
    lowering: auto,
    declaration: VarDeclId,
    value: ValueId,
    body: auto,
) {
    const kind = lowering.file.hir.varDeclAt(declaration).kind;
    const hint = get_dispose_hint(kind);
    const is_async = hint != null && hint.? == DisposeHint.Async;
    let scope_res = begin_resource_scope(lowering, is_async);
    add_resource(lowering, &scope_res, declaration, value, null);
    body.call(lowering);
    end_resource_scope(lowering, move scope_res);
}

fn begin_resource_scope(lowering: auto, is_async: bool): ResourceScope {
    let awaits: AwaitState? = null;
    if (is_async) {
        const state = AwaitState{
            needs_await: lowering.builder.create_variable(null),
            has_awaited: lowering.builder.create_variable(null),
        };
        const no = lowering.builder.boolean(false);
        lowering.builder.write_variable(state.needs_await, no);
        lowering.builder.write_variable(state.has_awaited, no);
        awaits = state;
    }
    return ResourceScope.init(lowering.allocator, awaits);
}

fn lower_resource_declaration(lowering: auto, scope_res: *ResourceScope, declaration: VarDeclId) {
    const hir = lowering.file.hir;
    const decl = hir.varDeclAt(declaration);
    const pattern = hir.patAt(decl.pat);
    if (hir.is_expr_none(decl.init)) {
        return;
    }
    let ident_name: u32 = 0;
    switch (pattern.kind) {
        .Ident n => ident_name = n,
        else => { return; }
    }
    const initializer = decl.init;
    const binding = lowering.file.bound.initialized_binding(decl.pat);
    const name = lowering.file.name_given_by_binding(binding, ident_name);
    const value = lowering.lower_named_evaluation(initializer, name);
    lowering.set_position(pattern.pos);
    const folded = lowering.file.decisions().constant(hir, initializer);
    const is_nothing = switch (folded) {
        .Constant c => c == .Null || c == .Undefined,
        else => false,
    };
    const hint = get_dispose_hint(decl.kind);
    if (is_nothing && hint != null && hint.? == DisposeHint.Sync) {
        lowering.bind_pattern(decl.pat, value, initializer);
        return;
    }
    add_resource(lowering, scope_res, declaration, value, initializer);
}

// GetDisposeMethod, with the engine's messages.
pub fn lower_dispose_method(lowering: auto, value: ValueId): ValueId {
    const found = lowering.create_block();
    const method = lowering.builder.add_parameter(found, null);
    const nothing = lowering.create_block();
    const present = lowering.branch_if_nullish(value, nothing);

    const err_kind = RuntimeErrorKind.ResourceNotObject;
    const object = lowering.builder.require_object(present, err_kind);
    const key = lowering.file.symbol_key(WellKnownSymbol.Dispose);
    const read = lowering.emit_get(object, PropertyName{ Constant: key });

    const functions = lowering.split_on_type(read, TypeTable.FUNCTION);
    lowering.builder.switch_to(functions.not_taken);
    const absent = lowering.create_block();
    * = lowering.branch_if_nullish(functions.not_taken_value, absent);
    lowering.emit_throw_runtime_error(RuntimeErrorKind.DisposeMethodNotCallable, null);
    lowering.continue_in(absent);
    lowering.emit_throw_runtime_error(RuntimeErrorKind.DisposeMethodAbsent, null);
    lowering.builder.switch_to(functions.taken);
    const taken_args: [1]ValueId = [functions.taken_value];
    lowering.jump_with(found, taken_args[0..]);

    lowering.continue_in(nothing);
    const undefined_val = lowering.builder.@"undefined"();
    const undef_args: [1]ValueId = [undefined_val];
    lowering.jump_with(found, undef_args[0..]);
    lowering.continue_in(found);
    return method;
}

pub fn emit_disposal(
    lowering: auto,
    resource: Resource,
    awaits: AwaitState?,
    follows_async_resource: bool,
    is_last: bool,
    pending: ValueId?,
) {
    lowering.set_position(resource.position);
    let trailing: AwaitState? = null;
    if (resource.hint == DisposeHint.Async && is_last) {
        trailing = awaits;
    }
    if (resource.hint == DisposeHint.Sync && follows_async_resource) {
        std.debug.assert(awaits != null);
        emit_pending_await(lowering, awaits.?);
    }

    const done = lowering.create_block();
    const skipped = lowering.create_block();
    const method = lowering.branch_if_undefined(resource.method, skipped);
    const handler = lowering.begin_handler();
    let empty_args: [0]ValueId = undefined;
    const result = lowering.emit_call(method, resource.value, empty_args[0..0]);
    if (resource.hint == DisposeHint.Async) {
        std.debug.assert(awaits != null);
        const state = awaits.?;
        const yes = lowering.builder.boolean(true);
        lowering.builder.write_variable(state.has_awaited, yes);
        * = lowering.emit_await(result);
    }
    lowering.end_handler(handler);
    lowering.jump(done);

    lowering.continue_in(handler.block());
    let caught = lowering.builder.catch_value();
    if (suppressed := pending) {
        caught = lowering.builder.new_suppressed_error(caught, suppressed);
    }
    if (state := trailing) {
        emit_pending_await(lowering, state);
    }
    lowering.emit_throw(caught);

    lowering.continue_in(skipped);
    if (resource.hint == DisposeHint.Async) {
        std.debug.assert(awaits != null);
        const state = awaits.?;
        const yes = lowering.builder.boolean(true);
        lowering.builder.write_variable(state.needs_await, yes);
    }
    lowering.jump(done);

    lowering.continue_in(done);
    if (state := trailing) {
        emit_pending_await(lowering, state);
    }
}

fn emit_pending_await(lowering: auto, state: AwaitState) {
    const check = lowering.create_block();
    const wait = lowering.create_block();
    const done = lowering.create_block();

    const needs_await = lowering.builder.read_variable(state.needs_await);
    lowering.builder.branch(needs_await, Edge.to(check), Edge.to(done));

    lowering.continue_in(check);
    const has_awaited = lowering.builder.read_variable(state.has_awaited);
    lowering.builder.branch(has_awaited, Edge.to(done), Edge.to(wait));

    lowering.continue_in(wait);
    const undefined_val = lowering.builder.@"undefined"();
    * = lowering.emit_await(undefined_val);
    const no = lowering.builder.boolean(false);
    lowering.builder.write_variable(state.needs_await, no);
    lowering.jump(done);

    lowering.continue_in(done);
}

fn add_resource(
    lowering: auto,
    scope_res: *ResourceScope,
    declaration: VarDeclId,
    value: ValueId,
    source: ExprId?,
) {
    const decl = lowering.file.hir.varDeclAt(declaration);
    const hint_opt = get_dispose_hint(decl.kind);
    if (hint_opt == null) {
        unreachable;
    }
    const hint = hint_opt.?;
    let method: ValueId = undefined;
    switch (hint) {
        .Sync => method = lower_dispose_method(lowering, value),
        .Async => {
            const helper = BuiltinId.CompilerHelpersGetAsyncDisposeMethod;
            const args: [1]ValueId = [value];
            method = lowering.emit_builtin_call(helper, args[0..]);
        }
    }
    lowering.begin_cleanup(HandlerRole{ DisposalCleanup: value });
    scope_res.resources.append(Resource{
        value: value,
        method: method,
        hint: hint,
        position: lowering.file.hir.patAt(decl.pat).pos,
    }) catch unreachable;
    lowering.bind_pattern(decl.pat, value, source);
}

fn end_resource_scope(lowering: auto, move scope_res: ResourceScope) {
    let follows_async_resource = false;
    let idx: usize = scope_res.resources.items.len;
    while (idx > 0) {
        idx -= 1;
        const resource = scope_res.resources.items[idx];
        const ctx = DisposalCleanupCtx{
            res: resource,
            aw: scope_res.awaits,
            follows: follows_async_resource,
            last: idx == 0,
        };
        lowering.end_cleanup_taking_thrown_value(ctx);
        if (resource.hint == DisposeHint.Async) follows_async_resource = true;
    }
}

struct DisposalCleanupCtx {
    res: Resource,
    aw: AwaitState?,
    follows: bool,
    last: bool,

    fn run(lw: auto, thrown: ValueId?) {
        emit_disposal(lw, _.res, _.aw, _.follows, _.last, thrown);
    }
}
