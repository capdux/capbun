// Source: bun-v1.5.0 src/aot/builtins/resolve/module_cache.rs | Eco: decouple

import mention_use from "./mention_use.cp";
import mentions from "./mentions.cp";
import resolver_mod from "./resolver.cp";
import written_members from "./written_members.cp";
import resolve_mod from "../resolve.cp";
import paths_mod from "./paths.cp";
import module_objects from "./module_objects.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const MentionUse = mention_use.MentionUse;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinPath = resolve_mod.BuiltinPath;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinName = table.BuiltinName;
pub const Atom = names_mod.Atom;
pub const SymbolId = resolve_mod.SymbolId;
pub const ExprId = resolve_mod.ExprId;

pub union(enum) KeyOfModuleCache {
    Text: Atom,
    Computed: ExprId,
}

pub fn is_module_cache(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    return canon == table.canonical_id(.ModuleRequireCache) ||
        canon == table.canonical_id(.ModuleRequirePrototypeCache) ||
        canon == table.canonical_id(.NodeModule_cache);
}

pub fn name_of_module_cache(): BuiltinName {
    return table.entry(.ModuleRequireCache).name;
}

pub fn is_table_of_loaders(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    return canon == table.canonical_id(.ModuleRequireExtensions) ||
        canon == table.canonical_id(.ModuleRequirePrototypeExtensions) ||
        canon == table.canonical_id(.NodeModule_extensions);
}

pub fn is_function_that_loader_calls(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    return canon == table.canonical_id(.NodeModule_resolveFilename) ||
        canon == table.canonical_id(.NodeModulePrototypeRequire);
}

pub fn note_use_of_function_that_loader_calls(r: *Resolver, function: ExprId) {
    if (is_stored_to(r, function)) {
        r.expose(.NodeModule);
        r.expose(.ModuleObject);
    }
}

pub fn note_use_of_table_of_loaders(r: *Resolver, tbl: ExprId)! {
    const may_be_written = if (loader := module_objects.find_member_of(r, tbl))
        mention_use.is_deleted(r, loader) || is_stored_to(r, loader)
    else switch (mention_use.classify_use(r, tbl)) {
        .Inspected, .Holder, .ReadByComputedKey, .Aliased => false,
        .Called, .Destructured, .Exposed => true,
    };
    if (may_be_written && r.input.dialect == .Program) {
        r.output.tables_of_loaders_written.append(tbl)?;
    }
    if (may_be_written) r.output.loses_sight_of_module_cache = true;
}

/// `Object.assign(Module, hooks)`, `lay(Module)`, `Module[name] = hook`, `lay(require)`:
/// whoever holds the object may store a function for the loader.
pub fn note_holder_of_loader_functions_out_of_sight(r: *Resolver, holder: ExprId, id: BuiltinId)! {
    if (r.input.dialect != .Program) return;
    const mlist = table.members(written_members.holder_of(id));
    let has_loader = false;
    let has_cache = false;
    for (it of mlist) {
        if (is_function_that_loader_calls(it) || is_table_of_loaders(it)) has_loader = true;
        if (is_module_cache(it)) has_cache = true;
    }
    if (has_loader) r.output.tables_of_loaders_written.append(holder)?;
    if (has_cache) {
        r.output.places_that_hand_module_cache_on.append(holder)?;
        if (assigns_module_cache_to_name(r, holder, id)) {
            r.output.passed_module_caches.append(holder)?;
        }
    }
}

/// `({ cache } = require)`
fn assigns_module_cache_to_name(r: *const Resolver, holder: ExprId, id: BuiltinId): bool {
    const hir = r.input.hir;
    const user = switch (r.input.bound.parent_of_expr(r.outermost_assertion_of(holder))) {
        .Expr e => e,
        else => return false,
    };
    const target = switch (hir.expr(user).kind) {
        .Assign assign => if (assign.op == null) assign.target else return false,
        else => return false,
    };
    const properties = switch (hir.expr(hir.skip_type_assertions(target)).kind) {
        .Object props => props,
        else => return false,
    };
    const object = ResolvedValue.object(BuiltinPath{ id: id, mutability: .ChangesOnItsOwn });
    for (prop_id of properties) {
        switch (hir.prop(prop_id).key) {
            .Name name => {
                if (member := paths_mod.find_named_member(r, object, name)) {
                    if (is_module_cache(member.id)) return true;
                }
            },
            else => return true,
        }
    }
    return false;
}

struct DeletingCall { user: ExprId, key: ExprId }

fn climb_type_assertions(r: *const Resolver, start: ExprId): ExprId {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let cur = start;
    while (true) {
        switch (bound.parent_of_expr(cur)) {
            .Expr parent => {
                if (op := hir.type_assertion_operand(parent)) {
                    if (op.eql(cur)) { cur = parent; continue; }
                }
                break;
            },
            else => break,
        }
    }
    return cur;
}

fn find_deleting_call(r: *const Resolver, tbl: ExprId): DeletingCall? {
    const hir = r.input.hir;
    const operand = climb_type_assertions(r, tbl);
    const user = switch (r.input.bound.parent_of_expr(operand)) {
        .Expr e => e,
        else => return null,
    };
    const call_id = switch (hir.expr(user).kind) {
        .Call c => c,
        else => return null,
    };
    const call = hir.call(call_id);
    const callee = hir.skip_type_assertions(call.callee);
    const operands = hir.ids(call.args);
    let is_deletion = false;
    if (mid := mentions.mentioned_id(r.state(callee))) {
        is_deletion = table.canonical_id(mid) == .ReflectDeleteProperty;
    }
    if (!is_deletion || operands.len < 2 || !operands[0].eql(operand)) return null;
    const key = operands[1];
    return switch (hir.expr(key).kind) {
        .Spread => null,
        else => DeletingCall{ user: user, key: key },
    };
}

