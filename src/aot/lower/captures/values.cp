// Source: bun-v1.5.0 src/aot/lower/captures/values.rs | Eco: decouple

pub const FunctionKey = u64;
pub const LayoutId = u32;
pub const ValueId = u32;
pub const ScopeId = u32;
pub const SymbolId = u32;
pub const VariableId = u32;
const FIRST_PACK: u32 = 1 << 31;

pub struct LocalBinding { variable: VariableId, is_uninitialized: bool }
pub struct DeclaredCapture { declared_ty: u32, variable_name: u32? }

fn find_pack_layout(allocator: std.mem.Allocator, file: auto, key: FunctionKey, scope_mod: auto): (LayoutId?)! {
    const number_opt = file.scopes.packed_captures(key);
    if (number_opt == null) return null;
    const layout = file.fragment.declare_env_layout(file.file, FIRST_PACK | number_opt.?);
    if (file.fragment.is_layout_defined(layout)) return layout;

    let positions = list_positions(allocator, file, key, scope_mod)?;
    defer positions.deinit();
    let fields = std.array_list.Managed(u64).init(allocator);
    defer fields.deinit();
    let idx: usize = 0;
    while (idx < positions.items.len) : (idx += 1) {
        let buf: [32]u8 = undefined;
        const label_bytes = std.fmt.bufPrint(buf[0..], "capture.{d}", .{idx}) catch unreachable;
        const prop_key = file.fragment.intern_engine_private_name(file.intern_bytes(label_bytes));
        fields.append(file.make_pack_capture_field(prop_key, positions.items[idx]))?;
    }
    if (!file.fragment.is_layout_defined(layout)) {
        file.fragment.define_env_layout(layout, file.module_id(), fields.items);
    }
    return layout;
}

pub fn unpack_captures(allocator: std.mem.Allocator, lowering: auto, scope_mod: auto)! {
    const layout_opt = find_pack_layout(allocator, lowering.file, lowering.key, scope_mod)?;
    if (layout_opt == null) return;
    const layout = layout_opt.?;
    const pack = lowering.builder.capture(0);
    const count: u32 = @intCast(lowering.file.scopes.captures(lowering.key).len);
    lowering.scopes.unpacked_captures.clearRetainingCapacity();
    let field: u32 = 0;
    while (field < count) : (field += 1) {
        lowering.scopes.unpacked_captures.append(lowering.builder.get_environment_field(pack, layout, field))?;
    }
}

pub fn get_capture(lowering: auto, index: usize): ValueId {
    if (index < lowering.scopes.unpacked_captures.items.len) {
        return lowering.scopes.unpacked_captures.items[index];
    }
    return lowering.builder.capture(@intCast(index));
}

pub fn bind_captures(allocator: std.mem.Allocator, lowering: auto)! {
    const raw_captures = lowering.file.scopes.captures(lowering.key);
    let captures = std.array_list.Managed(@TypeOf(raw_captures[0])).init(allocator);
    defer captures.deinit();
    captures.appendSlice(raw_captures)?;

    let already_bound = false;
    for (cap of captures.items) {
        switch (cap) {
            .Environment => {}
            .Value binding => {
                if (lowering.scopes.find_local(binding) != null) already_bound = true;
                break;
            }
        }
    }
    if (already_bound) return;

    let idx: usize = 0;
    while (idx < captures.items.len) : (idx += 1) {
        switch (captures.items[idx]) {
            .Environment => {}
            .Value binding => {
                const position = lowering.file.stored_position(binding);
                const declared = if (!position.is_anything()) position.ty else null;
                const variable = lowering.builder.create_variable(declared);
                lowering.builder.write_variable(variable, get_capture(lowering, idx));
                lowering.scopes.insert_local(binding, variable, false)?;
            }
        }
    }
}

pub fn collect_capture_values(
    allocator: std.mem.Allocator,
    lowering: auto,
    key: FunctionKey,
    home: ValueId?,
    scope_mod: auto,
): std.array_list.Managed(ValueId)! {
    const raw_captures = lowering.file.scopes.captures(key);
    let captures = std.array_list.Managed(@TypeOf(raw_captures[0])).init(allocator);
    defer captures.deinit();
    captures.appendSlice(raw_captures)?;

    let values = std.array_list.Managed(ValueId).init(allocator);
    errdefer values.deinit();

    for (cap of captures.items) {
        switch (cap) {
            .Environment scope_id => values.append(lowering.get_environment(scope_id))?,
            .Value binding => {
                if (is_entry_capture(lowering.file, key, binding)) {
                    values.append(home.?)?;
                } else {
                    values.append(get_copied_value(lowering, key, binding))?;
                }
            }
        }
    }

    const layout_opt = find_pack_layout(allocator, lowering.file, key, scope_mod)?;
    if (layout_opt == null) return values;
    let fields = std.array_list.Managed(u32).init(allocator);
    defer fields.deinit();
    let f_idx: u32 = 0;
    const count: u32 = @intCast(values.items.len);
    while (f_idx < count) : (f_idx += 1) fields.append(f_idx)?;
    const pack = lowering.builder.new_object(layout_opt.?, fields.items, null, values.items);
    values.clearRetainingCapacity();
    values.append(pack)?;
    return values;
}

