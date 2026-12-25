// Source: bun-v1.5.0 src/aot/builtins/resolve/aliases.rs | Eco: decouple

import module_cache from "./module_cache.cp";
import paths_mod from "./paths.cp";
import module_objects from "./module_objects.cp";
import resolver_mod from "./resolver.cp";
import resolve_mod from "../resolve.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const AliasSource = resolver_mod.AliasSource;
pub const ExprState = resolver_mod.ExprState;
pub const HolderKind = resolver_mod.HolderKind;
pub const PartOfFile = resolver_mod.PartOfFile;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinPath = resolve_mod.BuiltinPath;
pub const ResolveInput = resolve_mod.ResolveInput;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const Scope = table.Scope;
pub const Atom = names_mod.Atom;
pub const Binding = resolve_mod.Binding;
pub const BindingInitializer = resolve_mod.BindingInitializer;
pub const BindingStability = resolve_mod.BindingStability;
pub const Decl = resolve_mod.Decl;
pub const InitialState = resolve_mod.InitialState;
pub const Parent = resolve_mod.Parent;
pub const SymbolId = resolve_mod.SymbolId;
pub const BinOp = resolve_mod.BinOp;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const Flags = resolve_mod.Flags;
pub const ImportEqualsId = resolve_mod.ImportEqualsId;
pub const ImportEqualsTarget = resolve_mod.ImportEqualsTarget;
pub const NodeData = resolve_mod.NodeData;
pub const PatId = resolve_mod.PatId;
pub const PatKind = resolve_mod.PatKind;

pub struct DeclaredName { pat: PatId, symbol: SymbolId }
pub struct SymbolPathEntry { symbol: SymbolId, path: BuiltinPath }

pub fn declared_names(
    allocator: std.mem.Allocator,
    input: *const ResolveInput,
): std.array_list.Managed(DeclaredName)! {
    let out = std.array_list.Managed(DeclaredName).init(allocator);
    errdefer out.deinit();
    let idx: u32 = 0;
    const total = u32(input.hir.pats_len());
    while (idx < total) : (idx += 1) {
        const name = PatId{ raw: idx };
        switch (input.hir.pat(name).kind) {
            .Ident => {},
            .Missing, .Object, .Array => continue,
        }
        const symbol = input.bound.declared_symbol(Decl{ Var: name });
        if (!symbol.is_none()) {
            out.append(DeclaredName{ pat: name, symbol: symbol })?;
        }
    }
    return out;
}

fn is_prototype_object(id: BuiltinId): bool {
    return table.entry(table.canonical_id(id)).kind == .Prototype;
}

pub fn is_stable(r: *const Resolver, symbol: SymbolId): bool {
    const input = r.input;
    const stability = input.bound.binding_stability_ignoring_dead(symbol, input.decisions);
    return stability == .Stable;
}

pub fn find_alias_source(r: *const Resolver, allocator: std.mem.Allocator, symbol: SymbolId): (AliasSource?)! {
    const input = r.input;
    if (!is_stable(r, symbol)) {
        const init_opt = find_only_value_stored_to(r, symbol);
        if (init_opt == null) return null;
        return AliasSource{
            Initializer: resolver_mod.InitializerSource{
                initializer: init_opt.?,
                members: std.array_list.Managed(table.BuiltinName).init(allocator),
            },
        };
    }
    switch (input.bound.binding_initializer(input.hir, symbol)) {
        .Expression initializer => return AliasSource{
            Initializer: resolver_mod.InitializerSource{
                initializer: initializer,
                members: std.array_list.Managed(table.BuiltinName).init(allocator),
            },
        },
        .PatternProperty pp => {
            let members = std.array_list.Managed(table.BuiltinName).init(allocator);
            errdefer members.deinit();
            for (key of pp.path) {
                if (bname := input.names.get(key)) {
                    members.append(bname)?;
                } else {
                    members.deinit();
                    return null;
                }
            }
            return AliasSource{
                Initializer: resolver_mod.InitializerSource{ initializer: pp.source, members: members },
            };
        },
        else => return null,
    }
}

