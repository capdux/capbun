// Source: bun-v1.5.0 src/aot/lower/scope/plan/sharing.rs | Eco: decouple

import ir_keys from "../../ir/keys.cp";
import loop_updates from "./loop_updates.cp";
import tables_mod from "./tables.cp";
import dead_zone from "../dead_zone.cp";

pub const ClassSlot = ir_keys.ClassSlot;
pub const VariableKey = ir_keys.VariableKey;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const WalkedFunctionId = u32;

pub struct RegistryPair { scope: ScopeId, binding: u64 }
pub struct BindingUserPair { binding: u64, user: WalkedFunctionId }
pub struct UserBindingPair { user: WalkedFunctionId, binding: u64 }
pub struct BindingVarPair { binding: u64, key: VariableKey }
pub struct UserSymbolPair { user: WalkedFunctionId, symbol: SymbolId }
pub struct BindingFieldPair { binding: u64, field: u32 }
pub struct ScopeSymbolPair { scope: ScopeId, symbol: SymbolId }

pub struct Initialization {
    time: u32,
    precedes_hoisted_functions: bool,
    static fn at_scope_entry(): Initialization { return Initialization{ time: 0, precedes_hoisted_functions: true }; }
}

pub struct CapturedBinding {
    binding: u64,
    scope: ScopeId,
    owner: WalkedFunctionId,
    is_immutable: bool,
    initialization: Initialization?,
}

pub struct BindingSharing {
    shared: std.array_list.Managed(u64),
    variables: std.array_list.Managed(BindingVarPair),
    captured: std.array_list.Managed(CapturedBinding),
    captured_uses: std.array_list.Managed(UserBindingPair),
    instance_fields: std.array_list.Managed(BindingFieldPair),
    initialized_holders: std.array_list.Managed(UserSymbolPair),
    registries: std.array_list.Managed(RegistryPair),
    fields_for_eval: std.array_list.Managed(u64),
    fields_for_handlers: std.array_list.Managed(u64),
    stored_under_handlers: std.array_list.Managed(std.array_list.Managed(u64)),

    static fn init(allocator: std.mem.Allocator): BindingSharing {
        return BindingSharing{
            shared: std.array_list.Managed(u64).init(allocator),
            variables: std.array_list.Managed(BindingVarPair).init(allocator),
            captured: std.array_list.Managed(CapturedBinding).init(allocator),
            captured_uses: std.array_list.Managed(UserBindingPair).init(allocator),
            instance_fields: std.array_list.Managed(BindingFieldPair).init(allocator),
            initialized_holders: std.array_list.Managed(UserSymbolPair).init(allocator),
            registries: std.array_list.Managed(RegistryPair).init(allocator),
            fields_for_eval: std.array_list.Managed(u64).init(allocator),
            fields_for_handlers: std.array_list.Managed(u64).init(allocator),
            stored_under_handlers: std.array_list.Managed(std.array_list.Managed(u64)).init(allocator),
        };
    }

    ~init() {
        _.shared.deinit();
        _.variables.deinit();
        _.captured.deinit();
        _.captured_uses.deinit();
        _.instance_fields.deinit();
        _.initialized_holders.deinit();
        _.registries.deinit();
        _.fields_for_eval.deinit();
        _.fields_for_handlers.deinit();
        for (*list of _.stored_under_handlers.items) list.deinit();
        _.stored_under_handlers.deinit();
    }
}

fn find_registries(allocator: std.mem.Allocator, context: auto, variables: []const ScopeSymbolPair): std.array_list.Managed(RegistryPair)! {
    let registries = std.array_list.Managed(RegistryPair).init(allocator);
    errdefer registries.deinit();
    if (!context.input.has_find_registries()) return registries;
    let symbols = std.array_list.Managed(SymbolId).init(allocator);
    defer symbols.deinit();
    symbols.ensureTotalCapacity(variables.len)?;
    for (it of variables) symbols.append(it.symbol)?;
    let answers = context.input.call_find_registries(allocator, symbols.items)?;
    defer answers.deinit();
    let idx: usize = 0;
    while (idx < variables.len && idx < answers.items.len) : (idx += 1) {
        if (answers.items[idx]) {
            registries.append(RegistryPair{ scope: variables[idx].scope, binding: context.encode_symbol_binding(variables[idx].symbol) })?;
        }
    }
    sort_registry_pairs(registries.items);
    return registries;
}

