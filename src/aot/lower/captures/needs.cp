// Source: bun-v1.5.0 src/aot/lower/captures/needs.rs | Eco: decouple

pub const ScopeId = u32;
pub const SymbolId = u32;
pub const WalkedFunctionId = u32;
pub const BindingRefKey = u64;

pub const MOST_CAPTURES_HANDED_OVER_AT_A_CALL: usize = 4;
const INDEX_NONE: u32 = 0xFFFF_FFFF;
const U32_MAX: u32 = 0xFFFF_FFFF;

pub struct OwnedEnvironment {
    scope: ScopeId,
    owner: WalkedFunctionId,

    fn compare(other: OwnedEnvironment): i32 {
        if (_.scope != other.scope) return if (_.scope < other.scope) -1 else 1;
        if (_.owner != other.owner) return if (_.owner < other.owner) -1 else 1;
        return 0;
    }
}

pub enum StandingKind { WithinLimit, OverLimit, Settled }

pub struct Standing {
    kind: StandingKind,
    scopes_supplied: std.array_list.Managed(OwnedEnvironment),

    static fn init(allocator: std.mem.Allocator): Standing {
        return Standing{
            kind: StandingKind.WithinLimit,
            scopes_supplied: std.array_list.Managed(OwnedEnvironment).init(allocator),
        };
    }

    ~init() { _.scopes_supplied.deinit(); }

    fn unsettle_unless_supplied(*_, scope: OwnedEnvironment) {
        if (_.kind == StandingKind.Settled && !binary_search_env(_.scopes_supplied.items, scope)) {
            _.kind = StandingKind.OverLimit;
            _.scopes_supplied.clearRetainingCapacity();
        }
    }
}

pub struct Needs {
    bindings: std.array_list.Managed(BindingRefKey),
    environments: std.array_list.Managed(OwnedEnvironment),
    standing: Standing,

    static fn init(allocator: std.mem.Allocator): Needs {
        return Needs{
            bindings: std.array_list.Managed(BindingRefKey).init(allocator),
            environments: std.array_list.Managed(OwnedEnvironment).init(allocator),
            standing: Standing.init(allocator),
        };
    }

    ~init() {
        _.bindings.deinit();
        _.environments.deinit();
        _.standing.~init();
    }
}

pub struct SuppliedValue { binding: BindingRefKey, owner: WalkedFunctionId }
pub struct CopiedEntry { binding: BindingRefKey, scope: ScopeId }

pub struct SuppliedCaptures {
    values: std.array_list.Managed(SuppliedValue),
    environments: std.array_list.Managed(OwnedEnvironment),

    static fn init(allocator: std.mem.Allocator): SuppliedCaptures {
        return SuppliedCaptures{
            values: std.array_list.Managed(SuppliedValue).init(allocator),
            environments: std.array_list.Managed(OwnedEnvironment).init(allocator),
        };
    }

    ~init() {
        _.values.deinit();
        _.environments.deinit();
    }
}

pub struct ListedBindings {
    places_of_symbols: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, bindings: auto): ListedBindings! {
        let number_of_symbols: usize = 0;
        while (number_of_symbols < bindings.len && bindings[number_of_symbols].is_symbol()) {
            number_of_symbols += 1;
        }
        const number_of_places: usize = if (number_of_symbols > 0)
            usize(bindings[number_of_symbols - 1].symbol_id()) + 1
        else
            0;
        let places = std.array_list.Managed(u32).init(allocator);
        errdefer places.deinit();
        places.appendNTimes(INDEX_NONE, number_of_places)?;
        let place: u32 = 0;
        while (usize(place) < number_of_symbols) : (place += 1) {
            places.items[usize(bindings[usize(place)].symbol_id())] = place;
        }
        return ListedBindings{ places_of_symbols: places };
    }

    ~init() { _.places_of_symbols.deinit(); }

    fn find_index(bindings: auto, binding_key: BindingRefKey, is_sym: bool, sym_id: SymbolId): usize {
        if (is_sym) {
            const s_idx = usize(sym_id);
            if (s_idx < _.places_of_symbols.items.len) {
                const place = _.places_of_symbols.items[s_idx];
                if (place != INDEX_NONE && usize(place) < bindings.len) return usize(place);
            }
        }
        return find_binding_index(bindings, binding_key);
    }
}