/// `var a; (a = process) === null || a === void 0 ? void 0 : a.env`: what `process?.env` compiles down to.
/// A variable declared without a value and stored to at one place holds that value or `undefined`.
fn find_only_value_stored_to(r: *const Resolver, symbol: SymbolId): ExprId? {
    const hir = r.input.hir;
    const bound = r.input.bound;
    if (bound.binding_stability(symbol) != .Stored ||
        bound.initializing_declaration(symbol) != null ||
        bound.initial_state(symbol) == .Initialized)
    {
        return null;
    }
    const stores = bound.stores_to(symbol);
    if (stores.len != 1) return null;
    const store = stores[0];
    const assignment = switch (bound.parent_of_expr(store.target)) {
        .Expr e => e,
        else => return null,
    };
    return switch (hir.expr(assignment).kind) {
        .Assign assign => if (assign.op == null && assign.target.eql(store.target)) assign.value else null,
        else => null,
    };
}

fn is_filled_by_a_store(r: *const Resolver, symbol: SymbolId): bool {
    return r.input.bound.binding_stability(symbol) == .Stored && !is_stable(r, symbol);
}

/// Only a namespace of the realm is followed through a store: `process`, `Bun`, `console`, `Math`.
/// Not the global object, nothing of the test runner, neither table of the loader.
pub fn is_followed_through_a_store(r: *const Resolver, value: ResolvedValue): bool {
    * = r;
    const id = value.path.id;
    const entry = table.entry(table.canonical_id(id));
    return value.kind == .Object &&
        entry.scope == .Realm &&
        entry.kind == .Namespace &&
        !table.is_of_test_runner(id) &&
        !table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT) &&
        !module_cache.is_module_cache(id) &&
        !module_cache.is_table_of_loaders(id);
}

pub fn is_local_alias_filled_by_a_store(r: *const Resolver, target: ExprId): bool {
    const bound = r.input.bound;
    const symbol = switch (bound.binding(target)) {
        .Symbol s => s,
        else => return false,
    };
    const is_ident = switch (r.input.hir.expr(target).kind) {
        .Ident => true,
        else => false,
    };
    if (!is_ident || !is_filled_by_a_store(r, symbol)) return false;
    const src_opt = r.aliases.get(symbol.raw);
    if (src_opt == null) return false;
    const is_init = switch (src_opt.?) {
        .Initializer => true,
        .Known => false,
    };
    return is_init &&
        !r.is_exported(symbol) &&
        !bound.is_visible_to_eval(symbol) &&
        bound.dynamic_lookup_scope(NodeData{ Expr: target }) == null &&
        !r.is_named_outside(symbol);
}

pub fn collect_declared_aliases(r: *Resolver)! {
    const input = r.input;
    if (part := r.part) {
        if (facts := part.facts) {
            r.add_declared_aliases_of_part(part.ranges, facts)?;
            collect_entity_aliases(r)?;
            return;
        }
    }
    let names_list = declared_names(r.allocator, input)?;
    defer names_list.deinit();
    for (entry of names_list.items) {
        const flags = input.bound.modifier_flags(input.hir, Decl{ Var: entry.pat });
        if (flags.contains(Flags.EXPORT)) {
            r.exported_symbols.put(entry.symbol.raw, {})?;
        }
        if (!r.aliases.contains(entry.symbol.raw)) {
            const src_opt = find_alias_source(r, r.allocator, entry.symbol)?;
            if (src := src_opt) {
                r.aliases.put(entry.symbol.raw, src)?;
            }
        }
    }
    collect_entity_aliases(r)?;
}

fn expose_entity_root(r: *Resolver, root: Binding)! {
    let id_opt: BuiltinId? = null;
    switch (root) {
        .Symbol symbol => {
            r.exported_symbols.put(symbol.raw, {})?;
            if (src := r.aliases.get(symbol.raw)) {
                switch (src) {
                    .Known value => { id_opt = value.path.id; },
                    .Initializer => { return; },
                }
            } else {
                return;
            }
        },
        .CommonJs variable => {
            if (path := r.commonjs.get(variable)) {
                id_opt = path.id;
            } else {
                return;
            }
        },
        .Arguments, .Free => { return; },
    }
    if (id := id_opt) {
        r.mention(id);
        r.expose(id);
    }
}

