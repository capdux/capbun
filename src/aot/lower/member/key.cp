// Source: bun-v1.5.0 src/aot/lower/member/key.rs | Eco: decouple

import builtins_table from "../../builtins/table.cp";
import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/property_keys.cp";

pub const NameClass = ir_gen.NameClass;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const ValueId = ir_ids.ValueId;
pub const PropertyKey = ir_keys.PropertyKey;
pub const PropertyKeyKind = ir_keys.PropertyKeyKind;
pub const WellKnownSymbol = ir_keys.WellKnownSymbol;
pub const Atom = u32;
pub const ExprId = u32;
pub const MemberId = u32;

pub union(enum) PropertyName { Constant: PropertyKeyId, Computed: ValueId }
pub struct ComputedPropertyNameResult { name: PropertyName, value: ValueId? }

pub fn name_key(file: auto, name: Atom): PropertyKeyId {
    return switch (file.source.dialect()) { .Program => file.atom_key(name), .Runtime => runtime_name_key(file, name) };
}

pub fn name_given_by_binding(file: auto, binding: auto, written: Atom, given_mod: auto): @TypeOf(given_mod.of_binding(written, undefined)) {
    let shown: PropertyKeyId = undefined;
    if (short_name := file.short_function_name(binding)) { shown = file.text_key(short_name); } else { shown = name_key(file, written); }
    return given_mod.of_binding(written, PropertyName{ Constant: shown });
}

pub fn name_as_written(file: auto, given: auto, given_mod: auto): @TypeOf(given) {
    if (written := given.written_name) {
        return given_mod.from_property_name(PropertyName{ Constant: name_key(file, written) });
    }
    return given;
}

pub fn created_symbol_key(file: auto, name: Atom): PropertyKeyId? {
    const creation_opt = file.queries.symbol_creation(name);
    if (creation_opt == null) {
        return null;
    }
    const creation = creation_opt.?;
    let key: PropertyKey = undefined;
    switch (creation) {
        .Registered reg => {
            key = PropertyKey.from_registered_symbol(file.intern_atom(reg.key));
        }
        .Unique uniq => {
            if (!file.queries.files().is_compiled(uniq.file) || file.inputs.is_left_out(uniq.file)) {
                return null;
            }
            const module_id = file.fragment.declare_module_file(uniq.file);
            let desc: StringId? = null;
            if (text := uniq.description) {
                desc = file.intern_atom(text);
            }
            key = PropertyKey.from_created_symbol(module_id, uniq.call_number, desc);
        }
    }
    return file.fragment.property_keys.intern(key);
}

fn ascii_to_upper(ch: u8): u8 {
    if (ch >= 'a' && ch <= 'z') {
        return ch - 32;
    }
    return ch;
}

fn ascii_to_lower(ch: u8): u8 {
    if (ch >= 'A' && ch <= 'Z') {
        return ch + 32;
    }
    return ch;
}

pub fn symbol_key_of_member(file: auto, name: Atom): PropertyKeyId? {
    if (created := created_symbol_key(file, name)) {
        return created;
    }
    const member_opt = file.queries.member_of_symbol_constructor(name);
    if (member_opt == null) {
        return null;
    }
    const bytes = file.queries.atom_bytes(member_opt.?);
    if (bytes.len == 0) {
        return null;
    }
    const head_upper = ascii_to_upper(bytes[0]);
    const tail = bytes[1..];
    for (sym of WellKnownSymbol.ALL) {
        const sym_name = sym.name();
        if (sym_name.len == bytes.len && sym_name[0] == head_upper && std.mem.eql(u8, sym_name[1..], tail)) {
            return file.symbol_key(sym);
        }
    }
    return null;
}

pub fn find_name_that_key_spells(allocator: std.mem.Allocator, file: auto, key: auto): (StringId?)! {
    let key_expr: ExprId = 0;
    switch (key) {
        .Computed e => key_expr = e,
        else => return null,
    }
    const symbol_opt = file.queries.symbol_member_name(file.file, key_expr);
    if (symbol_opt == null) {
        return null;
    }
    const creation_opt = file.queries.symbol_creation(symbol_opt.?);
    if (creation_opt == null) {
        return null;
    }
    if (text := creation_opt.?.description()) {
        const desc_bytes = file.queries.atom_bytes(text);
        let buf = std.array_list.Managed(u8).init(allocator);
        defer buf.deinit();
        buf.append('[')?;
        buf.appendSlice(desc_bytes)?;
        buf.append(']')?;
        return file.intern_bytes(buf.items);
    }
    return file.intern_bytes("");
}

