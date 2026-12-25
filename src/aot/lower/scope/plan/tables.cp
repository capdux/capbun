// Source: bun-v1.5.0 src/aot/lower/scope/plan/tables.rs | Eco: decouple

import ir_keys from "../../../ir/keys.cp";
import ir_generated from "../../../ir/generated.cp";

pub const FunctionKey = ir_keys.FunctionKey;
pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FnId = u32;
pub const MemberId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;
pub const WalkedFunctionId = u32;
pub const INDEX_NONE: u32 = 0xFFFF_FFFF;

pub struct ScopedBindingEntry { scope_idx: usize, binding_key: u64 }
pub struct HoistedEntry { scope: ScopeId, symbol: SymbolId, function: FnId }
pub struct HolderEntry { key: FunctionKey, symbol: SymbolId }
pub struct FieldInitializerEntry { member: MemberId, initializer: FunctionKey }

pub struct FunctionSummaryEntry {
    key: FunctionKey,
    entry_flags: u32,
    undeclared_parameters: u32,
    captures_start: u32,
    captures_end: u32,
}

pub struct ScopeTree {
    entered: std.array_list.Managed(u32),
    left: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator, scopes: auto): ScopeTree! {
        const count = scopes.len;
        let sizes = std.array_list.Managed(u32).init(allocator);
        defer sizes.deinit();
        sizes.appendNTimes(1, count)?;
        let rev = count;
        while (rev > 0) {
            rev -= 1;
            if (around := scopes[rev].parent.some()) {
                sizes.items[usize(around)] += sizes.items[rev];
            }
        }
        let entered = std.array_list.Managed(u32).init(allocator);
        errdefer entered.deinit();
        let left = std.array_list.Managed(u32).init(allocator);
        errdefer left.deinit();
        let next_inside = std.array_list.Managed(u32).init(allocator);
        defer next_inside.deinit();
        entered.appendNTimes(0, count)?;
        left.appendNTimes(0, count)?;
        next_inside.appendNTimes(0, count)?;

        let next_outermost: u32 = 0;
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            if (around := scopes[idx].parent.some()) {
                const around_idx = usize(around);
                entered.items[idx] = next_inside.items[around_idx];
                next_inside.items[around_idx] += sizes.items[idx];
            } else {
                entered.items[idx] = next_outermost;
                next_outermost += sizes.items[idx];
            }
            next_inside.items[idx] = entered.items[idx] + 1;
            left.items[idx] = entered.items[idx] + sizes.items[idx];
        }
        return ScopeTree{ entered: entered, left: left };
    }

    ~init() {
        _.entered.deinit();
        _.left.deinit();
    }

    fn encloses(outer: ScopeId, inner: ScopeId, is_some_outer: bool, is_some_inner: bool): bool {
        if (!is_some_outer || !is_some_inner) return false;
        const inner_entered = _.entered.items[usize(inner)];
        return inner_entered >= _.entered.items[usize(outer)] && inner_entered < _.left.items[usize(outer)];
    }
}

fn holder_less_than(ctx: void, a: HolderEntry, b: HolderEntry): bool {
    * = ctx;
    const cmp = a.key.compare(b.key);
    return if (cmp != 0) cmp < 0 else a.symbol < b.symbol;
}

fn summary_less_than(ctx: void, a: FunctionSummaryEntry, b: FunctionSummaryEntry): bool {
    * = ctx;
    return a.key.compare(b.key) < 0;
}

fn u64_less_than(ctx: void, a: u64, b: u64): bool { * = ctx; return a < b; }