fn collect_entity_aliases(r: *Resolver)! {
    const input = r.input;
    let idx: u32 = 0;
    const total = u32(input.hir.import_equals_len());
    while (idx < total) : (idx += 1) {
        const imp = ImportEqualsId{ raw: idx };
        const names_range = switch (input.hir.import_eq(imp).target) {
            .Entity names => names,
            .Require => { continue; },
        };
        const symbol = input.bound.declared_symbol(Decl{ ImportEquals: imp });
        if (symbol.is_none() || !input.bound.has_runtime_value(symbol)) continue;
        const root = input.bound.entity_root_binding(imp);
        switch (root) {
            .Free => {},
            .Symbol, .Arguments, .CommonJs => {
                expose_entity_root(r, root)?;
                continue;
            },
        }
        const path_atoms = input.hir.texts(names_range);
        const value = switch (paths_mod.resolve_global_path(r, path_atoms)) {
            .Builtin v => v,
            else => { continue; },
        };
        const is_local = is_stable(r, symbol) &&
            !input.hir.import_eq(imp).flags.contains(Flags.EXPORT) &&
            !r.is_exported(symbol) &&
            !input.bound.is_visible_to_eval(symbol);
        if (is_local) {
            r.aliases.put(symbol.raw, AliasSource{ Known: value.predicted() })?;
        } else {
            r.expose(value.path.id);
        }
    }
}

fn resolve_alias(r: *const Resolver, symbol: SymbolId): ResolvedValue? {
    const src = r.aliases.get(symbol.raw);
    if (src == null) return null;
    return resolve_alias_source(r, &src.?);
}

fn resolve_alias_source(r: *const Resolver, source: *const AliasSource): ResolvedValue? {
    switch (source.*) {
        .Known value => return value,
        .Initializer init_src => {
            if (cache := find_extracted_module_cache(r, source)) {
                return cache.stored();
            }
            let value_opt = r.value_of(init_src.initializer);
            if (value_opt == null) {
                value_opt = find_object_only_held_by(r, init_src.initializer);
            }
            if (value_opt == null) return null;
            let value = value_opt.?;
            for (name of init_src.members.items) {
                const found = paths_mod.find_member(r, value, name);
                if (found == null) return null;
                value = ResolvedValue.object(found.?);
            }
            return value.stored();
        },
    }
}

fn find_extracted_module_cache(r: *const Resolver, source: *const AliasSource): ResolvedValue? {
    switch (source.*) {
        .Initializer init_src => {
            if (init_src.members.items.len == 1 &&
                init_src.members.items[0] == module_cache.name_of_module_cache() &&
                r.value_of(init_src.initializer) == null)
            {
                return module_objects.find_created_require_cache(r, init_src.initializer);
            }
            return null;
        },
        .Known => return null,
    }
}

pub fn may_still_be_undefined(r: *const Resolver, symbol: SymbolId, value: ResolvedValue): bool {
    if (r.input.bound.initial_state(symbol) != .Undefined) return false;
    const canon = table.canonical_id(value.path.id);
    return canon == .ModuleObject || canon == .ModuleRequire || canon == .ModuleRequireMain;
}

pub fn find_module_object_behind_tests(r: *const Resolver, initializer: ExprId): ResolvedValue? {
    const hir = r.input.hir;
    const init_expr = hir.skip_type_assertions(initializer);
    return switch (hir.expr(init_expr).kind) {
        .Binary bin => if (bin.op == .And) r.held_value_of(init_expr) else null,
        else => null,
    };
}

pub fn find_object_only_held_by(r: *const Resolver, initializer: ExprId): ResolvedValue? {
    const hir = r.input.hir;
    switch (hir.expr(hir.skip_type_assertions(initializer)).kind) {
        .Call, .Ident => {
            if (held := r.held_value_of(initializer)) {
                if (table.is_of_test_runner(held.path.id) || is_prototype_object(held.path.id)) {
                    return held;
                }
            }
            return null;
        },
        .Index, .Dot => {
            if (held := r.held_value_of(initializer)) {
                if (table.canonical_id(held.path.id) == .ModuleObject ||
                    is_prototype_object(held.path.id) ||
                    module_cache.is_module_cache(held.path.id))
                {
                    return held;
                }
            }
            return null;
        },
        else => return find_module_object_behind_tests(r, initializer),
    }
}