fn find_binding_index(bindings: auto, binding_key: BindingRefKey): usize {
    let low: usize = 0;
    let high: usize = bindings.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = bindings[mid].binding_key();
        if (cur == binding_key) return mid;
        if (cur < binding_key) low = mid + 1 else high = mid;
    }
    unreachable;
}

fn u64_less_than(ctx: void, a: u64, b: u64): bool { * = ctx; return a < b; }

fn sort_and_dedup_u64(list: *std.array_list.Managed(u64)) {
    if (list.items.len <= 1) return;
    const empty_ctx: void = undefined;
    std.mem.sort(u64, list.items, empty_ctx, u64_less_than);
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < list.items.len) : (read_idx += 1) {
        if (list.items[read_idx] != list.items[write_idx - 1]) {
            list.items[write_idx] = list.items[read_idx];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

fn binary_search_u64(list: []const u64, target: u64): bool {
    let low: usize = 0;
    let high: usize = list.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (list[mid] == target) return true;
        if (list[mid] < target) low = mid + 1 else high = mid;
    }
    return false;
}

fn binary_search_env(list: []const OwnedEnvironment, target: OwnedEnvironment): bool {
    let low: usize = 0;
    let high: usize = list.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cmp = list[mid].compare(target);
        if (cmp == 0) return true;
        if (cmp < 0) low = mid + 1 else high = mid;
    }
    return false;
}

fn insert_sorted_int(comptime T: type, list: *std.array_list.Managed(T), item: T): bool! {
    if (list.items.len == 0 || list.items[list.items.len - 1] < item) {
        list.append(item)?;
        return true;
    }
    let low: usize = 0;
    let high: usize = list.items.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        if (list.items[mid] == item) return false;
        if (list.items[mid] < item) low = mid + 1 else high = mid;
    }
    list.insert(low, item)?;
    return true;
}

fn insert_sorted_env(list: *std.array_list.Managed(OwnedEnvironment), item: OwnedEnvironment): bool! {
    if (list.items.len == 0 || list.items[list.items.len - 1].compare(item) < 0) {
        list.append(item)?;
        return true;
    }
    let low: usize = 0;
    let high: usize = list.items.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cmp = list.items[mid].compare(item);
        if (cmp == 0) return false;
        if (cmp < 0) low = mid + 1 else high = mid;
    }
    list.insert(low, item)?;
    return true;
}

pub fn compute_captures(allocator: std.mem.Allocator, input: auto, plan_out: auto)! {
    const count = input.functions.len;
    let suppliers = std.array_list.Managed(std.array_list.Managed(WalkedFunctionId)).init(allocator);
    defer {
        for (*s of suppliers.items) { s.deinit(); }
        suppliers.deinit();
    }
    suppliers.ensureTotalCapacity(count)?;
    for (function of input.functions) {
        let creators = std.array_list.Managed(WalkedFunctionId).init(allocator);
        errdefer creators.deinit();
        if (creator := function.creator) creators.append(creator)?;
        suppliers.appendAssumeCapacity(move creators);
    }
    for (ref_entry of input.references) {
        * = insert_sorted_int(WalkedFunctionId, *suppliers.items[usize(ref_entry.function)], ref_entry.user)?;
    }

    let is_called_by_name = std.array_list.Managed(bool).init(allocator);
    defer is_called_by_name.deinit();
    is_called_by_name.appendNTimes(false, count)?;
    for (ref_entry of input.references) {
        const fn_idx = usize(ref_entry.function);
        is_called_by_name.items[fn_idx] = input.functions[fn_idx].hoisted_to != null;
    }

    let listed = ListedBindings.init(allocator, input.bindings)?;
    let empty_fields: [0]BindingRefKey = undefined;
    plan_captures(allocator, input, listed, suppliers.items, is_called_by_name.items, empty_fields[0..0], plan_out)?;

    let read_in_scopes_opt = find_bindings_read_in_held_scopes(allocator, input, listed, plan_out)?;
    if (read_in_scopes_opt != null) {
        let read_in_scopes = move read_in_scopes_opt.?;
        defer read_in_scopes.deinit();
        plan_out.clear_for_replan();
        plan_captures(allocator, input, listed, suppliers.items, is_called_by_name.items, read_in_scopes.items, plan_out)?;
    }
}

