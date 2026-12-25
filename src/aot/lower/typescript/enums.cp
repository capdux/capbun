// Source: bun-v1.5.0 src/aot/lower/typescript/enums.rs | Eco: decouple

import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";

pub const PropertyKeyId = ir_keys.PropertyKeyId;
pub const ValueId = ir_ids.ValueId;
pub const EnumId = u32;
pub const EnumMemberId = u32;
pub const ExprId = u32;
pub const Atom = u32;

const MAX_U32_F64: f64 = 4294967295.0;

pub union(enum) EnumMemberValue {
    Number: f64,
    String: Atom,
    Missing,
    PreviousPlusOne,
    Computed: ExprId,
    ComputedNumber: ExprId,
    ComputedString: ExprId,
}

pub struct EnumMemberEntry { id: EnumMemberId, value: EnumMemberValue }

pub struct EnumReplacement {
    start: u32, end: u32,
    text: std.array_list.Managed(u8),
    ~init() { _.text.deinit(); }
}

pub struct EnumDataEntry {
    key_is_number: bool, key_num: f64, key_atom: Atom,
    val_is_number: bool, val_num: f64, val_atom: Atom,
}

pub struct EnumDataTable {
    names: std.array_list.Managed(PropertyKeyId),
    entries: std.array_list.Managed(EnumDataEntry),
    ~init() { _.names.deinit(); _.entries.deinit(); }
}

fn has_only_constant_members(members: []const EnumMemberEntry): bool {
    for (entry of members) {
        const is_const = switch (entry.value) { .Number, .String, .Missing => true, else => false };
        if (!is_const) return false;
    }
    return true;
}

fn has_only_index_reverse_keys(members: []const EnumMemberEntry): bool {
    for (entry of members) {
        const ok = switch (entry.value) {
            .Number number => @trunc(number) == number && number >= 0.0 && number < MAX_U32_F64,
            .String => true,
            else => false,
        };
        if (!ok) return false;
    }
    return true;
}

fn end_in_front_of_types(hir: auto, start_expr: ExprId): u32 {
    let expression = start_expr;
    while (!hir.is_parenthesized(expression)) {
        const operand_opt = hir.type_assertion_operand(expression);
        if (operand_opt == null) break;
        expression = operand_opt.?;
    }
    return hir.end_of_expr(expression);
}

fn push_parts_replacement(allocator: std.mem.Allocator, file: auto, start: u32, end: u32, parts: []const []const u8)! {
    let buf = std.array_list.Managed(u8).init(allocator);
    errdefer buf.deinit();
    for (part of parts) buf.appendSlice(part)?;
    file.push_enum_replacement(start, end, move buf)?;
}