pub fn find_captured_value(lowering: auto, capture: auto): ValueId? {
    const captures = lowering.file.scopes.captures(lowering.key);
    if (captures.len == 0) return null;
    let low: usize = 0;
    let high: usize = captures.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = captures[mid].cmp(capture);
        if (ord == .eq) return get_capture(lowering, mid);
        if (ord == .lt) low = mid + 1 else high = mid;
    }
    return null;
}

fn get_copied_value(lowering: auto, key: FunctionKey, binding: auto): ValueId {
    std.debug.assert(lowering.birth == null || !binding.is_this_slot());
    const local = lowering.scopes.find_local(binding);
    if (!is_left_out(lowering.file, key)) {
        if (loc := local) std.debug.assert(!loc.is_uninitialized());
    }
    const copy = find_captured_value(lowering, binding.as_value_capture());
    if (local == null && copy == null) {
        switch (binding) {
            .Symbol sym => return lowering.get_symbol_binding(sym, lowering.file.bound.symbol(sym).name),
            .Slot slot_info => {
                if (slot_info.slot == .This) return lowering.get_captured_this(slot_info.owner);
            }
        }
    }
    return lowering.get_stored(binding);
}

pub fn capture_positions(allocator: std.mem.Allocator, file: auto, key: FunctionKey, scope_mod: auto): std.array_list.Managed(DeclaredCapture)! {
    if (layout := find_pack_layout(allocator, file, key, scope_mod)?) {
        let out = std.array_list.Managed(DeclaredCapture).init(allocator);
        errdefer out.deinit();
        out.append(DeclaredCapture{ declared_ty: file.fragment.intern_env_type(layout), variable_name: null })?;
        return out;
    }
    return list_positions(allocator, file, key, scope_mod);
}

fn list_positions(allocator: std.mem.Allocator, file: auto, key: FunctionKey, scope_mod: auto): std.array_list.Managed(DeclaredCapture)! {
    const raw_captures = file.scopes.captures(key);
    let captures = std.array_list.Managed(@TypeOf(raw_captures[0])).init(allocator);
    defer captures.deinit();
    captures.appendSlice(raw_captures)?;

    const left_out = is_left_out(file, key);
    let out = std.array_list.Managed(DeclaredCapture).init(allocator);
    errdefer out.deinit();

    for (cap of captures.items) {
        switch (cap) {
            .Environment scope_id => {
                const layout = scope_mod.environment_layout(file, scope_id);
                out.append(DeclaredCapture{ declared_ty: file.fragment.intern_env_type(layout), variable_name: null })?;
            }
            .Value binding => {
                if (left_out && binding.is_symbol()) {
                    out.append(DeclaredCapture{ declared_ty: 0, variable_name: null })?;
                    continue;
                }
                const name = file.written_name(binding);
                let declared = file.stored_position(binding);
                if (sym_id := binding.symbol_id()) {
                    if (declared.is_anything()) declared = file.compute_literal_position_for_sym(file.file, sym_id);
                }
                const marked = file.mark_variable_of_module(binding, declared);
                out.append(DeclaredCapture{ declared_ty: marked.ty, variable_name: name })?;
            }
        }
    }
    return out;
}

fn is_entry_capture(file: auto, key: FunctionKey, binding: auto): bool {
    if (source_fn := file.source_function_of_key(key)) {
        return binding.is_home_object_of(file.bound.fns[source_fn.idx()].scope);
    }
    return false;
}

pub fn captures_home_object(file: auto, key: FunctionKey): bool {
    for (cap of file.scopes.captures(key)) {
        switch (cap) {
            .Environment => {}
            .Value binding => { if (is_entry_capture(file, key, binding)) return true; }
        }
    }
    return false;
}

fn is_left_out(file: auto, key: FunctionKey): bool {
    if (source := file.source_ref_of_key(key)) return file.inputs.library_functions.is_left_out(source);
    return false;
}