fn find_bindings_read_in_held_scopes(allocator: std.mem.Allocator, input: auto, listed: ListedBindings, plan: auto): (std.array_list.Managed(BindingRefKey)?)! {
    let copies_field = false;
    let sibling_functions = std.array_list.Managed(BindingRefKey).init(allocator);
    errdefer sibling_functions.deinit();
    let copied_beside_scope = std.array_list.Managed(BindingRefKey).init(allocator);
    defer copied_beside_scope.deinit();

    let fn_idx: usize = 0;
    while (fn_idx < input.functions.len) : (fn_idx += 1) {
        const function = input.functions[fn_idx];
        if (function.made == .Never) continue;
        const list = plan.captures_of(fn_idx);
        let num_scopes: usize = 0;
        while (num_scopes < list.len && list[num_scopes].is_environment()) { num_scopes += 1; }
        if (num_scopes == 0) continue;
        const scopes = list[0..num_scopes];
        for (capture of list[num_scopes..]) {
            if (!capture.is_value()) continue;
            const binding_key = capture.binding_key();
            const cap_idx = listed.find_index(input.bindings, binding_key, capture.is_symbol(), capture.symbol_id());
            const captured = input.bindings[cap_idx];
            if (!contains_env_capture(scopes, captured.scope)) continue;
            if (binary_search_u64(plan.fields_slice(), binding_key)) {
                copies_field = true;
            } else if (captured.is_hoisted_function_init()) {
                sibling_functions.append(binding_key)?;
            } else if (function.is_laid_in_literal && scopes.len == 1) {
                copied_beside_scope.append(binding_key)?;
            }
        }
    }

    if (copied_beside_scope.items.len > 0) {
        sort_and_dedup_u64(*copied_beside_scope);
        let copied_alone = std.array_list.Managed(BindingRefKey).init(allocator);
        defer copied_alone.deinit();
        let i: usize = 0;
        while (i < input.functions.len) : (i += 1) {
            const list = plan.captures_of(i);
            for (capture of list) {
                if (!capture.is_value()) continue;
                const binding_key = capture.binding_key();
                if (!binary_search_u64(copied_beside_scope.items, binding_key)) continue;
                const cap_idx = listed.find_index(input.bindings, binding_key, capture.is_symbol(), capture.symbol_id());
                if (!contains_env_capture(list, input.bindings[cap_idx].scope)) {
                    copied_alone.append(binding_key)?;
                }
            }
        }
        for (binding_key of copied_beside_scope.items) {
            let is_alone = false;
            for (alone of copied_alone.items) {
                if (alone == binding_key) { is_alone = true; break; }
            }
            if (!is_alone) sibling_functions.append(binding_key)?;
        }
    }

    if (!copies_field && sibling_functions.items.len == 0) {
        sibling_functions.deinit();
        return null;
    }
    sibling_functions.appendSlice(plan.fields_slice())?;
    sort_and_dedup_u64(*sibling_functions);
    return sibling_functions;
}

fn contains_env_capture(captures: auto, scope: ScopeId): bool {
    for (cap of captures) {
        if (cap.is_environment() && cap.env_scope() == scope) return true;
    }
    return false;
}

fn is_copied_capture(captures: auto, binding_key: BindingRefKey): bool {
    for (cap of captures) {
        if (cap.is_value() && cap.binding_key() == binding_key) return true;
    }
    return false;
}

