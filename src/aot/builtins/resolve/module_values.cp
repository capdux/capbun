// Source: bun-v1.5.0 src/aot/builtins/resolve/module_values.rs | Eco: decouple

import resolve_mod from "../resolve.cp";
import resolver_mod from "./resolver.cp";
import module_cache from "./module_cache.cp";
import paths_mod from "./paths.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const BuiltinPath = resolve_mod.BuiltinPath;
pub const ExprState = resolver_mod.ExprState;
pub const HolderKind = resolver_mod.HolderKind;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinId = table.BuiltinId;
pub const Mutability = table.Mutability;
pub const Atom = names_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const CodeUnit = resolve_mod.CodeUnit;
pub const CommonJsVariable = resolve_mod.CommonJsVariable;
pub const Parent = resolve_mod.Parent;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const NodeData = resolve_mod.NodeData;
pub const StmtKind = resolve_mod.StmtKind;
pub const ModuleFormat = resolve_mod.ModuleFormat;

pub fn commonjs_variable_builtin(variable: CommonJsVariable): BuiltinId? {
    return switch (variable) {
        .Require => .ModuleRequire,
        .Module => .ModuleObject,
        .Exports => .ModuleObjectExports,
        .Filename => .ImportMetaPath,
        .Dirname => .ImportMetaDir,
    };
}

fn import_meta_location(variable: CommonJsVariable): BuiltinId? {
    return switch (variable) {
        .Require => .ImportMetaRequire,
        .Filename => .ImportMetaPath,
        .Dirname => .ImportMetaDir,
        .Module, .Exports => null,
    };
}

pub fn resolve_commonjs_variables(r: *Resolver)! {
    switch (r.input.module_format) {
        .CommonJs => resolve_wrapper_parameters(r)?,
        .Esm => resolve_import_meta_reads(r),
    }
}

fn resolve_wrapper_parameters(r: *Resolver)! {
    const input = r.input;
    let stores_module = false;
    let stores_exports = false;
    let stores_require = false;
    let stores_filename = false;
    let stores_dirname = false;
    for (entry of input.bound.runtime.unbound_name_stores()) {
        const target = entry.target;
        if (input.decisions.is_dead_expr(target)) continue;
        switch (input.bound.binding(target)) {
            .CommonJs cjs => switch (cjs) {
                .Module => { stores_module = true; },
                .Exports => {
                    stores_exports = true;
                    r.stores_to_exports.append(target)?;
                },
                .Require => { stores_require = true; },
                .Filename => { stores_filename = true; },
                .Dirname => { stores_dirname = true; },
            },
            .Symbol, .Arguments, .Free => {},
        }
    }
    let has_direct_eval = false;
    for (ev of input.bound.runtime.eval_scopes()) {
        if (!input.decisions.is_dead_expr(ev.call)) {
            has_direct_eval = true;
            break;
        }
    }
    let uses_arguments = false;
    for (ib of input.bound.ident_bindings()) {
        if (ib.binding.is_file_arguments() && !input.decisions.is_dead_expr(ib.ident)) {
            uses_arguments = true;
            break;
        }
    }
    const is_mapped = uses_arguments && resolve_mod.has_mapped_arguments(input.hir, .File);
    const vars: [5]CommonJsVariable = [ .Module, .Exports, .Require, .Filename, .Dirname ];
    const stored_flags: [5]bool = [ stores_module, stores_exports, stores_require, stores_filename, stores_dirname ];
    let idx: usize = 0;
    while (idx < 5) : (idx += 1) {
        const variable = vars[idx];
        const is_stored = stored_flags[idx];
        const mutability: Mutability = if (is_stored || has_direct_eval || is_mapped)
            .ConstantUnlessWritten
        else
            .AlwaysLocked;
        let path_opt: BuiltinPath? = null;
        if (id := commonjs_variable_builtin(variable)) {
            if (table.exists_on(id, input.platform)) {
                path_opt = BuiltinPath{ id: id, mutability: mutability };
            }
        }
        r.commonjs.set(variable, path_opt);
        const is_held_in_variable = is_stored && (variable == .Module || variable == .Require);
        if (has_direct_eval || uses_arguments || is_held_in_variable) {
            expose_commonjs_variable(r, variable);
        }
        if (is_stored && variable != .Exports) {
            r.exposes_own_module_object = true;
        }
    }
    for (redecl of input.bound.runtime.redeclared_commonjs_variables()) {
        if (resolve_mod.reads_what_wrapper_hands_in(input.hir, input.bound, redecl.symbol)) {
            expose_commonjs_variable(r, redecl.variable);
        }
    }
}

struct PlainStore {
    target: ExprId,
    value: ExprId,
}

fn plain_store_of(r: *const Resolver, store: ExprId): PlainStore? {
    const hir = r.input.hir;
    return switch (hir.expr(store).kind) {
        .Assign assign => if (assign.op == null)
            PlainStore{ target: assign.target, value: hir.skip_type_assertions(assign.value) }
        else
            null,
        else => null,
    };
}