pub fn is_stored_to(r: *const Resolver, entry: ExprId): bool {
    const target = climb_type_assertions(r, entry);
    return r.input.bound.get_assignment_target(r.input.hir, target) != null;
}

fn is_let_out_of_sight(r: *const Resolver, object: ExprId): bool {
    return switch (mention_use.classify_use(r, object)) {
        .Inspected, .Holder, .ReadByComputedKey, .Destructured => false,
        .Called, .Aliased, .Exposed => true,
    };
}

fn find_variables_let_out_of_sight(r: *const Resolver, allocator: std.mem.Allocator): std.AutoHashMap(u32, void)! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let out = std.AutoHashMap(u32, void).init(allocator);
    errdefer out.deinit();
    let idx: u32 = 0;
    const total = u32(hir.exprs_len());
    while (idx < total) : (idx += 1) {
        const name = ExprId{ raw: idx };
        switch (hir.expr(name).kind) {
            .Ident => switch (bound.binding(name)) {
                .Symbol variable => { if (is_let_out_of_sight(r, name)) out.put(variable.raw, {})?; },
                else => {},
            },
            else => {},
        }
    }
    return out;
}

fn find_variable_initialized_by(r: *const Resolver, entry: ExprId): SymbolId? {
    const hir = r.input.hir;
    const initializer = climb_type_assertions(r, entry);
    const declarator = switch (r.input.bound.parent_of_expr(initializer)) {
        .VarInit d => d,
        else => return null,
    };
    return switch (r.input.bound.initialized_binding(hir.var_decl(declarator).pat)) {
        .Symbol variable => variable,
        .Arguments, .CommonJs, .Free => null,
    };
}

fn is_entry_handed_on(r: *Resolver, entry: ExprId): bool! {
    switch (mention_use.classify_use(r, entry)) {
        .Aliased => {},
        else => return is_let_out_of_sight(r, entry),
    }
    const variable_opt = find_variable_initialized_by(r, entry);
    if (variable_opt == null) return true;
    if (!r.variables_let_out_of_sight_ready) {
        r.variables_let_out_of_sight = find_variables_let_out_of_sight(r, r.allocator)?;
        r.variables_let_out_of_sight_ready = true;
    }
    return r.variables_let_out_of_sight.contains(variable_opt.?.raw);
}

/// `require.cache[key]` in a file whose direct eval may replace `require`:
/// the keys that the file spells count all the same.
pub fn note_cache_of_unresolved_require(r: *Resolver, require_expr: ExprId)! {
    const tbl_opt = module_objects.find_member_of(r, require_expr);
    if (tbl_opt == null) return;
    const tbl = tbl_opt.?;
    const mk_opt = r.input.hir.member_key(tbl);
    if (mk_opt == null) return;
    const name = switch (mk_opt.?.key) {
        .Name n => n,
        else => { return; },
    };
    const object = ResolvedValue.object(BuiltinPath{ id: .ModuleRequire, mutability: .ChangesOnItsOwn });
    if (member := paths_mod.find_named_member(r, object, name)) {
        if (is_module_cache(member.id)) note_use_of_module_cache(r, tbl)?;
    }
}

pub fn note_use_of_module_cache(r: *Resolver, tbl: ExprId)! {
    const hir = r.input.hir;
    if (entry := module_objects.find_member_of(r, tbl)) {
        const deleted = mention_use.is_deleted(r, entry);
        if (deleted) r.output.entries_deleted_from_module_cache.append(entry)?;
        const stored = is_stored_to(r, entry);
        if (stored) r.output.entries_stored_in_module_cache.append(entry)?;
        const is_taken_out = deleted || stored;
        const is_handed_on = !is_taken_out && r.input.runs_tests && is_entry_handed_on(r, entry)?;
        if (is_taken_out || is_handed_on) {
            const mk = hir.member_key(entry).?;
            const key: KeyOfModuleCache = switch (mk.key) {
                .Name text => KeyOfModuleCache{ Text: text },
                .PrivateName text => KeyOfModuleCache{ Text: text },
                .Computed k => KeyOfModuleCache{ Computed: k },
            };
            if (is_taken_out) {
                r.output.keys_taken_out_of_module_cache.append(key)?;
            } else {
                r.output.keys_of_entries_handed_on.append(key)?;
            }
        }
        r.output.gets_at_entries_of_module_cache = true;
        return;
    }
    if (dc := find_deleting_call(r, tbl)) {
        r.output.entries_deleted_from_module_cache.append(dc.user)?;
        const key: KeyOfModuleCache = switch (hir.index_member_key(hir.skip_type_assertions(dc.key))) {
            .Name text => KeyOfModuleCache{ Text: text },
            .PrivateName text => KeyOfModuleCache{ Text: text },
            .Computed k => KeyOfModuleCache{ Computed: k },
        };
        r.output.gets_at_entries_of_module_cache = true;
        r.output.keys_taken_out_of_module_cache.append(key)?;
        return;
    }
    const use_kind = mention_use.classify_use(r, tbl);
    const gets_at_entries = switch (use_kind) {
        .Aliased => false,
        else => true,
    };
    if (gets_at_entries) r.output.gets_at_entries_of_module_cache = true;
    const is_handed_on = switch (use_kind) {
        .Inspected, .Holder, .ReadByComputedKey, .Aliased => false,
        .Called, .Destructured, .Exposed => true,
    };
    if (is_handed_on) {
        r.output.loses_sight_of_module_cache = true;
        r.output.hands_module_cache_on = true;
        if (r.input.dialect == .Program) {
            r.output.places_that_hand_module_cache_on.append(tbl)?;
            r.output.passed_module_caches.append(tbl)?;
        }
    }
}
