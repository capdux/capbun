// Source: bun-v1.5.0 src/aot/load/loader_aliases.rs | Eco: decouple

import resolve_mod from "../builtins/resolve.cp";

pub const Atom = resolve_mod.Atom; pub const SymbolId = resolve_mod.SymbolId;
pub const ExprId = resolve_mod.ExprId; pub const ExprKind = resolve_mod.ExprKind;
pub const MemberKey = resolve_mod.MemberKey; pub const NodeData = resolve_mod.NodeData;
pub const Binding = resolve_mod.Binding; pub const BindingInitializer = resolve_mod.BindingInitializer;
pub const BindingStability = resolve_mod.BindingStability; pub const Decl = resolve_mod.Decl;
pub const HirFile = resolve_mod.HirFile; pub const Bound = resolve_mod.Bound;
pub const Decisions = resolve_mod.Decisions;

const MAX_ALIAS_STEPS: usize = 8;

pub union(enum) LoaderAlias { Local: void, Import: SymbolId }

pub struct AliasContext {
    hir: *const HirFile, bound: *const Bound, decisions: *const Decisions, known_require: Atom,
    fn is_made_require(e: ExprId): bool { * = e; return false; }
    fn find_result_expression(e: ExprId): ExprId? { * = e; return null; }
}

fn is_unmodified_require(ctx: *const AliasContext, e: ExprId): bool {
    switch (ctx.hir.expr_kind(e)) { .Ident => {}, else => return false }
    switch (ctx.bound.binding(e)) {
        .CommonJs v => { if (v != .Require) return false; },
        else => return false,
    }
    return ctx.decisions.is_truthy_without_effects(e);
}

fn is_unmodified_import_meta_require(ctx: *const AliasContext, e: ExprId): bool {
    if (ctx.bound.import_meta_may_be_modified()) return false;
    if (mk := ctx.hir.member_key(e)) {
        switch (mk.key) {
            .Name name => {
                if (name.raw != ctx.known_require.raw) return false;
                const obj = ctx.hir.skip_type_assertions(mk.object);
                return switch (ctx.hir.expr_kind(obj)) { .ImportMeta => true, else => false };
            },
            else => return false,
        }
    }
    return false;
}

pub fn resolve_loader_alias(ctx: *const AliasContext, start_expr: ExprId): LoaderAlias? {
    let cur = ctx.hir.skip_type_assertions(start_expr);
    let step: usize = 0;
    while (step < MAX_ALIAS_STEPS) : (step += 1) {
        if (is_unmodified_require(ctx, cur) || is_unmodified_import_meta_require(ctx, cur)) {
            return LoaderAlias{ Local: {} };
        }
        let next_expr: ExprId = cur;
        switch (ctx.hir.expr_kind(cur)) {
            .Ident => {
                const sym = switch (ctx.bound.binding(cur)) { .Symbol s => s, else => return null };
                const stab = ctx.bound.binding_stability(sym);
                const is_stable = stab == .Stable || stab == .Linked;
                if (!is_stable || ctx.bound.dynamic_lookup_scope(NodeData{ Expr: cur }) != null) return null;
                switch (ctx.bound.binding_initializer(ctx.hir, sym)) {
                    .Expression src => next_expr = src,
                    .Import => return LoaderAlias{ Import: sym },
                    else => return null,
                }
            },
            .Call => {
                if (ctx.is_made_require(cur)) return LoaderAlias{ Local: {} };
                next_expr = ctx.find_result_expression(cur) ?? return null;
            },
            else => { next_expr = ctx.find_result_expression(cur) ?? return null; },
        }
        cur = ctx.hir.skip_type_assertions(next_expr);
    }
    return null;
}

pub fn resolve_exported_loader_alias(ctx: *const AliasContext, export_name: Atom): LoaderAlias? {
    const file_sym = ctx.bound.symbol(ctx.bound.file_symbol);
    const exp_sym = ctx.bound.lookup(file_sym.exports, export_name) ?? return null;
    let local_opt: SymbolId? = null;
    for (decl of ctx.bound.symbol(exp_sym).decls) {
        switch (decl) {
            .ExportSpec spec => {
                const item = ctx.hir.export_spec(spec);
                const stmt = ctx.hir.export_stmt(item.export_stmt);
                if (item.type_only || stmt.type_only || stmt.has_module_specifier) continue;
                switch (ctx.bound.exported_binding(spec)) {
                    .Symbol s => { local_opt = s; break; },
                    else => {},
                }
            },
            .Var => { local_opt = ctx.bound.declared_symbol(decl); break; },
            else => {},
        }
    }
    const local = local_opt ?? return null;
    const stab = ctx.bound.binding_stability(local);
    const init_val = ctx.bound.binding_initializer(ctx.hir, local);
    if (stab == .Stable) {
        switch (init_val) { .Expression src => return resolve_loader_alias(ctx, src), else => return null }
    }
    if (stab == .Linked) {
        switch (init_val) { .Import => return LoaderAlias{ Import: local }, else => return null }
    }
    return null;
}