fn runtime_name_key(file: auto, name: Atom): PropertyKeyId {
    const names = file.inputs.builtin_names;
    if (symbol := names.find_symbol_key(name)) {
        return file.symbol_key(symbol);
    }
    const intrinsic_opt = names.find_intrinsic(name, .Member);
    let is_module_private = false;
    let private_name_opt = null;
    if (intrinsic := intrinsic_opt) {
        if (intrinsic == .PrivateName || intrinsic == .ModulePrivateName) {
            private_name_opt = names.get_private(name);
            is_module_private = intrinsic == .ModulePrivateName;
        }
    }
    if (private_name := private_name_opt) {
        const text = file.intern_bytes(builtins_table.text_of_name(private_name));
        const key = if (is_module_private)
            PropertyKey.from_module_private_name(text)
        else
            PropertyKey.from_engine_private_name(text);
        return file.fragment.property_keys.intern(key);
    }
    return file.atom_key(name);
}

fn find_constant_in_brackets(file: auto, key: ExprId, expr_mod: auto): @TypeOf(file.find_signed_enum_member(key)) {
    if (constant := expr_mod.find_constant(file, key)) {
        return constant;
    }
    return file.find_signed_enum_member(key);
}

pub fn find_constant_key(file: auto, key: ExprId, expr_mod: auto): PropertyKeyId? {
    if (constant := find_constant_in_brackets(file, key, expr_mod)) {
        return find_key_of_constant(file, constant);
    }
    return find_locked_symbol_key(file, key);
}

pub fn find_constant_written_as_key(file: auto, member: MemberId, expr_mod: auto): (@TypeOf(file.make_number_constant(0.0)))? {
    const node = file.hir.memberAt(member);
    const runtime_key = file.hir.runtime_member_key(member);
    switch (runtime_key) {
        .Computed key_expr => return find_constant_in_brackets(file, key_expr, expr_mod),
        .Name atom => {
            if (node.flags.contains_string_name()) {
                return null;
            }
            if (node.key == .None) {
                return file.make_bigint_constant(atom);
            }
            if (node.flags.intersects_literal_or_computed()) {
                const bytes = file.queries.atom_bytes(atom);
                const parsed = std.fmt.parseFloat(f64, bytes) catch return null;
                return file.make_number_constant(parsed);
            }
            return null;
        }
        else => return null,
    }
}

fn find_key_of_constant(file: auto, constant: auto): PropertyKeyId? {
    switch (constant) {
        .String name => return name_key(file, name),
        .Number number => {
            let num_buf: [64]u8 = undefined;
            const formatted = file.number_to_string(number, num_buf[0..64]);
            const text = file.intern_bytes(formatted);
            return file.text_key(text);
        }
        else => return null,
    }
}

pub fn find_locked_symbol_key(file: auto, key: ExprId): PropertyKeyId? {
    const resolved_opt = file.builtins.of_pure_expr(file.skip_type_syntax(key));
    if (resolved_opt == null) {
        return null;
    }
    switch (resolved_opt.?) {
        .Builtin path => {
            if (path.mutability == .AlwaysLocked) {
                if (symbol := builtins_table.well_known_symbol(path.id)) {
                    return file.symbol_key(symbol);
                }
            }
            return null;
        }
        else => return null,
    }
}

pub fn find_element_index(file: auto, key_id: PropertyKeyId): u32? {
    const key = file.fragment.property_keys.get(key_id);
    if (key.kind != .Text) {
        return null;
    }
    const text_opt = key.text;
    if (text_opt == null) {
        return null;
    }
    const text = text_opt.?;
    const strings = file.fragment.strings;
    if (strings.name_class(text) != NameClass.Index) {
        return null;
    }
    const digits = strings.get(text);
    let index: u32 = 0;
    for (digit of digits) {
        index = index * 10 + @as(u32, digit - '0');
    }
    return index;
}

pub fn find_key_text(file: auto, key_id: PropertyKeyId): StringId? {
    return file.fragment.property_keys.get(key_id).string_name();
}

pub fn find_name_under_symbol(allocator: std.mem.Allocator, file: auto, key_id: PropertyKeyId): (StringId?)! {
    const key = file.fragment.property_keys.get(key_id);
    if (key.kind != .WellKnownSymbol) {
        return null;
    }
    const sym_opt = key.symbol;
    if (sym_opt == null) {
        return null;
    }
    const sym_name = sym_opt.?.name();
    if (sym_name.len == 0) {
        return null;
    }
    let buf = std.array_list.Managed(u8).init(allocator);
    defer buf.deinit();
    buf.appendSlice("[Symbol.")?;
    buf.append(ascii_to_lower(sym_name[0]))?;
    buf.appendSlice(sym_name[1..])?;
    buf.append(']')?;
    return file.intern_bytes(buf.items);
}

