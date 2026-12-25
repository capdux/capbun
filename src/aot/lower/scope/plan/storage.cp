// Source: bun-v1.5.0 src/aot/lower/scope/plan/storage.rs | Eco: decouple

import ir_keys from "../../ir/keys.cp";

pub const VariableKey = ir_keys.VariableKey;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const FnId = u32;

pub struct InitialFunction { symbol: SymbolId, function: FnId }
pub struct ScopeFieldEntry { scope: ScopeId, binding: u64 }

pub fn place_bindings(allocator: std.mem.Allocator, context: auto, forms: auto, sharing: auto, captures: auto): @TypeOf(context.empty_placements()) {
    let fields_of_others = std.array_list.Managed(u64).init(allocator);
    defer fields_of_others.deinit();
    for (b of captures.fields) fields_of_others.append(b.encode()) catch unreachable;
    for (b of sharing.fields_for_eval) fields_of_others.append(b.encode()) catch unreachable;
    sort_unique_u64(*fields_of_others);

    let fields = std.array_list.Managed(ScopeFieldEntry).init(allocator);
    for (b of captures.fields) fields.append(ScopeFieldEntry{ scope: context.storage_scope(b), binding: b.encode() }) catch unreachable;
    for (b of sharing.fields_for_eval) fields.append(ScopeFieldEntry{ scope: context.storage_scope(b), binding: b.encode() }) catch unreachable;
    for (b of sharing.fields_for_handlers) if (!sharing.has_variable(b)) fields.append(ScopeFieldEntry{ scope: context.storage_scope(b), binding: b.encode() }) catch unreachable;
    sort_unique_fields(*fields);

    const initial_functions = find_initial_functions(allocator, context, sharing.variables, captures);
    let made_ahead = std.array_list.Managed(SymbolId).init(allocator);
    defer made_ahead.deinit();
    if (context.input.modules.makes_scope_ahead(context.input.file)) {
        for (hoisted of context.walk.hoisted_functions) if (hoisted.scope == context.file_scope) made_ahead.append(hoisted.symbol) catch unreachable;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SymbolId, made_ahead.items, empty_ctx, compare_u32);

    let symbols = std.array_list.Managed(@TypeOf(context.local_placement())).init(allocator);
    let sym_idx: u32 = 0;
    for (form of forms) {
        const p = if (form == .Stored) place_single(context, sharing, fields_of_others.items, fields.items, initial_functions.items, made_ahead.items, context.symbol_ref(sym_idx)) else context.local_placement();
        symbols.append(p) catch unreachable;
        sym_idx += 1;
    }

    let slots = std.array_list.Managed(@TypeOf(context.make_slot_placement(0, 0, context.local_placement()))).init(allocator);
    for (cap of sharing.captured) switch (cap.binding) {
        .Symbol => {}
        .Slot s => slots.append(context.make_slot_placement(s.scope, s.slot, place_single(context, sharing, fields_of_others.items, fields.items, initial_functions.items, made_ahead.items, cap.binding))) catch unreachable,
    }
    for (v of sharing.variables) switch (v.binding) {
        .Symbol => {}
        .Slot s => slots.append(context.make_slot_placement(s.scope, s.slot, place_single(context, sharing, fields_of_others.items, fields.items, initial_functions.items, made_ahead.items, v.binding))) catch unreachable,
    }
    context.sort_slot_placements(slots.items);
    return context.make_placements(symbols, slots, fields, initial_functions);
}