fn only_holds_its_object(r: *const Resolver, symbol: SymbolId): bool {
    const src = r.aliases.get(symbol.raw);
    if (src == null) return false;
    return is_source_of_object_only_held(r, &src.?);
}

fn is_source_of_object_only_held(r: *const Resolver, source: *const AliasSource): bool {
    return switch (source.*) {
        .Initializer init_src => find_extracted_module_cache(r, source) != null ||
            find_object_only_held_by(r, init_src.initializer) != null,
        .Known => false,
    };
}

pub fn compute_symbol_state(r: *Resolver, expr: ExprId, symbol: SymbolId): ExprState {
    const value_opt = resolve_alias(r, symbol);
    if (value_opt == null) return .Unresolved;
    const value = value_opt.?;
    const filled_by_store = is_filled_by_a_store(r, symbol);
    if (filled_by_store && !is_followed_through_a_store(r, value)) {
        return .Unresolved;
    }
    if (r.input.bound.dynamic_lookup_scope(NodeData{ Expr: expr }) != null) {
        r.expose(value.path.id);
        return .Unresolved;
    }
    const is_held = filled_by_store ||
        may_still_be_undefined(r, symbol, value) ||
        only_holds_its_object(r, symbol);
    if (is_held) return ExprState{ Held: value };
    return ExprState{ Builtin: value };
}

fn symbolPathLessThan(ctx: void, a: SymbolPathEntry, b: SymbolPathEntry): bool {
    * = ctx;
    return a.symbol.raw < b.symbol.raw;
}

pub fn collect_symbol_paths(
    r: *const Resolver,
    allocator: std.mem.Allocator,
): std.array_list.Managed(SymbolPathEntry)! {
    let paths = std.array_list.Managed(SymbolPathEntry).init(allocator);
    errdefer paths.deinit();
    let it = r.aliases.iterator();
    while (entry := it.next()) {
        const symbol = SymbolId{ raw: entry.key_ptr.* };
        const source = entry.value_ptr;
        if (is_source_of_object_only_held(r, source) || is_filled_by_a_store(r, symbol)) {
            continue;
        }
        if (resolved := resolve_alias_source(r, source)) {
            switch (resolved.kind) {
                .Object => paths.append(SymbolPathEntry{ symbol: symbol, path: resolved.path })?,
                .ModuleNamespace => {},
            }
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SymbolPathEntry, paths.items, empty_ctx, symbolPathLessThan);
    return paths;
}

pub fn collect_paths_read_by_patterns(
    r: *const Resolver,
    allocator: std.mem.Allocator,
): std.array_list.Managed(SymbolPathEntry)! {
    let paths = std.array_list.Managed(SymbolPathEntry).init(allocator);
    errdefer paths.deinit();
    let it = r.aliases.iterator();
    while (entry := it.next()) {
        const symbol = SymbolId{ raw: entry.key_ptr.* };
        const init_src = switch (entry.value_ptr.*) {
            .Initializer init_s => init_s,
            .Known => { continue; },
        };
        if (init_src.members.items.len == 0) continue;
        const holder_opt = r.value_of(init_src.initializer);
        if (holder_opt == null) continue;
        let current = holder_opt.?;
        let ok = true;
        for (name of init_src.members.items) {
            if (found := paths_mod.find_member(r, current, name)) {
                current = ResolvedValue.object(found);
            } else {
                ok = false;
                break;
            }
        }
        if (ok) {
            paths.append(SymbolPathEntry{ symbol: symbol, path: current.path })?;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SymbolPathEntry, paths.items, empty_ctx, symbolPathLessThan);
    return paths;
}

pub fn is_local_alias(r: *const Resolver, name: PatId): bool {
    const bound = r.input.bound;
    const symbol = switch (bound.initialized_binding(name)) {
        .Symbol s => s,
        .Arguments, .CommonJs, .Free => return false,
    };
    const src = r.aliases.get(symbol.raw);
    if (src == null) return false;
    const is_init = switch (src.?) {
        .Initializer => true,
        .Known => false,
    };
    return is_init &&
        !r.is_exported(symbol) &&
        !bound.is_visible_to_eval(symbol) &&
        bound.dynamic_lookup_scope(NodeData{ Pat: name }) == null &&
        !r.is_named_outside(symbol);
}