pub fn lower_property_name(lowering: auto, key: auto, expr_mod: auto): PropertyName {
    switch (key) {
        .Name name => return PropertyName{ Constant: name_key(lowering.file, name) },
        .Computed computed => return lower_computed_property_name(lowering, computed, expr_mod).name,
        else => return PropertyName{ Computed: lowering.builder.@"undefined"() },
    }
}

pub fn lower_computed_property_name(
    lowering: auto,
    computed: ExprId,
    expr_mod: auto,
): ComputedPropertyNameResult {
    if (found := find_constant_key(lowering.file, computed, expr_mod)) {
        return ComputedPropertyNameResult{
            name: PropertyName{ Constant: found },
            value: null,
        };
    }
    const position = lowering.position();
    const value = lowering.lower_expression(computed);
    if (found := find_lowered_key(lowering, computed, value, expr_mod)) {
        lowering.set_position(position);
        return ComputedPropertyNameResult{
            name: PropertyName{ Constant: found },
            value: value,
        };
    }
    const key = lowering.builder.to_property_key(value);
    return ComputedPropertyNameResult{
        name: PropertyName{ Computed: key },
        value: value,
    };
}

fn find_lowered_key(lowering: auto, key: ExprId, value: ValueId, expr_mod: auto): PropertyKeyId? {
    if (constant := expr_mod.find_constant_outside_dead_zone(lowering.file, key)) {
        if (found := find_key_of_constant(lowering.file, constant)) {
            return found;
        }
    }
    if (text := lowering.builder.constant_string(value)) {
        return lowering.file.text_key(text);
    }
    return null;
}

pub fn lower_computed_name_read_by_pattern(
    lowering: auto,
    computed: ExprId,
    expr_mod: auto,
): PropertyName {
    if (found := find_constant_key(lowering.file, computed, expr_mod)) {
        return PropertyName{ Constant: found };
    }
    const position = lowering.position();
    const value = lowering.lower_expression(computed);
    if (found := find_lowered_key(lowering, computed, value, expr_mod)) {
        lowering.set_position(position);
        return PropertyName{ Constant: found };
    }
    return PropertyName{ Computed: lowering.builder.to_property_key(value) };
}

pub fn emit_name_value(lowering: auto, name: PropertyName): ValueId {
    let key_id: PropertyKeyId = undefined;
    switch (name) {
        .Constant k => key_id = k,
        .Computed v => return v,
    }
    const key = lowering.file.fragment.property_keys.get(key_id);
    switch (key.kind) {
        .Text => return lowering.builder.string(key.text.?),
        .WellKnownSymbol => {
            const symbol = key.symbol.?;
            return lowering.emit_locked_builtin(builtins_table.symbol_constant(symbol));
        }
        else => return lowering.builder.@"undefined"(),
    }
}

pub fn lower_member_key(lowering: auto, member: auto, expr_mod: auto): PropertyName {
    switch (member) {
        .Name name => {
            const key = name_key(lowering.file, name);
            return normalize_access_key(lowering, key);
        }
        .Computed key_expr => return lower_computed_key(lowering, key_expr, expr_mod),
        else => return PropertyName{ Computed: lowering.builder.@"undefined"() },
    }
}

pub fn lower_computed_key(lowering: auto, key_expr: ExprId, expr_mod: auto): PropertyName {
    if (found := find_constant_key(lowering.file, key_expr, expr_mod)) {
        return normalize_access_key(lowering, found);
    }
    const position = lowering.position();
    const value = lowering.lower_expression(key_expr);
    if (found := find_lowered_key(lowering, key_expr, value, expr_mod)) {
        lowering.set_position(position);
        return normalize_access_key(lowering, found);
    }
    return PropertyName{ Computed: value };
}

pub fn normalize_access_key(lowering: auto, key_id: PropertyKeyId): PropertyName {
    if (index := find_element_index(lowering.file, key_id)) {
        return PropertyName{ Computed: lowering.builder.integer(@as(i64, @intCast(index))) };
    }
    return PropertyName{ Constant: key_id };
}

pub fn find_function_name(file: auto, key_id: PropertyKeyId): StringId? {
    const key = file.fragment.property_keys.get(key_id);
    switch (key.kind) {
        .WellKnownSymbol, .CreatedSymbol, .RegisteredSymbol => return null,
        else => return key.string_name(),
    }
}
