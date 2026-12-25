// Source: bun-v1.5.0 src/aot/load/made_own_require.rs | Eco: decouple

import resolve_mod from "../builtins/resolve.cp";

pub const Atom = resolve_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const BindingInitializer = resolve_mod.BindingInitializer;
pub const Bound = resolve_mod.Bound;
pub const Chain = resolve_mod.Chain;
pub const CommonJsVariable = resolve_mod.CommonJsVariable;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const HirFile = resolve_mod.HirFile;
pub const Parent = resolve_mod.Parent;
pub const StmtId = resolve_mod.StmtId;

pub enum TreeChange: u8 { Unchanged, Changed }
pub enum BindingKind: u8 { Var, Let, Const, Function, Class, Param, Catch, Import }

pub struct KnownRequireAtoms {
    node_module: Atom,
    module_name: Atom,
    create_require: Atom,
    resolve_name: Atom,
    main_name: Atom,
}

pub struct ExprPair { first: ExprId, second: ExprId }
pub struct StoreTarget { statement: StmtId, call: ExprId }
pub struct IdentBindingPair { expr: ExprId, binding: Binding }
pub struct UserInfo { expr: ExprId, kind: ExprKind }

pub struct OwnRequireTransform {
    hir: *HirFile,
    bound: *const Bound,
    atoms: KnownRequireAtoms,
    unbound_stores: []const ExprId,
    ident_bindings: []const IdentBindingPair,
    filename_may_be_modified: bool,
    uses_arguments: bool,

    fn binding_kind(sym: resolve_mod.SymbolId): BindingKind { * = sym; return .Const; }
    fn set_stmt_expr(*_, stmt: StmtId, call: ExprId) { * = stmt; * = call; }
    fn is_whole_expr_stmt(stmt: StmtId, expr: ExprId): bool { * = stmt; * = expr; return true; }
    fn has_assignment_target(expr: ExprId): bool { * = expr; return false; }
}

fn is_own_require(binding: Binding): bool {
    return switch (binding) {
        .CommonJs v => v == .Require,
        else => false,
    };
}

fn is_own_filename(binding: Binding): bool {
    return switch (binding) {
        .CommonJs v => v == .Filename,
        else => false,
    };
}

fn find_only_argument(hir: *const HirFile, e: ExprId): ExprPair? {
    const inner = hir.skip_type_assertions(e);
    const call_id = switch (hir.expr_kind(inner)) {
        .Call c => c,
        else => return null,
    };
    const call = hir.call(call_id);
    if (call.chain == .No && call.args.len == 1) {
        const arg = hir.skip_type_assertions(hir.id_at(call.args, 0));
        return ExprPair{ first: hir.skip_type_assertions(call.callee), second: arg };
    }
    return null;
}

fn requires_node_module(req: *const OwnRequireTransform, e: ExprId): bool {
    const pair = find_only_argument(req.hir, e) ?? return false;
    switch (req.hir.expr_kind(pair.first)) {
        .Ident => {},
        else => return false,
    }
    if (!is_own_require(req.bound.binding(pair.first))) return false;
    return switch (req.hir.expr_kind(pair.second)) {
        .String name => name.raw == req.atoms.node_module.raw || name.raw == req.atoms.module_name.raw,
        else => false,
    };
}

fn is_create_require(req: *const OwnRequireTransform, callee: ExprId): bool {
    switch (req.hir.expr_kind(callee)) {
        .Dot dot => {
            return dot.chain == .No &&
                dot.name.raw == req.atoms.create_require.raw &&
                requires_node_module(req, dot.obj);
        },
        .Ident => {
            const sym = switch (req.bound.binding(callee)) {
                .Symbol s => s,
                else => return false,
            };
            if (req.binding_kind(sym) != .Const) return false;
            switch (req.bound.binding_initializer(req.hir, sym)) {
                .PatternProperty pp => {
                    return pp.path.len == 1 &&
                        pp.path[0].raw == req.atoms.create_require.raw &&
                        requires_node_module(req, pp.source);
                },
                else => return false,
            }
        },
        else => return false,
    }
}

fn makes_require_of_own_file(req: *const OwnRequireTransform, e: ExprId): bool {
    const pair = find_only_argument(req.hir, e) ?? return false;
    switch (req.hir.expr_kind(pair.second)) {
        .Ident => {},
        else => return false,
    }
    return is_own_filename(req.bound.binding(pair.second)) && is_create_require(req, pair.first);
}

fn find_store(req: *const OwnRequireTransform, target: ExprId): StoreTarget? {
    const assignment = switch (req.bound.parent_of_expr(target)) {
        .Expr parent_expr => parent_expr,
        else => return null,
    };
    const assign = switch (req.hir.expr_kind(assignment)) {
        .Assign data => data,
        else => return null,
    };
    if (assign.op != null || !assign.target.eql(target)) return null;
    const stmt = switch (req.bound.parent_of_expr(assignment)) {
        .Stmt parent_stmt => parent_stmt,
        else => return null,
    };
    if (!req.is_whole_expr_stmt(stmt, assignment)) return null;
    if (!makes_require_of_own_file(req, assign.value)) return null;
    return StoreTarget{ statement: stmt, call: assign.value };
}

fn user_of(req: *const OwnRequireTransform, e: ExprId): UserInfo? {
    return switch (req.bound.parent_of_expr(e)) {
        .Expr user => UserInfo{ expr: user, kind: req.hir.expr_kind(user) },
        else => null,
    };
}

fn is_called(req: *const OwnRequireTransform, e: ExprId): bool {
    if (u := user_of(req, e)) {
        return switch (u.kind) {
            .Call call_id => req.hir.call(call_id).callee.eql(e),
            else => false,
        };
    }
    return false;
}

fn is_asked_what_both_answer(req: *const OwnRequireTransform, func_expr: ExprId): bool {
    const user = user_of(req, func_expr) ?? return false;
    switch (user.kind) {
        .Call => return is_called(req, func_expr),
        .Assign data => return data.target.eql(func_expr),
        .Dot dot => {
            if (!dot.obj.eql(func_expr)) return false;
            let is_unary = false;
            if (member_user := user_of(req, user.expr)) {
                is_unary = switch (member_user.kind) { .Unary => true, else => false };
            }
            const is_read = !req.has_assignment_target(user.expr) && !is_unary;
            return (dot.name.raw == req.atoms.resolve_name.raw && is_called(req, user.expr)) ||
                (dot.name.raw == req.atoms.main_name.raw && is_read);
        },
        else => return false,
    }
}

pub fn keep_own_require(allocator: std.mem.Allocator, req: *OwnRequireTransform): TreeChange! {
    if (req.filename_may_be_modified) return .Unchanged;
    let found = std.array_list.Managed(StoreTarget).init(allocator);
    defer found.deinit();
    let has_store = false;
    for (target of req.unbound_stores) {
        if (!is_own_require(req.bound.binding(target))) continue;
        has_store = true;
        const store = find_store(req, target) ?? return .Unchanged;
        found.append(store)?;
    }
    if (!has_store || req.uses_arguments) return .Unchanged;
    for (pair of req.ident_bindings) {
        if (is_own_require(pair.binding) && !is_asked_what_both_answer(req, pair.expr)) {
            return .Unchanged;
        }
    }
    for (entry of found.items) {
        req.set_stmt_expr(entry.statement, entry.call);
    }
    return .Changed;
}