pub fn compute_sharing(
    allocator: std.mem.Allocator, context: auto, forms: auto, uses: auto, captures_mod: auto, class_mod: auto,
): BindingSharing! {
    let exported = collect_exported_symbols(allocator, context, forms)?;
    defer exported.deinit();
    let seen_by_eval = std.array_list.Managed(u64).init(allocator);
    defer seen_by_eval.deinit();
    for (eval_use of uses.eval_uses.items) seen_by_eval.append(eval_use.binding)?;
    sort_unique_u64(*seen_by_eval);
    const input = context.input;
    let read_as_members = input.modules.collect_bindings_read_as_members(allocator, input.file)?;
    defer read_as_members.deinit();
    sort_unique_u32(*read_as_members);
    let by_binding = std.array_list.Managed(BindingUserPair).init(allocator);
    defer by_binding.deinit();
    by_binding.ensureTotalCapacity(uses.uses.items.len)?;
    for (entry of uses.uses.items) by_binding.append(BindingUserPair{ binding: entry.binding, user: entry.user })?;
    sort_by_binding(by_binding.items);

    let sharing = BindingSharing.init(allocator);
    errdefer sharing.~init();
    let may_hold_registries = std.array_list.Managed(ScopeSymbolPair).init(allocator);
    defer may_hold_registries.deinit();
    let readers = std.array_list.Managed(BindingUserPair).init(allocator);
    defer readers.deinit();

    let run_start: usize = 0;
    while (run_start < by_binding.items.len) {
        const binding = by_binding.items[run_start].binding;
        let run_end = run_start + 1;
        while (run_end < by_binding.items.len && by_binding.items[run_end].binding == binding) : (run_end += 1) {}
        const raw_run = by_binding.items[run_start..run_end];
        run_start = run_end;
        const owner_opt = context.owner_of_encoded(binding);
        if (owner_opt == null) continue;
        const owner = owner_opt.?;
        const is_exported = context.is_encoded_listed_in(binding, exported.items);
        const is_seen_by_eval = seen_by_eval.items.len != 0 && binary_search_u64(seen_by_eval.items, binding);
        let active_run: []const BindingUserPair = raw_run;
        if (!is_exported && !is_seen_by_eval
            && (context.is_holder_without_value_encoded(binding) || is_captured_constant(context, owner, raw_run, read_as_members.items)))
        {
            readers.clearRetainingCapacity();
            readers.appendSlice(raw_run)?;
            drop_users_behind_initialization(context, owner, *readers, *sharing, captures_mod, class_mod)?;
            active_run = readers.items;
        }
        if (active_run.len == 0) continue;
        let used_by_other = false;
        let used_by_other_body = false;
        const body_of_owner = context.module_bodies[@as(usize, owner)];
        for (item of active_run) {
            if (item.user != owner) used_by_other = true;
            if (context.module_bodies[@as(usize, item.user)] != body_of_owner) used_by_other_body = true;
        }
        const is_shared = is_exported || is_seen_by_eval || used_by_other;
        if (is_shared) sharing.shared.append(binding)?;

        let key_opt: VariableKey? = null;
        if (sym_opt := context.decode_symbol(binding)) {
            if (is_exported) { key_opt = symbol_key(context, sym_opt); }
            else if (used_by_other_body) { key_opt = find_variable_key_between_bodies(context, binding); }
            else if (is_shared) { key_opt = find_variable_key(context, binding, is_seen_by_eval); }
        } else if (used_by_other_body) {
            key_opt = find_variable_key_between_bodies(context, binding);
        } else if (is_shared) {
            key_opt = find_variable_key(context, binding, is_seen_by_eval);
        }
        if (key := key_opt) { sharing.variables.append(BindingVarPair{ binding: binding, key: key })?; continue; }
        const captured = describe_captured_binding(context, binding, owner, class_mod);
        if (sym_id := context.decode_symbol(binding)) {
            if (is_shared && context.input.has_find_registries()) {
                may_hold_registries.append(ScopeSymbolPair{ scope: captured.scope, symbol: sym_id })?;
            }
        }
        sharing.captured.append(captured)?;
        for (item of active_run) sharing.captured_uses.append(UserBindingPair{ user: item.user, binding: item.binding })?;
    }

    const used_count = sharing.variables.items.len;
    for (symbol of exported.items) {
        const binding = context.encode_symbol_binding(symbol);
        if (forms[@as(usize, symbol)] == .Stored && !find_var_by_binding(sharing.variables.items[0..used_count], binding)) {
            sharing.shared.append(binding)?;
            if (field := context.find_instance_field(symbol)) {
                sharing.instance_fields.append(BindingFieldPair{ binding: binding, field: field })?;
            } else {
                sharing.variables.append(BindingVarPair{ binding: binding, key: symbol_key(context, symbol) })?;
            }
        }
    }
    sort_captured_by_binding(sharing.captured.items);
    let registries = find_registries(allocator, context, may_hold_registries.items)?;
    errdefer registries.deinit();
    hold_in_every_closure(allocator, context, registries.items, *sharing.captured_uses)?;
    sharing.registries.deinit();
    sharing.registries = registries;
    let eval_fields = collect_fields_for_eval(allocator, context, uses, sharing.captured.items, captures_mod)?;
    sharing.fields_for_eval.deinit();
    sharing.fields_for_eval = eval_fields;
    collect_what_is_stored_under_handlers(allocator, context, forms, *sharing)?;
    sort_user_binding_pairs(sharing.captured_uses.items);
    sort_binding_vars(sharing.variables.items);
    sort_u64_slice(sharing.shared.items);
    return sharing;
}

