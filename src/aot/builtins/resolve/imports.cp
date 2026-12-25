// Source: bun-v1.5.0 src/aot/builtins/resolve/imports.rs | Eco: decouple

import mentions from "./mentions.cp";
import resolver_mod from "./resolver.cp";
import paths_mod from "./paths.cp";
import runtime_dialect from "./runtime_dialect.cp";
import resolve_mod from "../resolve.cp";
import names_mod from "../names.cp";
import table from "../table.cp";

pub const AliasSource = resolver_mod.AliasSource;
pub const ExprState = resolver_mod.ExprState;
pub const HolderKind = resolver_mod.HolderKind;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinPath = resolve_mod.BuiltinPath;
pub const ModuleExport = resolve_mod.ModuleExport;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const BuiltinNames = names_mod.BuiltinNames;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinName = table.BuiltinName;
pub const ExportLookup = table.ExportLookup;
pub const ModuleFlags = table.ModuleFlags;
pub const Mutability = table.Mutability;
pub const Platforms = table.Platforms;
pub const RuntimeModule = table.RuntimeModule;
pub const Atom = names_mod.Atom;
pub const Decl = resolve_mod.Decl;
pub const Parent = resolve_mod.Parent;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const Flags = resolve_mod.Flags;
pub const ImportId = resolve_mod.ImportId;
pub const ImportSiteKind = resolve_mod.ImportSiteKind;

pub fn has_source(module: RuntimeModule): bool {
    return table.module_data(module).flags.contains(ModuleFlags.HAS_SOURCE);
}

fn namespace_value(namespace: BuiltinId): ResolvedValue {
    return ResolvedValue{
        path: BuiltinPath{
            id: table.canonical_id(namespace),
            mutability: .AlwaysLocked,
        },
        kind: .ModuleNamespace,
        has_side_effects: false,
    };
}

fn imported_namespace_value(module: RuntimeModule): ResolvedValue {
    if (object := table.object_replacing_namespace(module)) {
        return ResolvedValue.object(namespace_value(object).path);
    }
    return namespace_value(table.namespace_of(module));
}

pub fn find_module_export(
    names: *const BuiltinNames,
    module: RuntimeModule,
    name: Atom,
    platform: Platforms,
): ModuleExport {
    const data = table.module_data(module);
    const exp: ExportLookup = if (bname := names.get(name))
        table.find_export(data.namespace, bname)
    else
        .Unlisted;
    switch (exp) {
        .Found found => {
            if (table.exists_on(found, platform)) {
                return ModuleExport{ Found: found };
            }
        },
        .HeldByNamespace => return .HeldByNamespace,
        .Unlisted => {},
    }
    if (data.flags.contains(ModuleFlags.HAS_OPEN_NAMESPACE)) {
        return ModuleExport{ PropertyOfNamespace: table.canonical_id(data.namespace) };
    }
    if (data.flags.contains(ModuleFlags.LISTS_ALL_EXPORTS)) {
        return .Absent;
    }
    return .Unknown;
}