fn place_single(context: auto, sharing: auto, fields_of_others: []const u64, fields: []const ScopeFieldEntry, initial_functions: []const InitialFunction, made_ahead: []const SymbolId, binding: auto): @TypeOf(context.local_placement()) {
    const scope = context.storage_scope(binding);
    const key_enc = binding.encode();
    let storage = context.local_storage();
    let placed = false;
    if (context.instances != null) {
        if (field := sharing.find_instance_field(binding)) { storage = context.instance_storage(field); placed = true; }
    }
    if (!placed) {
        if (vkey := sharing.find_variable(binding)) storage = context.variable_storage(vkey)
        else if (pos := find_field_position(fields, scope, key_enc)) storage = context.field_storage(scope, @as(u32, @intCast(pos - first_of_scope(fields, scope))));
    }
    const starts_as_function = switch (binding) { .Symbol sym => has_initial_fn(initial_functions, sym), .Slot => false };
    const is_made_ahead = binding.is_listed_in(made_ahead);
    const immutable = context.is_immutable(binding);
    const has_local = switch (storage) {
        .Local => true,
        .Field => if (!contains_u64(fields_of_others, key_enc)) true else (immutable && !starts_as_function && !is_made_ahead),
        .Variable, .Instance => immutable && !starts_as_function && !is_made_ahead,
    };
    return context.make_placement(storage, has_local, immutable, sharing.is_shared(binding));
}

pub fn find_initial_functions(allocator: std.mem.Allocator, context: auto, variables: auto, captures: auto): std.array_list.Managed(InitialFunction) {
    let functions = std.array_list.Managed(InitialFunction).init(allocator);
    if (context.input.modules.may_be_reevaluated(context.input.file)) return functions;
    for (entry of context.walk.hoisted_functions) {
        const walked = context.walk.function_of_fn[entry.function];
        if (context.is_top_of_module_body(entry.scope) && context.input.bound.binding_kind(entry.symbol) != .Parameter && context.has_symbol_variable(variables, entry.symbol)) {
            if (w := walked) if (captures.captures[w.index()].len == 0) functions.append(InitialFunction{ symbol: entry.symbol, function: entry.function }) catch unreachable;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(InitialFunction, functions.items, empty_ctx, compare_initial_fn);
    return functions;
}

fn compare_u32(_: void, a: u32, b: u32): bool { return a < b; }
fn compare_u64(_: void, a: u64, b: u64): bool { return a < b; }
fn compare_initial_fn(_: void, a: InitialFunction, b: InitialFunction): bool { return a.symbol < b.symbol; }
fn compare_field(_: void, a: ScopeFieldEntry, b: ScopeFieldEntry): bool { return if (a.scope != b.scope) a.scope < b.scope else a.binding < b.binding; }

fn sort_unique_u64(list: *std.array_list.Managed(u64)) {
    const empty_ctx: void = undefined;
    std.mem.sort(u64, list.items, empty_ctx, compare_u64);
    if (list.items.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) if (list.items[r] != list.items[w - 1]) { list.items[w] = list.items[r]; w += 1; }
    list.shrinkRetainingCapacity(w);
}

fn sort_unique_fields(list: *std.array_list.Managed(ScopeFieldEntry)) {
    const empty_ctx: void = undefined;
    std.mem.sort(ScopeFieldEntry, list.items, empty_ctx, compare_field);
    if (list.items.len <= 1) return;
    let w: usize = 1; let r: usize = 1;
    while (r < list.items.len) : (r += 1) if (list.items[r].scope != list.items[w - 1].scope || list.items[r].binding != list.items[w - 1].binding) { list.items[w] = list.items[r]; w += 1; }
    list.shrinkRetainingCapacity(w);
}

fn contains_u64(sorted: []const u64, target: u64): bool {
    let lo: usize = 0; let hi: usize = sorted.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (sorted[mid] == target) return true; if (sorted[mid] < target) lo = mid + 1 else hi = mid; }
    return false;
}
fn find_field_position(sorted: []const ScopeFieldEntry, scope: ScopeId, binding: u64): usize? {
    let lo: usize = 0; let hi: usize = sorted.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (sorted[mid].scope == scope && sorted[mid].binding == binding) return mid; if (sorted[mid].scope < scope || (sorted[mid].scope == scope && sorted[mid].binding < binding)) lo = mid + 1 else hi = mid; }
    return null;
}
fn first_of_scope(sorted: []const ScopeFieldEntry, scope: ScopeId): usize {
    let lo: usize = 0; let hi: usize = sorted.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (sorted[mid].scope < scope) lo = mid + 1 else hi = mid; }
    return lo;
}
fn has_initial_fn(sorted: []const InitialFunction, symbol: SymbolId): bool {
    for (entry of sorted) if (entry.symbol == symbol) return true;
    return false;
}