fn hold_in_every_closure(
    allocator: std.mem.Allocator, context: auto, held: []const RegistryPair, uses: *std.array_list.Managed(UserBindingPair),
)! {
    if (held.len == 0) return;
    const scopes = context.input.bound.scopes;
    let is_met = std.array_list.Managed(bool).init(allocator);
    defer is_met.deinit();
    is_met.appendNTimes(false, context.walk.functions.len)?;
    let scope_idx: usize = 0;
    while (scope_idx < scopes.len && scope_idx < context.scope_functions.len) : (scope_idx += 1) {
        const fn_opt = context.scope_functions[scope_idx];
        if (fn_opt == null) continue;
        const function = fn_opt.?;
        if (is_met.items[@as(usize, function)]) continue;
        is_met.items[@as(usize, function)] = true;
        let around = scopes[scope_idx].parent.some();
        while (outer := around) {
            if (owner := context.scope_functions[@as(usize, outer)]) {
                if (context.module_bodies[@as(usize, owner)] == context.module_bodies[@as(usize, function)]) {
                    let pos = partition_point_registry_scope(held, outer);
                    while (pos < held.len && held[pos].scope == outer) : (pos += 1) {
                        uses.append(UserBindingPair{ user: function, binding: held[pos].binding })?;
                    }
                }
            }
            around = scopes[@as(usize, outer)].parent.some();
        }
    }
}

fn describe_captured_binding(context: auto, binding: u64, owner: WalkedFunctionId, class_mod: auto): CapturedBinding {
    let immut = is_immutable(context, binding, class_mod) || loop_updates.is_stored_only_by_own_loop_update(context, binding);
    let initialization = find_initialization(context, binding, class_mod);
    if (!immut) {
        if (time := find_time_of_last_store(context, binding, owner)) {
            immut = true;
            const max_time = if (init_val := initialization) (if (init_val.time > time) init_val.time else time) else time;
            initialization = Initialization{ time: max_time, precedes_hoisted_functions: false };
        }
    }
    const is_entered_once_per_instance = context.instances != null
        && context.is_entered_once_per_instance(context.scope_of_encoded(binding))
        && !context.is_module_instance_slot(binding);
    return CapturedBinding{
        binding: binding, scope: context.storage_scope_encoded(binding), owner: owner,
        is_immutable: immut && !is_entered_once_per_instance, initialization: initialization,
    };
}

fn find_time_of_last_store(context: auto, binding: u64, owner: WalkedFunctionId): u32? {
    if (context.is_this_slot(binding)) return find_time_of_only_super_call(context, context.slot_scope_of(binding));
    const sym_opt = context.decode_symbol(binding);
    if (sym_opt == null) return null;
    const symbol = sym_opt.?;
    if (context.find_made_at_first_read(symbol) != null) return null;
    const bound = context.input.bound;
    if (bound.is_visible_to_eval(symbol)) return null;
    const time = context.walk.last_store_times[@as(usize, symbol)];
    if (time == 0 || time == 0xFFFFFFFF) return null;
    if (context.walk.symbol_initializations[@as(usize, symbol)] == null && bound.initial_state(symbol) != .Undefined) return null;
    const all_stores = context.walk.symbol_stores;
    let first: usize = 0;
    while (first < all_stores.len && all_stores[first].symbol < symbol) : (first += 1) {}
    let end = first;
    while (end < all_stores.len && all_stores[end].symbol == symbol) : (end += 1) {}
    const stores = all_stores[first..end];
    for (store of stores) { if (store.owner != owner) return null; }
    return if (context.is_stable_ignoring_stores(symbol, stores)) time else null;
}