fn binary_search_u32(slice: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = slice[mid];
        if (val == needle) return true;
        if (val < needle) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

pub fn collect_import_aliases(r: *Resolver)! {
    const input = r.input;
    for (entry of input.targets.targets.items) {
        if (entry.module == null) continue;
        const module = entry.module.?;
        if (has_source(module)) continue;
        const namespace = table.namespace_of(module);
        switch (entry.site) {
            .Import imp => {
                add_import_aliases(r, imp, imported_namespace_value(module))?;
            },
            .ImportEquals imp => {
                const value = ResolvedValue.object(namespace_value(namespace).path);
                add_import_alias(r, Decl{ ImportEquals: imp }, value)?;
                if (input.hir.import_eq(imp).flags.contains(Flags.EXPORT)) {
                    r.expose(value.path.id);
                }
            },
            .JsxRuntime, .JsxPackage, .ExportFrom, .ExportStar, .ImportCall,
            .Require, .RequireResolve, .ImportMetaRequire, .ImportMetaResolve,
            .GetBuiltinModule, .MockModule, .ImportByTestRunner, .RequireByTestRunner => {},
        }
    }
    if (!table.exists_on(.BunBundle, input.platform)) return;
    let idx: u32 = 0;
    const total = u32(input.hir.imports_len());
    while (idx < total) : (idx += 1) {
        const imp = ImportId{ raw: idx };
        const is_bundle_import = input.hir.import_decl(imp).spec.eql(resolve_mod.KNOWN_BUN_BUNDLE);
        if (is_bundle_import && !input.hir.is_type_only_import(imp)) {
            add_import_aliases(r, imp, namespace_value(.BunBundle))?;
        }
    }
}

fn find_named_export(r: *const Resolver, namespace: BuiltinId, name: Atom): BuiltinPath? {
    const bname = r.input.names.get(name);
    if (bname == null) return null;
    return find_export(r, namespace, bname.?);
}

pub fn find_export(r: *const Resolver, namespace: BuiltinId, name: BuiltinName): BuiltinPath? {
    const object = table.canonical_id(namespace);
    const found = switch (table.find_export(object, name)) {
        .Found f => f,
        .Unlisted, .HeldByNamespace => return null,
    };
    if (found == object) {
        const is_replaced = binary_search_u32(r.input.replaced, object.to_wire());
        return BuiltinPath{
            id: object,
            mutability: if (is_replaced) .ConstantUnlessWritten else .AlwaysLocked,
        };
    }
    return paths_mod.path_of_member(r, object, .AlwaysLocked, found);
}

fn add_import_aliases(r: *Resolver, imp: ImportId, ns_value: ResolvedValue)! {
    const input = r.input;
    const namespace = ns_value.path.id;
    add_import_alias(r, Decl{ ImportNamespace: imp }, ns_value)?;
    if (path := find_named_export(r, namespace, resolve_mod.KNOWN_DEFAULT)) {
        add_import_alias(r, Decl{ ImportDefault: imp }, ResolvedValue.object(path))?;
    }
    for (spec of input.hir.import_decl(imp).named) {
        const import_spec = input.hir.import_spec(spec);
        if (import_spec.type_only) continue;
        const path_opt = find_named_export(r, namespace, import_spec.imported);
        if (path_opt == null) continue;
        add_import_alias(r, Decl{ ImportSpec: spec }, ResolvedValue.object(path_opt.?))?;
    }
}

fn add_import_alias(r: *Resolver, decl: Decl, value: ResolvedValue)! {
    const bound = r.input.bound;
    const symbol = bound.declared_symbol(decl);
    if (symbol.is_none()) return;
    r.aliases.put(symbol.raw, AliasSource{ Known: value })?;
    switch (value.kind) {
        .ModuleNamespace => r.mention(value.path.id),
        .Object => {},
    }
    if (r.is_exported(symbol) || bound.is_visible_to_eval(symbol) || r.is_named_outside(symbol)) {
        r.expose(value.path.id);
    }
}

pub fn compute_call_state(r: *const Resolver, expr: ExprId): ExprState {
    const input = r.input;
    const sites: [3]ImportSiteKind = [
        ImportSiteKind{ Require: expr },
        ImportSiteKind{ ImportMetaRequire: expr },
        ImportSiteKind{ GetBuiltinModule: expr },
    ];
    let found_module: RuntimeModule? = null;
    for (site of sites) {
        if (m := input.targets.module_at(site)) {
            found_module = m;
            break;
        }
    }
    if (found_module != null && !has_source(found_module.?)) {
        return ExprState.of_path(BuiltinPath{
            id: table.canonical_id(table.namespace_of(found_module.?)),
            mutability: .ConstantUnlessWritten,
        });
    }
    let callee_opt: ExprId? = null;
    switch (input.hir.expr(expr).kind) {
        .Call call => { callee_opt = input.hir.skip_type_assertions(input.hir.call(call).callee); },
        else => {},
    }
    let fn_opt: BuiltinId? = null;
    if (c := callee_opt) {
        fn_opt = mentions.mentioned_id(r.state(c));
    }
    if (callee_opt != null && fn_opt != null) {
        const callee = callee_opt.?;
        const func_id = fn_opt.?;
        if (runner_id := find_runner_that_stub_answers(r, callee, func_id)) {
            const runner = ResolvedValue.object(BuiltinPath{
                id: runner_id,
                mutability: .ConstantUnlessWritten,
            });
            return ExprState{ Builtin: runner.with_side_effects() };
        }
        const canon_fn = table.canonical_id(func_id);
        if (canon_fn == .ObjectGetPrototypeOf || canon_fn == .ReflectGetPrototypeOf) {
            switch (input.hir.expr(expr).kind) {
                .Call call => {
                    const args = input.hir.ids(input.hir.call(call).args);
                    if (args.len > 0) {
                        const operand = args[0];
                        let holder = paths_mod.find_holder_that_proto_of_value_written_here_names(r, operand);
                        if (holder == null) {
                            holder = paths_mod.find_holder_above_function_written_here(r, operand);
                        }
                        if (h := holder) return ExprState{ Held: h };
                    }
                },
                else => {},
            }
        }
        if (canon_fn == .ReflectGet) {
            switch (input.hir.expr(expr).kind) {
                .Call call => {
                    const args = input.hir.ids(input.hir.call(call).args);
                    if (args.len == 2 && r.is_key_of_what_stands_above(args[1])) {
                        if (holder := paths_mod.find_holder_that_proto_of_value_written_here_names(r, args[0])) {
                            return ExprState{ Held: holder };
                        }
                    }
                },
                else => {},
            }
        }
        if (canon_fn == table.canonical_id(.BunJest)) {
            const runner = imported_namespace_value(.BunTest);
            return ExprState{ Held: runner.with_side_effects() };
        }
    }
    if (input.dialect == .Runtime) {
        return runtime_dialect.compute_native_call_state(r, expr);
    }
    return .Unresolved;
}

pub fn compute_state_of_awaited_import(r: *const Resolver, promise: ExprId): ExprState {
    const call = r.input.hir.skip_type_assertions(promise);
    const mod_opt = r.input.targets.module_at(ImportSiteKind{ ImportCall: call });
    if (mod_opt != null && !has_source(mod_opt.?)) {
        return ExprState.of_value(imported_namespace_value(mod_opt.?).with_side_effects());
    }
    return .Unresolved;
}

pub fn is_import_awaited_at_once(r: *const Resolver, call: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let promise = call;
    while (true) {
        const parent = switch (bound.parent_of_expr(promise)) {
            .Expr p => p,
            else => return false,
        };
        const op = hir.type_assertion_operand(parent);
        if (op == null || !op.?.eql(promise)) {
            return switch (hir.expr(parent).kind) {
                .Await => true,
                else => false,
            };
        }
        promise = parent;
    }
}

fn may_take_original(r: *const Resolver, mock: ExprId): bool {
    const hir = r.input.hir;
    const call = switch (hir.expr(mock).kind) {
        .Call c => c,
        else => return false,
    };
    const args = hir.ids(hir.call(call).args);
    if (args.len < 2) return true;
    const factory = hir.skip_type_assertions(args[1]);
    return switch (hir.expr(factory).kind) {
        .Fn fn_id => hir.func(fn_id).params.len > 0,
        else => true,
    };
}

fn find_runner_that_stub_answers(r: *const Resolver, callee: ExprId, stub: BuiltinId): BuiltinId? {
    if (!table.stubs_global(stub)) return null;
    const mk_opt = r.input.hir.member_key(callee);
    if (mk_opt == null) return null;
    const recv_val = r.value_of(mk_opt.?.object);
    if (recv_val == null) return null;
    const receiver = table.canonical_id(recv_val.?.path.id);
    const holder = table.entry(table.canonical_id(stub)).holder;
    if (holder != null && holder.? == receiver) return receiver;
    return null;
}

pub fn visit_import_sites(r: *Resolver)! {
    const input = r.input;
    for (entry of input.targets.targets.items) {
        if (entry.module == null) continue;
        const module = entry.module.?;
        const namespace = table.namespace_of(module);
        r.mention(namespace);
        r.output.loaded.append(namespace)?;
        if (has_source(module)) continue;
        switch (entry.site) {
            .ImportCall call => {
                if (!is_import_awaited_at_once(r, call)) {
                    r.expose(table.canonical_id(namespace));
                }
            },
            .MockModule mock => {
                if (may_take_original(r, mock)) {
                    r.expose(table.canonical_id(namespace));
                }
            },
            .ExportStar, .ImportByTestRunner, .RequireByTestRunner => {
                r.expose(table.canonical_id(namespace));
            },
            .ExportFrom exp_id => {
                for (item_id of input.hir.export_from(exp_id).items) {
                    const item = input.hir.export_spec(item_id);
                    if (item.type_only) continue;
                    if (path := find_named_export(r, namespace, item.local)) {
                        r.mention(path.id);
                        r.expose(path.id);
                    }
                }
            },
            .JsxRuntime, .JsxPackage, .Import, .ImportEquals, .Require,
            .RequireResolve, .ImportMetaRequire, .ImportMetaResolve,
            .GetBuiltinModule => {},
        }
    }
}