fn plan_captures(allocator: std.mem.Allocator, input: auto, listed: ListedBindings, suppliers: []const std.array_list.Managed(WalkedFunctionId), is_called_by_name: []const bool, fields_of_scopes: []const BindingRefKey, plan_out: auto)! {
    const count = input.functions.len;
    let needs = std.array_list.Managed(Needs).init(allocator);
    defer {
        for (*n of needs.items) { n.~init(); }
        needs.deinit();
    }
    needs.ensureTotalCapacity(count)?;
    let idx: usize = 0;
    while (idx < count) : (idx += 1) { needs.appendAssumeCapacity(Needs.init(allocator)); }

    for (use_entry of input.uses) {
        const b_key = use_entry.binding_key();
        const cap_idx = listed.find_index(input.bindings, b_key, use_entry.is_symbol(), use_entry.symbol_id());
        if (input.bindings[cap_idx].owner != use_entry.user) {
            * = insert_sorted_int(BindingRefKey, *needs.items[usize(use_entry.user)].bindings, b_key)?;
        }
    }

    let queue = std.array_list.Managed(WalkedFunctionId).init(allocator);
    defer queue.deinit();
    let is_queued = std.array_list.Managed(bool).init(allocator);
    defer is_queued.deinit();
    queue.ensureTotalCapacity(count)?;
    is_queued.appendNTimes(true, count)?;
    idx = 0;
    while (idx < count) : (idx += 1) { queue.appendAssumeCapacity(u32(idx)); }

    while (queue.items.len > 0) {
        const function = queue.pop().?;
        const fn_idx = usize(function);
        is_queued.items[fn_idx] = false;
        const own_needs = &needs.items[fn_idx];
        if (own_needs.standing.kind == StandingKind.Settled) continue;
        if (own_needs.bindings.items.len == 0 && own_needs.environments.items.len == 0 && input.entry_captures.len == 0) continue;

        list_captures(allocator, input, listed, function, own_needs.*, fields_of_scopes, plan_out)?;
        const limit = if (is_called_by_name[fn_idx]) @min(input.max_captures, MOST_CAPTURES_HANDED_OVER_AT_A_CALL) else input.max_captures;
        if (own_needs.standing.kind == StandingKind.WithinLimit && plan_out.captures_of(fn_idx).len > limit) {
            own_needs.standing.kind = StandingKind.OverLimit;
            list_captures(allocator, input, listed, function, own_needs.*, fields_of_scopes, plan_out)?;
        }

        let supplied = collect_supplied_captures(allocator, input, listed, own_needs.*, plan_out.captures_of(fn_idx))?;
        if (own_needs.standing.kind == StandingKind.OverLimit) {
            own_needs.standing.kind = StandingKind.Settled;
            own_needs.standing.scopes_supplied.clearRetainingCapacity();
            own_needs.standing.scopes_supplied.appendSlice(supplied.environments.items)?;
        }

        for (supplier of suppliers[fn_idx].items) {
            const s_idx = usize(supplier);
            if (add_supplier_needs(input, listed, *needs.items[s_idx], supplier, supplied)? && !is_queued.items[s_idx]) {
                is_queued.items[s_idx] = true;
                queue.append(supplier)?;
            }
        }
    }

    let fields = std.array_list.Managed(BindingRefKey).init(allocator);
    defer fields.deinit();
    idx = 0;
    while (idx < count) : (idx += 1) {
        const list = plan_out.captures_of(idx);
        for (binding_key of needs.items[idx].bindings.items) {
            if (!is_copied_capture(list, binding_key)) fields.append(binding_key)?;
        }
    }
    sort_and_dedup_u64(*fields);
    plan_out.set_fields(fields.items);
}

pub fn is_initialized_before(functions: auto, binding: auto, function: WalkedFunctionId, time: u32): bool {
    const init_opt = binding.initialization;
    if (init_opt == null) return false;
    const init_info = init_opt.?;
    if (time <= init_info.time) return false;

    let below_owner = function;
    while (creator := functions[usize(below_owner)].creator) {
        if (creator == binding.owner) break;
        below_owner = creator;
    }
    const started = functions[usize(below_owner)];
    if (started.made.is_late() && started.creator != null && started.creator.? == binding.owner) {
        return init_info.precedes_hoisted_functions || started.created_at > init_info.time;
    }

    let current = function;
    while (current != binding.owner) {
        const walked = functions[usize(current)];
        if (walked.created_at <= init_info.time) return false;
        const is_hoisted_in_owner = walked.hoisted_to != null && walked.creator != null && walked.creator.? == binding.owner;
        if (is_hoisted_in_owner && !init_info.precedes_hoisted_functions) return false;
        if (creator := walked.creator) { current = creator; } else { return false; }
    }
    return true;
}