fn find_time_of_only_super_call(context: auto, scope: ScopeId): u32? {
    const bindings = context.walk.this_bindings;
    let first: usize = 0;
    while (first < bindings.len && bindings[first].scope < scope) : (first += 1) {}
    let end = first;
    while (end < bindings.len && bindings[end].scope == scope) : (end += 1) {}
    if (end - first == 1 && bindings[first].is_super) return context.find_this_slot_initialization(scope);
    return null;
}

fn is_captured_constant(context: auto, owner: WalkedFunctionId, uses: []const BindingUserPair, read_as_members: []const SymbolId): bool {
    if (uses.len == 0) return false;
    const sym_opt = context.decode_symbol(uses[0].binding);
    if (sym_opt == null) return false;
    const symbol = sym_opt.?;
    let has_other_user = false;
    for (u of uses) { if (u.user != owner) { has_other_user = true; break; } }
    if (!has_other_user || binary_search_u32(read_as_members, symbol)) return false;
    const input = context.input;
    return dead_zone.find_constant_initializer(input.hir, input.bound, input.compiled.analysis.decisions, symbol) != null;
}

fn drop_users_behind_initialization(
    context: auto, owner: WalkedFunctionId, users: *std.array_list.Managed(BindingUserPair),
    sharing: *BindingSharing, captures_mod: auto, class_mod: auto,
)! {
    if (users.items.len == 0) return;
    const binding = users.items[0].binding;
    const sym_opt = context.decode_symbol(binding);
    if (sym_opt == null) return;
    const symbol = sym_opt.?;
    const walk = context.walk;
    const is_reached = switch (context.input.bound.initial_state(symbol)) {
        .Uninitialized => true,
        else => !walk.is_initialized_conditionally[@as(usize, symbol)],
    };
    const holder = describe_captured_binding(context, binding, owner, class_mod);
    if (!holder.is_immutable || !is_reached) return;
    let w: usize = 0;
    let r: usize = 0;
    while (r < users.items.len) : (r += 1) {
        const user = users.items[r].user;
        if (user != owner && captures_mod.is_initialized_before(walk.functions, holder, user, 0xFFFFFFFF)) {
            sharing.initialized_holders.append(UserSymbolPair{ user: user, symbol: symbol })?;
        } else {
            users.items[w] = users.items[r];
            w += 1;
        }
    }
    users.items.len = w;
}

pub fn is_immutable(context: auto, binding: u64, class_mod: auto): bool {
    if (sym_id := context.decode_symbol(binding)) {
        return context.find_made_at_first_read(sym_id) == null
            && context.is_stable_ignoring_none(sym_id)
            && !context.input.modules.is_replaceable(context.input.file, sym_id);
    }
    const scope = context.slot_scope_of(binding);
    const slot = context.slot_kind_of(binding);
    switch (slot) {
        .This => return !context.is_stored_slot(scope, slot),
        .ArgumentsBinding => return !context.is_stored_slot(scope, slot),
        .CommonJs => return !context.is_stored_slot(scope, slot),
        .Class cls_slot => {
            switch (cls_slot) {
                .StaticField => return false,
                .DecoratorState => return false,
                else => return !class_mod.is_filled_by_decorators(context.input.hir, cls_slot),
            }
        }
        .TemplateObject => return false,
        else => return true,
    }
}

fn symbol_key(context: auto, id: SymbolId): VariableKey { return VariableKey.symbol(context.input.file, id); }

fn find_variable_key(context: auto, binding: u64, is_seen_by_eval: bool): VariableKey? {
    const scope = context.scope_of_encoded(binding);
    if (!context.is_module_level_scope[@as(usize, scope)]) return null;
    if (is_seen_by_eval && context.input.bound.code_unit(scope) != .File) return null;
    return create_variable_key(context, binding);
}

fn find_variable_key_between_bodies(context: auto, binding: u64): VariableKey? {
    const scope = context.scope_of_encoded(binding);
    if (context.input.bound.code_unit(scope) != .File || context.walk.is_repeated_scope[@as(usize, scope)]) return null;
    return create_variable_key(context, binding);
}