fn note_enum_as_code(allocator: std.mem.Allocator, file: auto, declaration: EnumId, members: []const EnumMemberEntry)! {
    const hir = file.hir;
    const bound = file.bound;
    const data = hir.enumAt(declaration);
    if (!file.inputs.options.embeds_function_source || members.len != data.members.len) return;
    const atoms = file.queries.files().atoms;
    const name = atoms.bytes(data.name);
    const stmt = hir.stmtAt(data.stmt);
    const end_of_head = if (members.len > 0) hir.enumMemberAt(members[0].id).pos else stmt.loc.end - 1;
    if (bound.is_first_enum_decl(declaration)) {
        const p: [5][]const u8 = ["let ", name, "; ((", name, ") => ["];
        push_parts_replacement(allocator, file, stmt.start, end_of_head, p[0..5])?;
    } else {
        const p: [3][]const u8 = [";((", name, ") => ["];
        push_parts_replacement(allocator, file, stmt.start, end_of_head, p[0..3])?;
    }
    const tp: [3][]const u8 = ["])(", name, " ||= {});"];
    push_parts_replacement(allocator, file, stmt.loc.end - 1, stmt.loc.end, tp[0..3])?;

    let previous = std.array_list.Managed(u8).init(allocator);
    defer previous.deinit();
    for (entry of members) {
        const member = hir.enumMemberAt(entry.id);
        let key_buf = file.print_string_owned(allocator, atoms.bytes(member.name))?;
        defer key_buf.deinit();
        let slot = std.array_list.Managed(u8).init(allocator);
        defer slot.deinit();
        slot.appendSlice(name)?;
        slot.appendSlice("[")?;
        slot.appendSlice(key_buf.items)?;
        slot.appendSlice("]")?;

        switch (entry.value) {
            .Number number => {
                let num_buf = file.print_number_owned(allocator, number, false)?;
                defer num_buf.deinit();
                const wp: [7][]const u8 = [name, "[", slot.items, " = ", num_buf.items, "] = ", key_buf.items];
                push_parts_replacement(allocator, file, member.pos, member.loc.end, wp[0..7])?;
            }
            .String text => {
                let str_buf = file.print_string_owned(allocator, atoms.bytes(text))?;
                defer str_buf.deinit();
                const wp: [3][]const u8 = [slot.items, " = ", str_buf.items];
                push_parts_replacement(allocator, file, member.pos, member.loc.end, wp[0..3])?;
            }
            .Missing => {
                const wp: [7][]const u8 = [name, "[", slot.items, " = ", "void 0", "] = ", key_buf.items];
                push_parts_replacement(allocator, file, member.pos, member.loc.end, wp[0..7])?;
            }
            .PreviousPlusOne => {
                const wp: [8][]const u8 = [name, "[", slot.items, " = ", previous.items, " + 1", "] = ", key_buf.items];
                push_parts_replacement(allocator, file, member.pos, member.loc.end, wp[0..8])?;
            }
            .Computed initializer, .ComputedNumber initializer => {
                const fp: [4][]const u8 = [name, "[", slot.items, " = "];
                push_parts_replacement(allocator, file, member.pos, hir.start_of(initializer), fp[0..4])?;
                const behind = end_in_front_of_types(hir, initializer);
                const bp: [2][]const u8 = ["] = ", key_buf.items];
                push_parts_replacement(allocator, file, behind, behind, bp[0..2])?;
            }
            .ComputedString initializer => {
                const fp: [2][]const u8 = [slot.items, " = "];
                push_parts_replacement(allocator, file, member.pos, hir.start_of(initializer), fp[0..2])?;
            }
        }
        previous.clearRetainingCapacity();
        previous.appendSlice(slot.items)?;
    }
}

pub fn lower_enum(allocator: std.mem.Allocator, func: auto, declaration: EnumId)! {
    const hir = func.file.hir;
    const bound = func.file.bound;
    const data = hir.enumAt(declaration);
    if (data.flags.is_ambient() || func.file.is_const_enum_without_object(declaration)) return;
    const container = func.find_enum_container(declaration, data.name);
    const members = func.file.compute_enum_member_values(declaration);
    if (!func.is_module_body_key()) {
        note_enum_as_code(allocator, func.file, declaration, members)?;
    }
    let has_proto_name = false;
    for (entry of members) {
        if (func.file.is_name_on_object_prototype(hir.enumMemberAt(entry.id).name)) {
            has_proto_name = true;
            break;
        }
    }
    const can_define_members = has_only_constant_members(members) && !has_proto_name;
    if (func.has_single_declaration(container) && can_define_members) {
        const layout = func.file.container_layout(container.merged);
        if (table := data_entries_of_enum(allocator, func, members)?) {
            func.set_position(data.name_pos);
            const created = func.lower_data_of_enum(declaration, table.names.items, table.entries.items);
            func.initialize_container(container, created);
            return;
        }
        let builder = func.begin_object(layout);
        let reverse_keys = std.array_list.Managed(u64).init(allocator);
        defer reverse_keys.deinit();
        let reverse_vals = std.array_list.Managed(ValueId).init(allocator);
        defer reverse_vals.deinit();
        let has_element_index = false;
        for (entry of members) {
            if (func.file.find_element_index(func.file.name_key(hir.enumMemberAt(entry.id).name)) != null) {
                has_element_index = true;
                break;
            }
        }
        const defines_names_first = has_only_index_reverse_keys(members) && !has_element_index;
        lower_enum_members_into_object(func, members, *builder, defines_names_first, *reverse_keys, *reverse_vals)?;
        let r_idx: usize = 0;
        while (r_idx < reverse_keys.items.len) : (r_idx += 1) {
            func.add_property(*builder, reverse_keys.items[r_idx], reverse_vals.items[r_idx], null);
        }
        func.set_position(data.name_pos);
        func.initialize_container(container, func.finish_object(builder));
        return;
    }
    const container_object = func.ensure_container(container);
    const scope = bound.enum_scope[declaration];
    func.enter_container_scope(scope, container_object);
    lower_enum_members_as_sets(func, members, container_object);
    func.leave_scope(scope);
}