fn names_module_exports(r: *const Resolver, name: ExprId): bool {
    if (r.input.hir.member_key(name) == null) return false;
    return switch (r.state(name)) {
        .Builtin value => value.kind == .Object && value.path.id == .ModuleObjectExports,
        else => false,
    };
}

fn is_stored_with_module_exports(r: *const Resolver, target: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const own = switch (bound.parent_of_expr(target)) {
        .Expr e => e,
        else => return false,
    };
    const ps_opt = plain_store_of(r, own);
    if (ps_opt == null) return false;
    const ps = ps_opt.?;
    if (!ps.target.eql(target)) return false;
    let stands_outside = false;
    if (inner := plain_store_of(r, ps.value)) {
        stands_outside = names_module_exports(r, inner.target);
    }
    let outermost: ExprId = own;
    if (!stands_outside) {
        switch (bound.parent_of_expr(own)) {
            .Expr outer => {
                if (outer_ps := plain_store_of(r, outer)) {
                    if (outer_ps.value.eql(own) && names_module_exports(r, outer_ps.target)) {
                        outermost = outer;
                    } else {
                        return false;
                    }
                } else {
                    return false;
                }
            },
            else => return false,
        }
    }
    return switch (bound.parent_of_expr(outermost)) {
        .Stmt statement => switch (hir.stmt(statement).kind) {
            .Expr => true,
            else => false,
        },
        .VarInit declaration => bound.parent_of_stmt(bound.var_stmt_of(declaration)).is_file(),
        else => false,
    };
}

pub fn classify_stores_to_exports(r: *Resolver)! {
    const count = r.stores_to_exports.items.len;
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const target = r.stores_to_exports.items[i];
        if (is_stored_with_module_exports(r, target)) {
            r.output.stores_with_module_exports.append(target)?;
        } else {
            r.exposes_own_module_object = true;
        }
    }
    r.stores_to_exports.clearRetainingCapacity();
}

fn resolve_import_meta_reads(r: *Resolver) {
    const platform = r.input.platform;
    const holder_mutability = table.entry(.ImportMeta).mutability;
    const vars: [3]CommonJsVariable = [ .Require, .Filename, .Dirname ];
    for (variable of vars) {
        const loc_opt = import_meta_location(variable);
        const id_opt = commonjs_variable_builtin(variable);
        let path_opt: BuiltinPath? = null;
        if (loc_opt != null && id_opt != null) {
            if (table.exists_on(loc_opt.?, platform) && table.exists_on(id_opt.?, platform)) {
                path_opt = BuiltinPath{
                    id: id_opt.?,
                    mutability: holder_mutability.min(table.entry(loc_opt.?).mutability),
                };
            }
        }
        r.commonjs.set(variable, path_opt);
    }
}

fn is_stored_require_of_es_module(r: *const Resolver, variable: CommonJsVariable): bool {
    const input = r.input;
    if (input.module_format != .Esm || variable != .Require) return false;
    for (entry of input.bound.runtime.unbound_name_stores()) {
        if (input.bound.binding(entry.target).is_commonjs(variable) &&
            !input.decisions.is_dead_expr(entry.target))
        {
            return true;
        }
    }
    return false;
}

fn has_direct_eval_in_es_module(r: *const Resolver): bool {
    const input = r.input;
    if (input.module_format != .Esm) return false;
    for (ev of input.bound.runtime.eval_scopes()) {
        if (!input.decisions.is_dead_expr(ev.call)) return true;
    }
    return false;
}

pub fn expose_commonjs_variable(r: *Resolver, variable: CommonJsVariable) {
    if (path := r.commonjs.get(variable)) {
        if (path.id == .ModuleObject) r.exposes_own_module_object = true;
        if (path.id == .ModuleRequire) r.exposes_own_require = true;
        r.mention(path.id);
        r.expose(path.id);
    }
}

pub fn compute_commonjs_state(
    r: *Resolver,
    expr: ExprId,
    variable: CommonJsVariable,
    name: Atom,
): ExprState! {
    const input = r.input;
    if (input.module_format == .Esm && (variable == .Module || variable == .Exports)) {
        return paths_mod.compute_free_name_state(r, expr, name);
    }
    if (input.bound.dynamic_lookup_scope(NodeData{ Expr: expr }) != null ||
        is_stored_require_of_es_module(r, variable) ||
        has_direct_eval_in_es_module(r))
    {
        expose_commonjs_variable(r, variable);
        if (variable == .Require) {
            module_cache.note_cache_of_unresolved_require(r, expr)?;
        }
        return .Unresolved;
    }
    return ExprState.of_path(r.commonjs.get(variable));
}

pub fn compute_import_meta_state(r: *const Resolver): ExprState {
    * = r;
    return ExprState.of_path(BuiltinPath{
        id: .ImportMeta,
        mutability: table.entry(.ImportMeta).mutability,
    });
}