fn create_variable_key(context: auto, binding: u64): VariableKey? {
    if (sym_id := context.decode_symbol(binding)) return symbol_key(context, sym_id);
    const scope = context.slot_scope_of(binding);
    const slot = context.slot_kind_of(binding);
    switch (slot) {
        .Class cls_slot => switch (context.input.bound.scopes[@as(usize, scope)].kind) {
            .Class cls_id => return VariableKey.class_slot(context.input.file, cls_id, cls_slot),
            else => return null,
        },
        .CommonJs variable => return VariableKey.module_path(context.input.file, variable),
        else => return null,
    }
}

fn is_derived_constructor_scope(context: auto, scope: ScopeId, class_mod: auto): bool {
    const hir = context.input.hir;
    const bound = context.input.bound;
    const function = switch (bound.scopes[@as(usize, scope)].kind) { .Fn f => f, else => return false };
    if (hir.runtime_function_kind(function) != .Constructor) return false;
    if (cls_id := bound.function_class(function)) return class_mod.is_derived_class(hir, cls_id);
    return false;
}

fn find_initialization(context: auto, binding: u64, class_mod: auto): Initialization? {
    const walk = context.walk;
    if (sym_id := context.decode_symbol(binding)) return walk.symbol_initializations[@as(usize, sym_id)];
    const scope = context.slot_scope_of(binding);
    const slot = context.slot_kind_of(binding);
    switch (slot) {
        .Class cls_slot => switch (cls_slot) {
            .StaticField => return null,
            .DecoratorState => return null,
            else => {
                const time_opt = context.find_slot_initialization(scope, slot);
                if (time_opt == null) return null;
                return Initialization{ time: time_opt.?, precedes_hoisted_functions: false };
            }
        },
        .This => return if (is_derived_constructor_scope(context, scope, class_mod)) null else Initialization.at_scope_entry(),
        else => return Initialization.at_scope_entry(),
    }
}

fn collect_exported_symbols(allocator: std.mem.Allocator, context: auto, forms: auto): std.array_list.Managed(SymbolId)! {
    const input = context.input;
    let symbols = std.array_list.Managed(SymbolId).init(allocator);
    errdefer symbols.deinit();
    for (export_item of input.modules.exports(input.file)) {
        switch (export_item.binding) {
            .Variable variable => { if (variable.file == input.file) symbols.append(variable.id)?; }
            else => {}
        }
    }
    let body_scopes = std.array_list.Managed(ScopeId).init(allocator);
    defer body_scopes.deinit();
    for (callback of input.modules.inner_modules(input.file)) body_scopes.append(input.bound.fns[@as(usize, callback)].scope)?;
    if (input.modules.kind(input.file) == .CommonJs) body_scopes.append(context.file_scope)?;
    if (body_scopes.items.len > 0) {
        sort_unique_u32(*body_scopes);
        const commonjs = input.modules.commonjs();
        let sym_idx: u32 = 0;
        for (form of forms) {
            if (form == .Stored && binary_search_u32(body_scopes.items, context.declaring_scope(sym_idx)) && commonjs.is_exported_binding(input.file, sym_idx)) {
                symbols.append(sym_idx)?;
            }
            sym_idx += 1;
        }
    }
    if (req_sym := input.modules.wrapped().require_function(input.file)) symbols.append(req_sym)?;
    sort_unique_u32(*symbols);
    return symbols;
}