fn sort_unique_u64(list: *std.array_list.Managed(u64)) {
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

fn sort_indices_by_stmt(indices: []usize, entries: auto) {
    let i: usize = 1;
    while (i < indices.len) : (i += 1) {
        const key_idx = indices[i];
        const key_stmt = entries[key_idx].statement;
        let j = i;
        while (j > 0 && entries[indices[j - 1]].statement > key_stmt) {
            indices[j] = indices[j - 1];
            j -= 1;
        }
        indices[j] = key_idx;
    }
}

pub fn build_analysis(allocator: std.mem.Allocator, context: auto, parts: auto, analysis_mod: auto)! {
    const walk = context.walk;
    let summaries = std.array_list.Managed(FunctionSummaryEntry).init(allocator);
    defer summaries.deinit();
    let captures = std.array_list.Managed(u64).init(allocator);
    defer captures.deinit();
    compute_function_summaries(allocator, context, parts, *summaries, *captures)?;

    let source_indexes = index_source_functions(allocator, context, summaries.items)?;
    defer source_indexes.deinit();

    let bindings = std.array_list.Managed(ScopedBindingEntry).init(allocator);
    defer bindings.deinit();
    let sym_idx: u32 = 0;
    for (form of parts.forms.items) {
        if (form == .Stored) {
            bindings.append(ScopedBindingEntry{
                scope_idx: usize(context.declaring_scope(sym_idx)),
                binding_key: context.encode_symbol_binding(sym_idx),
            })?;
        }
        sym_idx += 1;
    }
    for (slot_entry of parts.placements.slots.items) {
        bindings.append(ScopedBindingEntry{
            scope_idx: usize(slot_entry.scope),
            binding_key: context.encode_slot_binding(slot_entry.scope, slot_entry.slot),
        })?;
    }

    let switch_scopes = std.array_list.Managed(ScopeId).init(allocator);
    defer switch_scopes.deinit();
    let scope_idx: u32 = 0;
    for (is_sw of walk.is_switch_scope.items) {
        if (is_sw) switch_scopes.append(scope_idx)?;
        scope_idx += 1;
    }

    let initialized_holders = std.array_list.Managed(HolderEntry).init(allocator);
    defer initialized_holders.deinit();
    for (holder of parts.initialized_holders.items) {
        initialized_holders.append(HolderEntry{
            key: walk.functions.items[usize(holder.function)].key,
            symbol: holder.symbol,
        })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(HolderEntry, initialized_holders.items, empty_ctx, holder_less_than);

    let is_made_at_first_read = std.array_list.Managed(bool).init(allocator);
    defer is_made_at_first_read.deinit();
    if (walk.made_at_first_read.items.len > 0) {
        is_made_at_first_read.appendNTimes(false, parts.forms.items.len)?;
        for (entry of walk.made_at_first_read.items) {
            is_made_at_first_read.items[usize(entry.symbol)] = true;
        }
    }

    let symbols_declared_at_module_level = std.array_list.Managed(SymbolId).init(allocator);
    defer symbols_declared_at_module_level.deinit();
    let bindings_in_front = std.array_list.Managed(u32).init(allocator);
    defer bindings_in_front.deinit();
    bindings_in_front.appendNTimes(0, context.input.bound.scopes.len + 1)?;
    let sym: u32 = 0;
    const sym_count = u32(parts.forms.items.len);
    while (sym < sym_count) : (sym += 1) {
        const sc = usize(context.declaring_scope(sym));
        bindings_in_front.items[sc + 1] += 1;
        if (context.is_module_level_scope.items[sc]) {
            symbols_declared_at_module_level.append(sym)?;
        }
    }
    let in_front: u32 = 0;
    for (*declared of bindings_in_front.items) {
        in_front += declared.*;
        declared.* = in_front;
        in_front += 2;
    }

    let field_initializers = find_field_initializers(allocator, context)?;
    defer field_initializers.deinit();

    analysis_mod.assemble_scope_analysis(
        context, parts, bindings.items, switch_scopes.items, summaries.items, source_indexes.items,
        captures.items, initialized_holders.items, is_made_at_first_read.items,
        symbols_declared_at_module_level.items, bindings_in_front.items, field_initializers.items,
    );
}

pub fn has_slot(placements: auto, scope: ScopeId, slot: auto): bool {
    return placements.find_slot(scope, slot) != null;
}

pub fn has_local(forms: auto, placements: auto, binding: auto): bool {
    return switch (binding) {
        .Symbol symbol => forms[usize(symbol)] == .Stored && placements.symbols[usize(symbol)].has_local,
        .Slot s => if (p := placements.find_slot(s.scope, s.slot)) p.has_local else false,
    };
}

pub fn list_stores_under_handlers(
    allocator: std.mem.Allocator,
    context: auto,
    parts: auto,
    out_statements: *std.array_list.Managed(StmtId),
    out_stored: *std.array_list.Managed(ScopedBindingEntry),
)! {
    const walked_tries = context.walk.tries.items;
    let tries = std.array_list.Managed(usize).init(allocator);
    defer tries.deinit();
    let idx: usize = 0;
    while (idx < walked_tries.len) : (idx += 1) { tries.append(idx)?; }
    sort_indices_by_stmt(tries.items, walked_tries);

    let pos: usize = 0;
    for (try_idx of tries.items) {
        out_statements.append(walked_tries[try_idx].statement)?;
        for (binding of parts.stored_under_handlers.items[try_idx].items) {
            switch (binding) {
                .Symbol symbol => {
                    const is_field = parts.placements.symbols.items[usize(symbol)].storage.is_field();
                    if (is_field && has_local(parts.forms.items, parts.placements, binding)) {
                        out_stored.append(ScopedBindingEntry{ scope_idx: pos, binding_key: context.encode_binding_ref(binding) })?;
                    }
                }
                else => {}
            }
        }
        pos += 1;
    }
}

pub fn compute_loop_stores(
    allocator: std.mem.Allocator,
    context: auto,
    forms: auto,
    placements: auto,
    out_statements: *std.array_list.Managed(StmtId),
    out_stored: *std.array_list.Managed(ScopedBindingEntry),
)! {
    const walked_loops = context.walk.loops.items;
    let tree_opt: ScopeTree? = null;
    defer { if (tree_opt != null) tree_opt.?.~init(); }

    let carried = std.array_list.Managed(std.array_list.Managed(u64)).init(allocator);
    defer {
        for (*bucket of carried.items) { bucket.deinit(); }
        carried.deinit();
    }
    let idx: usize = 0;
    while (idx < walked_loops.len) : (idx += 1) {
        carried.append(std.array_list.Managed(u64).init(allocator))?;
    }

    let rev = walked_loops.len;
    while (rev > 0) {
        rev -= 1;
        const walked = walked_loops[rev];
        let bindings = std.array_list.Managed(u64).init(allocator);
        defer bindings.deinit();
        bindings.appendSlice(carried.items[rev].items)?;
        carried.items[rev].clearRetainingCapacity();
        for (b of walked.stored.items) { bindings.append(context.encode_binding_ref(b))?; }
        sort_unique_u64(*bindings);

        let filtered = std.array_list.Managed(u64).init(allocator);
        errdefer filtered.deinit();
        for (encoded of bindings.items) {
            const binding = context.decode_binding_ref(encoded);
            if (!has_local(forms, placements, binding)) continue;
            const owner_opt = context.owner_of(binding);
            if (owner_opt == null || owner_opt.? != walked.function) continue;
            if (tree_opt == null) {
                tree_opt = ScopeTree.init(allocator, context.input.bound.scopes)?;
            }
            const b_scope = context.scope_of(binding);
            if (tree_opt.?.encloses(b_scope, walked.boundary, context.input.bound.is_some_scope(b_scope), context.input.bound.is_some_scope(walked.boundary))) {
                filtered.append(encoded)?;
            }
        }
        if (around := walked.parent) {
            carried.items[usize(around)].appendSlice(filtered.items)?;
        }
        carried.items[rev].deinit();
        carried.items[rev] = move filtered;
    }

    let loops = std.array_list.Managed(usize).init(allocator);
    defer loops.deinit();
    idx = 0;
    while (idx < walked_loops.len) : (idx += 1) { loops.append(idx)?; }
    sort_indices_by_stmt(loops.items, walked_loops);

    let pos: usize = 0;
    for (loop_idx of loops.items) {
        out_statements.append(walked_loops[loop_idx].statement)?;
        for (encoded of carried.items[loop_idx].items) {
            out_stored.append(ScopedBindingEntry{ scope_idx: pos, binding_key: encoded })?;
        }
        pos += 1;
    }
}

fn compute_function_summaries(
    allocator: std.mem.Allocator,
    context: auto,
    parts: auto,
    summaries: *std.array_list.Managed(FunctionSummaryEntry),
    captures: *std.array_list.Managed(u64),
)! {
    const functions = context.walk.functions.items;
    let flags_of_fields = std.array_list.Managed(u32).init(allocator);
    defer flags_of_fields.deinit();
    flags_of_fields.appendNTimes(0, functions.len)?;
    for (entry of context.walk.function_of_field.items) {
        flags_of_fields.items[usize(entry.function)] |=
            compute_arguments_entry_flags(parts, context.field_code_unit(entry.member));
    }

    let idx: usize = 0;
    while (idx < functions.len) : (idx += 1) {
        const func_entry = functions[idx];
        const start = u32(captures.items.len);
        for (cap of parts.captures.captures.items[idx].items) {
            captures.append(cap.encode())?;
        }
        const base_flags = compute_entry_flags(context, func_entry.key, parts);
        const field_flags = compute_field_arguments_flags(context, func_entry.key, flags_of_fields.items[idx]);
        summaries.append(FunctionSummaryEntry{
            key: func_entry.key,
            entry_flags: base_flags | field_flags,
            undeclared_parameters: count_undeclared_parameters(context, func_entry.key),
            captures_start: start,
            captures_end: u32(captures.items.len),
        })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(FunctionSummaryEntry, summaries.items, empty_ctx, summary_less_than);
}

fn index_source_functions(allocator: std.mem.Allocator, context: auto, summaries: []const FunctionSummaryEntry): std.array_list.Managed(u32)! {
    let indexes = std.array_list.Managed(u32).init(allocator);
    errdefer indexes.deinit();
    indexes.appendNTimes(INDEX_NONE, context.input.hir.fns.len)?;
    let idx: u32 = 0;
    for (summary of summaries) {
        if (source := summary.key.as_source()) {
            if (source.file == context.input.file) indexes.items[usize(source.function)] = idx;
        }
        idx += 1;
    }
    return indexes;
}

fn count_undeclared_parameters(context: auto, key: FunctionKey): u32 {
    const source_opt = key.as_source();
    if (source_opt == null) return 0;
    const function = source_opt.?.function;
    if (has_rest_parameter(context, function)) return 0;
    const walked_opt = context.walk.function_of_fn.items[usize(function)];
    if (walked_opt == null) return 0;
    const walked = walked_opt.?;
    const reads = context.walk.argument_reads.items;
    let idx: usize = 0;
    while (idx < reads.len && reads[idx].function < walked) : (idx += 1) {}
    let max_pos: u32 = 0;
    while (idx < reads.len && reads[idx].function == walked) : (idx += 1) {
        switch (reads[idx].read) {
            .At position => { if (position + 1 > max_pos) max_pos = position + 1; }
            .Count => {}
        }
    }
    const declared = context.input.hir.fnAt(function).params.len;
    return if (max_pos > declared) max_pos - declared else 0;
}

fn has_rest_parameter(context: auto, function: FnId): bool {
    const hir = context.input.hir;
    if (last := hir.fnAt(function).params.last()) return hir.paramAt(last).flags.is_rest();
    return false;
}

fn compute_entry_flags(context: auto, key: FunctionKey, parts: auto): u32 {
    return switch (key) {
        .ModuleBody => blk: {
            let flags = compute_arguments_entry_flags(parts, context.file_code_unit());
            if (has_slot(parts.placements, context.file_scope, context.slot_this()) && context.walk.wrapper.has_parameters()) {
                flags |= FunctionFlags.HAS_THIS;
            }
            if (has_slot(parts.placements, context.file_scope, context.slot_callee())) {
                flags |= FunctionFlags.TAKES_CALLEE;
            }
            break :blk flags;
        },
        .WrappedModuleBody, .FacadeBody, .CheckBody, .Instantiation, .Signature, .ClassSignature => unreachable,
        .Source source => compute_source_entry_flags(context, source.function, parts),
        .ImplicitConstructor => FunctionFlags.HAS_NEW_TARGET,
        else => FunctionFlags.HAS_THIS,
    };
}

fn compute_arguments_entry_flags(parts: auto, unit: auto): u32 {
    return switch (parts.arguments_objects.get(unit)) {
        .None => 0,
        .Unmapped, .Mapped => FunctionFlags.HAS_ARGUMENT_COUNT | FunctionFlags.HAS_HIDDEN_REST,
    };
}

fn compute_field_arguments_flags(context: auto, key: FunctionKey, flags: u32): u32 {
    if (source := key.as_source()) {
        if (has_rest_parameter(context, source.function)) return flags & ~FunctionFlags.HAS_HIDDEN_REST;
    }
    return flags;
}

fn compute_source_entry_flags(context: auto, function: FnId, parts: auto): u32 {
    const top = context.input.bound.fns[usize(function)].scope;
    const slots = parts.placements.slots.items;
    let first: usize = 0;
    while (first < slots.len && slots[first].scope < top) : (first += 1) {}
    let has_this = false;
    let has_new_target = false;
    let has_callee = false;
    let idx = first;
    while (idx < slots.len && slots[idx].scope == top) : (idx += 1) {
        if (slots[idx].slot.is_this()) has_this = true;
        if (slots[idx].slot.is_new_target()) has_new_target = true;
        if (slots[idx].slot.is_callee()) has_callee = true;
    }

    const is_constructor = context.input.hir.runtime_function_kind(function) == .Constructor;
    let flags = compute_arguments_entry_flags(parts, context.fn_code_unit(function));
    if (walked := context.walk.function_of_fn.items[usize(function)]) {
        const reads = context.walk.argument_reads.items;
        let r_idx: usize = 0;
        while (r_idx < reads.len && reads[r_idx].function < walked) : (r_idx += 1) {}
        while (r_idx < reads.len && reads[r_idx].function == walked) : (r_idx += 1) {
            if (reads[r_idx].read == .Count) { flags |= FunctionFlags.HAS_ARGUMENT_COUNT; break; }
        }
    }
    if (has_this && !is_constructor) flags |= FunctionFlags.HAS_THIS;
    if (has_new_target || is_constructor) flags |= FunctionFlags.HAS_NEW_TARGET;
    if (has_callee) flags |= FunctionFlags.TAKES_CALLEE;
    if (has_rest_parameter(context, function)) flags &= ~FunctionFlags.HAS_HIDDEN_REST;
    return flags;
}

fn find_field_initializers(allocator: std.mem.Allocator, context: auto): std.array_list.Managed(FieldInitializerEntry)! {
    const file = context.input.file;
    const hir = context.input.hir;
    const bound = context.input.bound;
    let field_initializers = std.array_list.Managed(FieldInitializerEntry).init(allocator);
    errdefer field_initializers.deinit();

    let member: u32 = 0;
    for (node of hir.members) {
        const cls_opt = bound.member_class(member);
        if (cls_opt != null && node.kind != .StaticBlock && bound.field_initializer_scope(member) != null) {
            const cls = cls_opt.?;
            const initializer = if (node.flags.is_static())
                FunctionKey.make_static_initializer(file, cls)
            else
                FunctionKey.make_instance_initializer(file, cls);
            field_initializers.append(FieldInitializerEntry{ member: member, initializer: initializer })?;
        }
        member += 1;
    }
    return field_initializers;
}