fn data_entries_of_enum(allocator: std.mem.Allocator, func: auto, members: []const EnumMemberEntry): (EnumDataTable?)! {
    let has_reverse_keys = false;
    for (entry of members) {
        switch (entry.value) { .Number => { has_reverse_keys = true; break; } else => {} }
    }
    if (!has_reverse_keys || !has_only_index_reverse_keys(members)) return null;
    const hir = func.file.hir;
    let names = std.array_list.Managed(PropertyKeyId).init(allocator);
    errdefer names.deinit();
    let entries = std.array_list.Managed(EnumDataEntry).init(allocator);
    errdefer entries.deinit();
    entries.ensureTotalCapacity(2 * members.len)?;
    let seen = std.AutoHashMap(PropertyKeyId, void).init(allocator);
    defer seen.deinit();

    for (entry of members) {
        const name_atom = hir.enumMemberAt(entry.id).name;
        const key = func.file.name_key(name_atom);
        if (func.file.find_element_index(key) != null) {
            names.deinit();
            entries.deinit();
            return null;
        }
        const gop = seen.getOrPut(key)?;
        if (!gop.found_existing) names.append(key)?;
        switch (entry.value) {
            .Number number => {
                entries.append(EnumDataEntry{
                    key_is_number: false, key_num: 0.0, key_atom: name_atom,
                    val_is_number: true, val_num: number, val_atom: 0,
                })?;
                entries.append(EnumDataEntry{
                    key_is_number: true, key_num: number, key_atom: 0,
                    val_is_number: false, val_num: 0.0, val_atom: name_atom,
                })?;
            }
            .String text => {
                entries.append(EnumDataEntry{
                    key_is_number: false, key_num: 0.0, key_atom: name_atom,
                    val_is_number: false, val_num: 0.0, val_atom: text,
                })?;
            }
            else => {
                names.deinit();
                entries.deinit();
                return null;
            }
        }
    }
    return EnumDataTable{ names: move names, entries: move entries };
}

fn lower_member_value(func: auto, val: EnumMemberValue, previous: ValueId?): ValueId {
    return switch (val) {
        .Number number => func.emit_number_constant(number),
        .String text => func.emit_string_constant(text),
        .Computed initializer, .ComputedNumber initializer, .ComputedString initializer => func.lower_expression(initializer),
        .PreviousPlusOne => func.builder.increment(previous.?),
        .Missing => func.emit_undefined_constant(),
    };
}

fn lower_enum_members_into_object(func: auto, members: []const EnumMemberEntry, builder: auto, defines_names_first: bool, reverse_keys: *std.array_list.Managed(u64), reverse_vals: *std.array_list.Managed(ValueId))! {
    const hir = func.file.hir;
    let previous: ValueId? = null;
    for (entry of members) {
        const data = hir.enumMemberAt(entry.id);
        func.set_position(data.pos);
        const name = func.file.constant_property_name(func.file.name_key(data.name));
        const lowered = lower_member_value(func, entry.value, previous);
        previous = lowered;
        func.set_position(data.pos);
        func.add_property(builder, name, lowered, null);
        if (rev := compute_reverse_name(func, entry.value, lowered)) {
            const text = func.emit_string_constant(data.name);
            if (defines_names_first && func.file.is_computed_property_name(rev)) {
                reverse_keys.append(rev)?;
                reverse_vals.append(text)?;
            } else {
                func.add_property(builder, rev, text, null);
            }
        }
    }
}

fn lower_enum_members_as_sets(func: auto, members: []const EnumMemberEntry, container_object: ValueId) {
    const hir = func.file.hir;
    let previous: ValueId? = null;
    for (entry of members) {
        const data = hir.enumMemberAt(entry.id);
        func.set_position(data.pos);
        const name = func.file.constant_property_name(func.file.name_key(data.name));
        const lowered = lower_member_value(func, entry.value, previous);
        previous = lowered;
        func.set_position(data.pos);
        func.emit_set(container_object, name, lowered);
        if (rev := compute_reverse_name(func, entry.value, lowered)) {
            func.emit_set(container_object, rev, func.emit_string_constant(data.name));
        }
    }
}

fn compute_reverse_name(func: auto, val: EnumMemberValue, lowered: ValueId): u64? {
    return switch (val) {
        .String, .ComputedString => null,
        .Computed => func.file.computed_property_name(func.builder.to_property_key(lowered)),
        .Missing => func.file.constant_property_name(func.file.name_key(func.file.known_undefined_atom())),
        .Number, .ComputedNumber, .PreviousPlusOne => func.file.computed_property_name(lowered),
    };
}