fn collect_what_is_stored_under_handlers(allocator: std.mem.Allocator, context: auto, forms: auto, sharing: *BindingSharing)! {
    const tries = context.walk.tries;
    let scopes_tree: tables_mod.ScopeTree? = null;
    defer { if (tree := scopes_tree) { let owned = tree; owned.~init(); } }
    let stored = std.array_list.Managed(std.array_list.Managed(u64)).init(allocator);
    errdefer { for (*list of stored.items) list.deinit(); stored.deinit(); }
    let ti: usize = 0;
    while (ti < tries.len) : (ti += 1) stored.append(std.array_list.Managed(u64).init(allocator))?;
    let fields = std.array_list.Managed(u64).init(allocator);
    errdefer fields.deinit();
    let rev_idx = tries.len;
    while (rev_idx > 0) {
        rev_idx -= 1;
        const walked = tries[rev_idx];
        let bindings = stored.items[rev_idx];
        stored.items[rev_idx] = std.array_list.Managed(u64).init(allocator);
        errdefer bindings.deinit();
        bindings.appendSlice(walked.stored)?;
        let w: usize = 0;
        let r: usize = 0;
        while (r < bindings.items.len) : (r += 1) {
            const b = bindings.items[r];
            let keep = false;
            if (sym_id := context.decode_symbol(b)) {
                if (forms[@as(usize, sym_id)] == .Stored && context.owner_of_encoded(b) == walked.function) {
                    if (scopes_tree == null) scopes_tree = tables_mod.ScopeTree.init(allocator, context)?;
                    keep = scopes_tree.?.encloses(context.scope_of_encoded(b), walked.boundary);
                }
            }
            if (keep) { bindings.items[w] = b; w += 1; }
        }
        bindings.items.len = w;
        if (around := walked.parent) stored.items[@as(usize, around)].appendSlice(bindings.items)?;
        const number_of_stores = @as(u64, bindings.items.len);
        sort_unique_u64(*bindings);
        if (@as(u64, bindings.items.len) * number_of_stores > @as(u64, walked.size)) fields.appendSlice(bindings.items)?;
        stored.items[rev_idx].deinit();
        stored.items[rev_idx] = bindings;
    }
    sort_unique_u64(*fields);
    for (*old of sharing.stored_under_handlers.items) old.deinit();
    sharing.stored_under_handlers.deinit();
    sharing.stored_under_handlers = stored;
    sharing.fields_for_handlers.deinit();
    sharing.fields_for_handlers = fields;
}

fn collect_fields_for_eval(
    allocator: std.mem.Allocator, context: auto, uses: auto, captured: []const CapturedBinding, captures_mod: auto,
): std.array_list.Managed(u64)! {
    const functions = context.walk.functions;
    let fields = std.array_list.Managed(u64).init(allocator);
    errdefer fields.deinit();
    for (eval_use of uses.eval_uses.items) {
        const idx_opt = binary_search_captured(captured, eval_use.binding);
        if (idx_opt == null) continue;
        const binding = captured[idx_opt.?];
        if (!(binding.is_immutable && captures_mod.is_initialized_before(functions, binding, eval_use.function, eval_use.time))) {
            fields.append(binding.binding)?;
        }
    }
    sort_unique_u64(*fields);
    return fields;
}

fn sort_u32_slice(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_unique_u32(list: *std.array_list.Managed(u32)) {
    sort_u32_slice(list.items);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) { if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; } }
    list.items.len = w;
}
fn sort_u64_slice(items: []u64) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_unique_u64(list: *std.array_list.Managed(u64)) {
    sort_u64_slice(list.items);
    if (list.items.len <= 1) return;
    let w: usize = 1;
    let r: usize = 1;
    while (r < list.items.len) : (r += 1) { if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; } }
    list.items.len = w;
}
fn binary_search_u32(items: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (items[m] == needle) return true; if (items[m] < needle) { lo = m + 1; } else { hi = m; } }
    return false;
}
fn binary_search_u64(items: []const u64, needle: u64): bool {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (items[m] == needle) return true; if (items[m] < needle) { lo = m + 1; } else { hi = m; } }
    return false;
}
fn binary_search_captured(items: []const CapturedBinding, binding: u64): usize? {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (items[m].binding == binding) return m; if (items[m].binding < binding) { lo = m + 1; } else { hi = m; } }
    return null;
}
fn find_var_by_binding(items: []const BindingVarPair, binding: u64): bool {
    for (item of items) { if (item.binding == binding) return true; }
    return false;
}
fn partition_point_registry_scope(items: []const RegistryPair, scope: ScopeId): usize {
    let lo: usize = 0;
    let hi: usize = items.len;
    while (lo < hi) { const m = lo + (hi - lo) / 2; if (items[m].scope < scope) { lo = m + 1; } else { hi = m; } }
    return lo;
}
fn sort_by_binding(items: []BindingUserPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].binding > key.binding || (items[j - 1].binding == key.binding && items[j - 1].user > key.user))) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_captured_by_binding(items: []CapturedBinding) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].binding > key.binding) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_registry_pairs(items: []RegistryPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].scope > key.scope || (items[j - 1].scope == key.scope && items[j - 1].binding > key.binding))) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_user_binding_pairs(items: []UserBindingPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && (items[j - 1].user > key.user || (items[j - 1].user == key.user && items[j - 1].binding > key.binding))) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
fn sort_binding_vars(items: []BindingVarPair) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].binding > key.binding) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