fn list_captures(allocator: std.mem.Allocator, input: auto, listed: ListedBindings, function: WalkedFunctionId, needs: Needs, fields_of_scopes: []const BindingRefKey, plan_out: auto)! {
    const fn_idx = usize(function);
    plan_out.clear_captures_of(fn_idx);
    for (env of needs.environments.items) { plan_out.push_env_capture(fn_idx, env.scope); }
    let copied = std.array_list.Managed(CopiedEntry).init(allocator);
    defer copied.deinit();
    for (binding_key of needs.bindings.items) {
        const cap_idx = listed.find_index(input.bindings, binding_key, input.is_symbol_key(binding_key), input.symbol_id_of_key(binding_key));
        const captured = input.bindings[cap_idx];
        const is_copied = needs.standing.kind == StandingKind.WithinLimit
            && captured.is_immutable
            && is_initialized_before(input.functions, captured, function, U32_MAX);
        if (is_copied) {
            copied.append(CopiedEntry{ binding: binding_key, scope: captured.scope })?;
        } else {
            plan_out.push_env_capture(fn_idx, captured.scope);
        }
    }

    const is_made_as_closure = input.functions[fn_idx].made != .Never;
    const number_of_scopes = plan_out.captures_of(fn_idx).len;
    for (entry of copied.items) {
        const is_read_in_scope = is_made_as_closure
            && fields_of_scopes.len > 0
            && binary_search_u64(fields_of_scopes, entry.binding)
            && contains_env_capture(plan_out.captures_of(fn_idx)[0..number_of_scopes], entry.scope);
        if (!is_read_in_scope) plan_out.push_value_capture(fn_idx, entry.binding);
    }

    const entries = input.entry_captures;
    if (entries.len > 0) {
        let first: usize = 0;
        while (first < entries.len && entries[first].function < function) : (first += 1) {}
        while (first < entries.len && entries[first].function == function) : (first += 1) {
            plan_out.push_value_capture(fn_idx, entries[first].binding_key);
        }
    }
    plan_out.sort_and_dedup_captures_of(fn_idx);
}

fn collect_supplied_captures(allocator: std.mem.Allocator, input: auto, listed: ListedBindings, needs: Needs, captures: auto): SuppliedCaptures! {
    let supplied = SuppliedCaptures.init(allocator);
    errdefer supplied.~init();
    for (env of needs.environments.items) { supplied.environments.append(env)?; }
    for (binding_key of needs.bindings.items) {
        const cap_idx = listed.find_index(input.bindings, binding_key, input.is_symbol_key(binding_key), input.symbol_id_of_key(binding_key));
        const captured = input.bindings[cap_idx];
        if (is_copied_capture(captures, binding_key)) {
            supplied.values.append(SuppliedValue{ binding: binding_key, owner: captured.owner })?;
        } else {
            * = insert_sorted_env(*supplied.environments, OwnedEnvironment{ scope: captured.scope, owner: captured.owner })?;
        }
    }
    return supplied;
}

fn add_supplier_needs(input: auto, listed: ListedBindings, needs: *Needs, supplier: WalkedFunctionId, supplied: SuppliedCaptures): bool! {
    let has_grown = false;
    for (val of supplied.values.items) {
        if (val.owner != supplier && insert_sorted_int(BindingRefKey, *needs.bindings, val.binding)?) {
            has_grown = true;
            const cap_idx = listed.find_index(input.bindings, val.binding, input.is_symbol_key(val.binding), input.symbol_id_of_key(val.binding));
            needs.standing.unsettle_unless_supplied(OwnedEnvironment{ scope: input.bindings[cap_idx].scope, owner: val.owner });
        }
    }
    for (env of supplied.environments.items) {
        if (env.owner != supplier && insert_sorted_env(*needs.environments, env)?) {
            has_grown = true;
            needs.standing.unsettle_unless_supplied(env);
        }
    }
    return has_grown;
}
