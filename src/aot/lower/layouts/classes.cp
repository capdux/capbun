// Source: bun-v1.5.0 src/aot/lower/layouts/classes.rs | Eco: decouple

import ir_declared from "../../ir/declared.cp";
import ir_generated from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_keys from "../../ir/keys.cp";
import ir_property_keys from "../../ir/property_keys.cp";
import ir_type_constants from "../../ir/type_constants.cp";
import ir_types from "../../ir/types.cp";
import own_fields_mod from "./own_fields.cp";

pub const DeclaredType = ir_declared.DeclaredType;
pub const Field = ir_generated.Field;
pub const FieldFlags = ir_generated.FieldFlags;
pub const FieldForm = ir_generated.FieldForm;
pub const Layout = ir_generated.Layout;
pub const LayoutFlags = ir_generated.LayoutFlags;
pub const LayoutKind = ir_generated.LayoutKind;
pub const LimitId = ir_generated.LimitId;
pub const OpaqueKind = ir_generated.OpaqueKind;
pub const PositionFlags = ir_generated.PositionFlags;
pub const Primitives = ir_generated.Primitives;
pub const PropertyKey = ir_generated.PropertyKey;
pub const StaticField = ir_generated.StaticField;
pub const Type = ir_generated.Type;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const TypeTable = ir_types.TypeTable;
pub const OwnFields = own_fields_mod.OwnFields;

pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const ClassId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const PrivateNameId = u32;
pub const SymbolId = u32;

pub const ATOM_NONE: Atom = std.math.maxInt(u32);
pub const EXPR_NONE: ExprId = std.math.maxInt(u32);

/// The engine holds the slots of such a class to what its constructor stores.
pub const FEWEST_FIELDS_OF_LARGE_CLASS: usize = 8;

pub const MOST_PARENTS_THAT_A_CLASS_HAS_ROOM_FOR: usize = 4;

pub struct Sym {
    file: FileId,
    id: SymbolId,
}

pub struct ClassRef {
    file: FileId,
    cls: ClassId,
}

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub struct KnownFunctionNames {
    length: Atom,
    prototype: Atom,
    caller: Atom,
    arguments: Atom,
    constructor: Atom,
    apply: Atom,
    bind: Atom,
    call: Atom,
    proto: Atom,
    assignment_declaration: Atom,
}

pub struct FieldKeyAndFlags {
    key: PropertyKeyId,
    flags: FieldFlags,
}

pub struct ClassTypePair {
    cls: ClassRef,
    ty: CheckerTypeId,
}

pub struct AddedStaticEntry {
    first: ExprId,
    property: SymbolId,
}

pub struct FieldFilter {
    use_class_layout: bool,
    cls: ClassId,
    first: MemberId?,
}

pub struct SupertypesList {
    items: std.array_list.Managed(LayoutId),

    static fn init(allocator: std.mem.Allocator): SupertypesList {
        return SupertypesList{ items: std.array_list.Managed(LayoutId).init(allocator) };
    }

    ~init() {
        _.items.deinit();
    }

    fn contains(layout: LayoutId): bool {
        for (existing of _.items.items) {
            if (existing.raw == layout.raw) return true;
        }
        return false;
    }

    fn pushUnique(*_, layout: LayoutId)! {
        if (!_.contains(layout)) _.items.append(layout)?;
    }
}

/// The names that every function has or inherits and that a program may assign.
pub fn is_name_of_functions(name: Atom, known: KnownFunctionNames): bool {
    return name == known.length
        || name == known.prototype
        || name == known.caller
        || name == known.arguments
        || name == known.constructor
        || name == known.apply
        || name == known.bind
        || name == known.call
        || name == known.proto;
}

fn sort_and_dedup_property_keys(keys: *std.array_list.Managed(PropertyKeyId)) {
    let items = keys.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key_val = items[i];
        let j = i;
        while (j > 0 && items[j - 1].raw > key_val.raw) : (j -= 1) {
            items[j] = items[j - 1];
        }
        items[j] = key_val;
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (items[read_idx].raw != items[write_idx - 1].raw) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    keys.shrinkRetainingCapacity(write_idx);
}

fn binary_search_property_key(keys: []const PropertyKeyId, target: PropertyKeyId): bool {
    let low: usize = 0;
    let high: usize = keys.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const cur = keys[mid].raw;
        if (cur == target.raw) return true;
        if (cur < target.raw) {
            low = mid + 1;
        } else {
            high = mid;
        }
    }
    return false;
}

fn sort_added_statics(items: []AddedStaticEntry) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const cur = items[i];
        let j = i;
        while (j > 0
            && (items[j - 1].first > cur.first
                || (items[j - 1].first == cur.first && items[j - 1].property > cur.property))) : (j -= 1)
        {
            items[j] = items[j - 1];
        }
        items[j] = cur;
    }
}

fn class_ref_eql(a: ClassRef, b: ClassRef): bool {
    return a.file == b.file && a.cls == b.cls;
}

pub fn class_binding(file: auto, cls: ClassId): SymbolId {
    return file.bound.declared_class_symbol(cls);
}

/// Whether the class has a name of its own, and shows it.
pub fn shows_own_class_name(file: auto, cls: ClassId): bool {
    if (file.hir.classAt(cls).name == ATOM_NONE) return false;
    switch (file.bound.classOwner(cls)) {
        .Expr value => {
            return file.has_standard_class_decorators(cls)
                || !file.leaves_out_own_name_symbol(value, class_binding(file, cls));
        }
        else => return true,
    }
}

pub fn intern_class_name(file: auto, cls: ClassId): StringId {
    const node = file.hir.classAt(cls);
    if (file.has_standard_class_decorators(cls)) return file.intern_atom(node.name);
    const sym = class_binding(file, cls);
    return file.intern_function_name_symbol(sym, node.name);
}

pub fn hidden_key(file: auto, owner: LayoutId, text: []const u8): PropertyKeyId {
    const str_id = file.intern_bytes(text);
    return private_key_of_text(file, owner, str_id);
}

pub fn private_key_of_text(file: auto, owner: LayoutId, text: StringId): PropertyKeyId {
    const key = ir_property_keys.propertyKeyFromPrivateName(text, owner);
    return file.fragment.property_keys.intern(key);
}

pub fn create_field_position(file: auto, home: FileId, types: auto): DeclaredType {
    if (home != file.file) return ir_declared.declaredTypeUntyped();
    return file.create_written_position(types);
}

pub fn create_position_of_declared_field(file: auto, home: FileId, types: auto): DeclaredType {
    if (home != file.file || types.written.written() != null || !file.is_checked()) {
        const position = create_field_position(file, home, types);
        if (home == file.file) return file.mark_never(position, types.written.written());
        return position;
    }
    const position = file.create_position(types);
    if (position.ty.raw == TypeTable.UNDEFINED.raw
        || position.ty.raw == TypeTable.NULL.raw
        || position.ty.raw == TypeTable.NULLISH.raw)
    {
        return ir_declared.declaredTypeUntyped();
    }
    return position;
}

pub fn find_declared_this_type(file: auto, function: FunctionRef): CheckerTypeId? {
    if (function.file != file.file) return null;
    const signature = file.queries.function_signature(function);
    const written_opt = signature.this_type.written.written();
    if (written_opt == null) return null;
    return file.queries.without_nullish_opt(written_opt.?);
}

pub fn find_declared_member(comptime MemberT: type, file: auto, receiver: CheckerTypeId, name: auto): MemberT? {
    let member_atom: Atom = ATOM_NONE;
    switch (name) {
        .String n => member_atom = n,
        .Symbol n => member_atom = n,
        else => return null,
    }
    if (lookup := file.queries.find_member_opt(receiver, member_atom)) {
        switch (lookup) {
            .Member member => {
                if (member.kind == .Field) return member;
                return null;
            }
            else => return null,
        }
    }
    return null;
}

fn entry_matches_filter(hir: auto, filter: FieldFilter, entry: auto, mods: auto): bool {
    if (!filter.use_class_layout) return true;
    return is_of_layout(hir, filter.cls, entry, filter.first, mods);
}

pub fn add_named_fields(
    allocator: std.mem.Allocator,
    file: auto,
    fields: *OwnFields,
    home: FileId,
    layout: LayoutId,
    shape: auto,
    declared_this: CheckerTypeId?,
    initial_public_capacity: u64,
    filter: FieldFilter,
    mods: auto,
)! {
    const hir = file.queries.files().hir(home);
    let public_capacity = initial_public_capacity;

    let accessor_keys = std.array_list.Managed(PropertyKeyId).init(allocator);
    defer accessor_keys.deinit();

    let field_count: usize = 0;
    for (entry of shape.members) {
        if (entry.side != .Instance) continue;
        if (entry.kind == .Field) {
            field_count += 1;
            continue;
        }
        if (entry.kind == .Getter || entry.kind == .Setter || entry.kind == .GetterAndSetter) {
            switch (entry.name) {
                .String name => accessor_keys.append(file.name_key(name))?,
                .Symbol, .Private => {}
            }
        }
    }
    sort_and_dedup_property_keys(&accessor_keys);
    const is_large = field_count >= FEWEST_FIELDS_OF_LARGE_CLASS;

    for (entry of shape.members) {
        if (entry.side != .Instance || !entry_matches_filter(hir, filter, entry, mods)) continue;
        if (entry.kind != .Field) continue;

        let is_declared = false;
        switch (entry.source) {
            .Member node => {
                if (mods.class_mod.is_declaration_only(hir, node)) continue;
                is_declared = true;
            }
            .ParameterProperty => is_declared = true,
            .ThisStore => is_declared = false,
            .PrototypeStore, .StaticStore => continue,
        }

        const key_flags_opt = find_field_key(file, layout, home, entry, mods);
        if (key_flags_opt == null) continue;
        const key = key_flags_opt.?.key;
        let flags = key_flags_opt.?.flags;

        if (!is_declared
            && (binary_search_property_key(accessor_keys.items, key)
                || file.queries.inherits_accessor(shape, entry.name)))
        {
            continue;
        }
        if (!entry.is_optional) flags.bits |= FieldFlags.IS_REQUIRED.bits;
        if (entry.source.may_be_defined_above()) flags.bits |= FieldFlags.MAY_BE_DEFINED_ABOVE.bits;

        let types = entry.types;
        let declared_member_is_optional = false;
        if (!is_declared) {
            if (receiver := declared_this) {
                if (dm := find_declared_member(@TypeOf(file.queries.object_member_zero()), file, receiver, entry.name)) {
                    types = dm.types;
                    declared_member_is_optional = dm.is_optional;
                }
            }
        }

        const known = fields.findUnindexed(key);
        if (known == null && (flags.bits & FieldFlags.IS_PRIVATE.bits) == 0) {
            if (public_capacity == 0) continue;
            public_capacity -= 1;
        }

        let field = if (known != null) fields.get(known.?) else Field.default();
        if (known == null) field.key = key;
        field.flags.bits |= flags.bits;

        if (known == null) {
            let form = entry.form;
            if (!is_declared) {
                if (given_above := file.queries.find_form_given_above(shape, entry.name)) form = given_above;
            }
            if (form.is_read_only) field.form.bits |= FieldForm.IS_READ_ONLY.bits;
            if (form.is_not_enumerable) field.form.bits |= FieldForm.IS_NOT_ENUMERABLE.bits;
            if (form.is_not_configurable) field.form.bits |= FieldForm.IS_NOT_CONFIGURABLE.bits;
        }

        if (known == null || types.written.written() != null) {
            if (is_declared) {
                const declared = create_position_of_declared_field(file, home, types);
                const says_nothing = home == file.file
                    && declared.ty.raw == TypeTable.ANYTHING.raw
                    && types.written.written() == null;
                let drawn = declared;
                if (says_nothing) {
                    let expected = create_position_from_later_stores(file, shape, entry);
                    if (!ir_declared.declaredTypeIsExpected(expected)) {
                        const checked = file.queries.what_uses_of_field_say(shape, entry);
                        let use_types = types;
                        use_types.checked = checked;
                        expected = file.create_expected_position(use_types, false);
                    }
                    if (names_built_in_classes_alone(file, expected)) {
                        drawn = expected;
                        drawn.ty = without_contents_that_are_never(allocator, file, expected.ty)?;
                    }
                }
                field.declared = drawn;
            } else if (home == file.file && types.written.written() == null) {
                const admits_records = stores_value_of_its_file(file, entry.source, mods);
                let expected = file.create_expected_position(types, admits_records);
                if (!ir_declared.declaredTypeIsExpected(expected)) {
                    if (default_expr := find_default_of_store(file, entry.source)) {
                        const checked = file.queries.expression_type(default_expr);
                        let def_types = types;
                        def_types.checked = checked;
                        expected = file.create_expected_position(def_types, false);
                    }
                }
                if (!ir_declared.declaredTypeIsExpected(expected)) {
                    if (call_expr := find_call_of_store(file, entry.source)) {
                        const checked = file.queries.predicted_expression_type(call_expr);
                        let call_types = types;
                        call_types.checked = checked;
                        expected = file.create_expected_position(call_types, false);
                    }
                }
                if (says_nullish_alone(file, expected)) {
                    const later = create_position_from_later_stores(file, shape, entry);
                    if (ir_declared.declaredTypeIsExpected(later)) expected = later;
                }
                let is_drawn_from_use = false;
                if (!ir_declared.declaredTypeIsExpected(expected)) {
                    const checked = file.queries.what_uses_of_field_say(shape, entry);
                    let use_types = types;
                    use_types.checked = checked;
                    expected = file.create_expected_position(use_types, false);
                    is_drawn_from_use = ir_declared.declaredTypeIsExpected(expected);
                }
                if (says_nullish_alone(file, expected)) {
                    const checked = file.queries.typed_array_in_named_fields_ok(shape, entry);
                    let named_types = types;
                    named_types.checked = checked;
                    const named_alike = file.create_expected_position(named_types, false);
                    if (ir_declared.declaredTypeIsExpected(named_alike)) expected = named_alike;
                }
                const keeps_parameter = !is_drawn_from_use && stores_name(file, entry.source);
                const names_kept_classes = names_built_in_classes_alone(file, expected)
                    || (keeps_parameter && names_only_program_classes(file, expected));
                if (names_kept_classes) {
                    let out_decl = expected;
                    out_decl.ty = without_contents_that_are_never(allocator, file, expected.ty)?;
                    if (!is_drawn_from_use) out_decl.flags.bits |= PositionFlags.IS_FROM_COMPILER.bits;
                    field.declared = out_decl;
                } else if (!is_drawn_from_use
                    && (names_layouts_alone(file, expected)
                        || (is_large && names_strings_alone(file, expected))))
                {
                    let out_decl = expected;
                    out_decl.flags.bits |= PositionFlags.IS_FROM_COMPILER.bits;
                    field.declared = out_decl;
                } else {
                    field.declared = find_inherited_expectation(allocator, file, shape, entry.name)?;
                }
            } else {
                field.declared = create_field_position(file, home, types);
            }
            if (declared_member_is_optional) field.declared = file.add_undefined(field.declared);
        }

        if (idx := known) {
            fields.replace(idx, field);
        } else {
            * = fields.add(field)?;
        }
    }
}

pub fn create_position_from_later_stores(file: auto, shape: auto, entry: auto): DeclaredType {
    const checked = file.queries.type_from_later_field_stores(shape, entry);
    let types = entry.types;
    types.checked = checked;
    const expected = file.create_expected_position(types, false);
    if (names_built_in_classes_alone(file, expected)) return expected;
    return ir_declared.declaredTypeUntyped();
}

/// `this.state = saved` in a subclass: the constructor above says what the field holds.
pub fn find_inherited_expectation(allocator: std.mem.Allocator, file: auto, shape: auto, name: auto): DeclaredType! {
    let silent = std.array_list.Managed(@TypeOf(shape.declaration)).init(allocator);
    defer silent.deinit();

    let above = file.queries.nearest_field_above(shape.declaration, name);
    let found = ir_declared.declaredTypeUntyped();
    while (cur := above) {
        if (known := file.get_expectation_at_or_above(cur.cls_decl, name)) {
            found = known;
            break;
        }
        silent.append(cur.cls_decl)?;
        const expected = file.create_expected_position(cur.types, false);
        if (names_layouts_alone(file, expected) || names_built_in_classes_alone(file, expected)) {
            let out_decl = expected;
            out_decl.ty = without_contents_that_are_never(allocator, file, expected.ty)?;
            out_decl.flags.bits |= PositionFlags.IS_FROM_COMPILER.bits;
            found = out_decl;
            break;
        }
        above = file.queries.nearest_field_above(cur.cls_decl, name);
    }
    for (cls_decl of silent.items) {
        file.put_expectation_at_or_above(cls_decl, name, found)?;
    }
    return found;
}

pub fn says_nullish_alone(file: auto, position: DeclaredType): bool {
    const said = file.fragment.types.get(position.ty);
    return !ir_declared.declaredTypeIsExpected(position)
        || ((said.primitives.bits & ir_type_constants.PRIMITIVES_NULLISH.bits) == said.primitives.bits
            && said.classes.len == 0
            && said.layouts.len == 0
            && said.functions.len == 0
            && said.builtins.len == 0);
}

pub fn names_built_in_classes_alone(file: auto, position: DeclaredType): bool {
    const said = file.fragment.types.get(position.ty);
    return ir_declared.declaredTypeIsExpected(position)
        && said.classes.len > 0
        && said.layouts.len == 0
        && said.functions.len == 0
        && (said.primitives.bits & ir_type_constants.PRIMITIVES_NULLISH.bits) == said.primitives.bits;
}

pub fn names_layouts_alone(file: auto, position: DeclaredType): bool {
    const said = file.fragment.types.get(position.ty);
    return ir_declared.declaredTypeIsExpected(position)
        && said.layouts.len > 0
        && said.classes.len == 0
        && said.builtins.len == 0
        && said.functions.len == 0
        && (said.primitives.bits & ir_type_constants.PRIMITIVES_NULLISH.bits) == said.primitives.bits;
}

/// `this.input = String(input)`, but no literal, to which anything may be assigned later.
pub fn names_strings_alone(file: auto, position: DeclaredType): bool {
    const said = file.fragment.types.get(position.ty);
    const has_string = (said.primitives.bits & Primitives.STRING.bits) != 0;
    const allowed = (said.primitives.bits & ir_type_constants.PRIMITIVES_NULLISH.bits) | Primitives.STRING.bits;
    return ir_declared.declaredTypeIsExpected(position)
        && has_string
        && allowed == said.primitives.bits
        && said.layouts.len == 0
        && said.classes.len == 0
        && said.builtins.len == 0
        && said.functions.len == 0;
}

pub fn names_only_program_classes(file: auto, position: DeclaredType): bool {
    const said = file.fragment.types.get(position.ty);
    return ir_declared.declaredTypeIsExpected(position)
        && said.classes.len == 0
        && said.layouts.len > 0
        && said.functions.len == 0
        && (said.primitives.bits & ir_type_constants.PRIMITIVES_NULLISH.bits) == said.primitives.bits;
}

pub fn without_contents_that_are_never(allocator: std.mem.Allocator, file: auto, ty: TypeId): TypeId! {
    let found = std.AutoHashMap(u32, TypeId).init(allocator);
    defer found.deinit();
    return find_without_contents_that_are_never(allocator, file, ty, &found);
}

pub fn find_without_contents_that_are_never(
    allocator: std.mem.Allocator,
    file: auto,
    ty: TypeId,
    found: *std.AutoHashMap(u32, TypeId),
): TypeId! {
    const said = file.fragment.types.get(ty);
    let any_contents = false;
    for (part of said.classes) {
        if (part.contents.len > 0) {
            any_contents = true;
            break;
        }
    }
    if (!any_contents) return ty;
    if (answer := found.get(ty.raw)) return answer;

    let rebuilt = file.fragment.types.clone_type(allocator, said)?;
    let is_changed = false;
    for (*part of rebuilt.classes.items) {
        for (*held of part.contents.items) {
            let said_of_contents: TypeId = undefined;
            if (held.raw == TypeTable.NEVER.raw) {
                said_of_contents = TypeTable.ANYTHING;
            } else {
                said_of_contents = find_without_contents_that_are_never(allocator, file, held.*, found)?;
            }
            if (said_of_contents.raw != held.raw) is_changed = true;
            held.* = said_of_contents;
        }
    }
    let answer = ty;
    if (is_changed) {
        answer = file.fragment.types.intern(move rebuilt)?;
    } else {
        rebuilt.deinit();
    }
    found.put(ty.raw, answer)?;
    return answer;
}

pub fn find_value_of_store(file: auto, source: auto): ExprId? {
    let store: ExprId = EXPR_NONE;
    switch (source) { .ThisStore ts => store = ts.store, else => return null, }
    let assignment = store;
    let store_is_assign = false;
    switch (file.hir.exprAt(store).kind) { .Assign => store_is_assign = true, else => {} }
    if (!store_is_assign) {
        switch (file.bound.parent_of_expr(store)) { .Expr parent => assignment = parent, else => {} }
    }
    switch (file.hir.exprAt(assignment).kind) {
        .Assign assign => {
            if (assign.op == null) return assign.value;
            return null;
        }
        else => return null,
    }
}

pub fn find_last_value_of_store(file: auto, source: auto): ExprId? {
    const val_opt = find_value_of_store(file, source);
    if (val_opt == null) return null;
    let value = val_opt.?;
    while (true) {
        switch (file.hir.exprAt(value).kind) {
            .Assign assign => {
                if (assign.op != null) break;
                value = assign.value;
            }
            else => break,
        }
    }
    return value;
}

/// `this.startPlace = this.endPlace = this.findPlace()`
pub fn find_call_of_store(file: auto, source: auto): ExprId? {
    const val_opt = find_last_value_of_store(file, source);
    if (val_opt == null) return null;
    const value = val_opt.?;
    switch (file.hir.exprAt(value).kind) { .Call => return value, else => return null, }
}

/// `this.options = options = readOptions(options)`, where the file declares `readOptions`.
pub fn stores_value_of_its_file(file: auto, source: auto, mods: auto): bool {
    if (value := find_last_value_of_store(file, source)) {
        return mods.positions.is_made_by_its_file(file.hir, file.bound, value);
    }
    return false;
}

/// A parameter, most likely one with a default: what the constructor makes itself is followed.
pub fn stores_name(file: auto, source: auto): bool {
    if (value := find_value_of_store(file, source)) {
        switch (file.hir.exprAt(value).kind) { .Ident => return true, else => return false, }
    }
    return false;
}

pub fn find_default_of_store(file: auto, source: auto): ExprId? {
    const val_opt = find_value_of_store(file, source);
    if (val_opt == null) return null;
    switch (file.hir.exprAt(val_opt.?).kind) {
        .Binary bin => {
            if (bin.op == .Or || bin.op == .Nullish) return bin.right;
            return null;
        }
        else => return null,
    }
}

pub fn find_layout_of_parent(file: auto, parent: auto, mods: auto): LayoutId? {
    switch (parent) {
        .Declared decl => {
            switch (decl) {
                .Class parent_cls => return file.class_layout(parent_cls),
                .Function parent_fn => return declare_constructor_function_layout(file, parent_fn, mods),
            }
        }
        .Library lib_parent => return file.fragment.declare_layout(LayoutKey{ Library: lib_parent }),
    }
}

pub fn find_layout_of_written_type(file: auto, ty: CheckerTypeId): LayoutId? {
    const shape_opt = file.queries.type_shape_opt(ty);
    if (shape_opt == null) return null;
    switch (shape_opt.?.kind) {
        .Object => return file.object_type_layout(ty),
        .Class cls => return file.class_layout(cls),
        .ClassConstructor => return null,
        else => return null,
    }
}

pub fn set_field_origins(file: auto, fields: []Field, supertypes: []const LayoutId) {
    for (*field of fields) {
        if (field.key == null) continue;
        if ((field.flags.bits & FieldFlags.IS_PRIVATE.bits) != 0) continue;
        const key = field.key.?;
        for (supertype of supertypes) {
            file.make_positions_of_fields(supertype);
            if (origin_field := file.find_field(supertype, key)) {
                field.origin_layout = supertype;
                field.origin_field = origin_field;
                break;
            }
        }
    }
}

pub fn record_type_arguments_of_base(file: auto, cls: ClassRef, base: ClassRef) {
    for (inherited of file.queries.base_types_of_class_slice(cls)) {
        if (pairs := file.queries.class_type_arguments_opt(base, inherited)) file.record_type_arguments(pairs);
    }
}

pub fn record_type_arguments_of_class_types(allocator: std.mem.Allocator, file: auto)! {
    let recorded = std.AutoHashMap(ClassTypePair, void).init(allocator);
    defer recorded.deinit();

    while (!file.layouts.class_types.items.len == 0) {
        let pending = std.array_list.Managed(ClassTypePair).init(allocator);
        defer pending.deinit();
        pending.appendSlice(file.layouts.class_types.items)?;
        file.layouts.class_types.clearRetainingCapacity();

        for (pair of pending.items) {
            const gop = recorded.getOrPut(pair)?;
            if (!gop.found_existing) {
                if (arg_pairs := file.queries.class_type_arguments_opt(pair.cls, pair.ty)) {
                    file.record_type_arguments(arg_pairs);
                }
            }
        }
    }
}

pub fn record_heritage_flows(allocator: std.mem.Allocator, file: auto, cls: ClassRef, base_opt: ClassRef?)! {
    if (base := base_opt) {
        const derived_type = file.find_class_function_type(cls);
        const base_type = file.find_class_function_type(base);
        file.fragment.add_function_type_edge(derived_type, base_type);
        record_type_arguments_of_base(file, cls, base);
    }
    const instance_opt = file.queries.declared_class_type_opt(cls);
    if (instance_opt == null) return;
    const instance = instance_opt.?;

    const hir = file.hir;
    let inherited = std.array_list.Managed(CheckerTypeId).init(allocator);
    defer inherited.deinit();

    if (base := base_opt) {
        if (base_ty := file.queries.declared_class_type_opt(base)) file.record_base_class_flow(instance, base_ty);
    } else {
        for (ty of file.queries.base_types_of_class_slice(cls)) {
            inherited.append(ty)?;
        }
    }
    let impl_it = hir.ids(hir.classAt(cls.cls).implements);
    while (node := impl_it.next()) {
        if (written := file.queries.written_type(node).written()) inherited.append(written)?;
    }
    for (ty of inherited.items) {
        file.record_heritage_flow(instance, ty);
    }
}

pub fn is_stored_as_property(file: auto, function: FnId): bool {
    let expression: ExprId = EXPR_NONE;
    switch (file.bound.fnInfo(function).owner) { .Expr expr => expression = expr, else => return false, }
    switch (file.bound.parent_of_expr(expression)) {
        .Prop => return true,
        .Expr parent => {
            switch (file.hir.exprAt(parent).kind) {
                .Assign assign => {
                    if (assign.op != null || assign.value != expression) return false;
                    switch (file.hir.exprAt(assign.target).kind) { .Dot, .Index => return true, else => return false, }
                }
                else => return false,
            }
        }
        else => return false,
    }
}

pub fn find_declared_this_layout(file: auto, function: FunctionRef): LayoutId? {
    if (is_stored_as_property(file, function.function)) return null;
    const signature = file.queries.function_signature(function);
    const ty_opt = signature.this_type.written.written();
    if (ty_opt == null) return null;
    return find_layout_of_written_type(file, ty_opt.?);
}

pub fn define_constructor_function_layout(
    allocator: std.mem.Allocator,
    file: auto,
    layout: LayoutId,
    function: FunctionRef,
    constructor: FunctionId?,
    mods: auto,
)! {
    const node = file.hir.fnAt(function.function);
    const declared_this = find_declared_this_layout(file, function);
    let supertypes = SupertypesList.init(allocator);
    defer supertypes.~init();
    if (dt := declared_this) if (dt.raw != layout.raw) supertypes.pushUnique(dt)?;

    const own = mods.layouts.own_fields(file, layout);
    let fields = std.array_list.Managed(Field).init(allocator);
    defer fields.deinit();
    fields.appendSlice(own.asSlice())?;
    set_field_origins(file, fields.items, supertypes.items.items);

    let base: LayoutId? = null;
    if (parent := file.queries.constructor_function_parent(function)) {
        if (parent_layout := find_layout_of_parent(file, parent, mods)) {
            if (parent_layout.raw != layout.raw) base = parent_layout;
        }
    }

    let flags = LayoutFlags.IS_CONSTRUCTOR_FUNCTION;
    if (base == null) {
        if (unknown_parent := file.queries.unknown_parent_of_function(function)) {
            flags.bits |= LayoutFlags.HAS_HERITAGE.bits;
            note_names_of_heir(file, layout, file.class_decl_function(function), unknown_parent, mods);
        }
    }

    let definition = Layout.default();
    definition.kind = LayoutKind.Instance;
    if (file.shows_own_name(function.function)) definition.name = file.intern_own_name(function.function);
    definition.module = file.module_id();
    definition.position = node.start;
    definition.base = base;
    definition.constructor = constructor;
    definition.fields = fields.items;
    definition.flags = flags;
    file.fragment.define_layout(layout, definition);

    for (supertype of supertypes.items.items) {
        file.add_conversion(layout, supertype);
    }
}

/// The names speak for the class that the heir is below.
pub fn note_names_of_heir(file: auto, heir: LayoutId, cls_decl: auto, parent: auto, mods: auto) {
    for (atom_name of file.queries.names_used_off_instances(cls_decl)) {
        const key = file.name_key(atom_name);
        if (mods.layouts.can_be_field(file, key)) file.fragment.note_name_of_heir_parts(heir, parent, key);
    }
}

pub fn declare_constructor_function_layout(file: auto, function: FunctionRef, mods: auto): LayoutId? {
    const node = file.queries.files().hir(function.file).fnAt(function.function);
    if ((node.kind != .Decl && node.kind != .Expr)
        || !mods.hir.has_body(node)
        || node.flags.isAsync()
        || node.flags.isGenerator())
    {
        return null;
    }
    if (file.queries.constructor_function_shape(function) == null) return null;
    // `this` of such a body is the exports of its module.
    const wrapped = file.inputs.modules.wrapped();
    if (cb := wrapped.of_callback(function.file, function.function)) if (cb.reads_this) return null;
    if (function.file == file.file) {
        if (form := mods.module_mod.library_function_form(file, function.function)) {
            if (form == .Method || form == .NakedConstructor) return null;
        }
    }
    const key = LayoutKey{
        ConstructorFunction: .{
            .file = function.file,
            .function = function.function,
        },
    };
    return file.fragment.declare_layout(key);
}

pub fn constructor_function_layout(allocator: std.mem.Allocator, file: auto, function: FunctionRef, mods: auto): (LayoutId?)! {
    const layout_opt = declare_constructor_function_layout(file, function, mods);
    if (layout_opt == null) return null;
    const layout = layout_opt.?;
    if (function.file == file.file && !file.fragment.is_layout_defined(layout)) {
        const is_never_made = file.decisions().is_dead_function(function.function)
            || mods.known_call.is_left_out(file, file.file, function.function);
        let constructor: FunctionId? = null;
        if (!is_never_made) {
            const fn_key = FunctionKey{
                Source: .{
                    .file = function.file,
                    .function = function.function,
                },
            };
            constructor = file.reference_function(fn_key);
        }
        define_constructor_function_layout(allocator, file, layout, function, constructor, mods)?;
    }
    return layout;
}

pub fn find_field_key(file: auto, owner: LayoutId, home: FileId, entry: auto, mods: auto): FieldKeyAndFlags? {
    switch (entry.name) {
        .String name => {
            const key = file.name_key(name);
            if (!mods.layouts.can_be_field(file, key)) return null;
            return FieldKeyAndFlags{
                key: key,
                flags: FieldFlags{ bits: 0 },
            };
        }
        .Private name => {
            let text: StringId = undefined;
            switch (entry.source) {
                .Member member => text = file.intern_private_name_of_member(home, member, name),
                else => text = file.intern_bytes(mods.atom.written_name(file.queries.atom_bytes(name))),
            }
            return FieldKeyAndFlags{ key: private_key_of_text(file, owner, text), flags: FieldFlags.IS_PRIVATE };
        }
        .Symbol name => {
            const key_opt = file.created_symbol_key(name);
            if (key_opt == null) return null;
            return FieldKeyAndFlags{
                key: key_opt.?,
                flags: FieldFlags{ bits: 0 },
            };
        }
    }
}

pub fn compute_class_fields(allocator: std.mem.Allocator, file: auto, layout: LayoutId, cls: ClassRef, mods: auto): OwnFields! {
    const files = file.queries.files();
    const hir = files.hir(cls.file);
    const bound = files.bound(cls.file);
    const shape = file.queries.class_shape(cls);
    const home = cls.file;

    let fields = OwnFields.init(allocator);
    errdefer fields.~init();

    if (mods.class_mod.has_instance_brand(hir, bound, cls.cls)) add_brand(allocator, file, &fields, layout, cls, mods)?;

    const filter = FieldFilter{ use_class_layout: true, cls: cls.cls, first: null };

    let accessor_count: usize = 0;
    let mem_it = mods.class_mod.runtime_members(hir, cls.cls);
    while (member := mem_it.next()) {
        if (is_instance_auto_accessor(hir, member, mods)
            && is_stored_in(hir, cls.cls, member, null, mods))
        {
            accessor_count += 1;
        }
    }

    const written_private_field_count = fields.asSlice().len
        + count_private_fields(hir, cls.cls, shape, null, mods)
        + accessor_count;
    const limit = file.inputs.limits.get(LimitId.FieldsInKeyOrder);
    let states = file.private_state_fields_class(allocator, layout, home, cls.cls)?;
    defer states.deinit();

    const state_cap: usize = @intCast(limit -| @as(u64, @intCast(written_private_field_count)));
    if (states.items.len > state_cap) states.shrinkRetainingCapacity(state_cap);
    const private_field_count = written_private_field_count + states.items.len;
    const public_capacity = limit -| @as(u64, @intCast(private_field_count));

    add_named_fields(allocator, file, &fields, home, layout, shape, null, public_capacity, filter, mods)?;
    add_accessor_storages(allocator, file, &fields, layout, cls, null, mods)?;
    for (state of states.items) {
        * = fields.add(state)?;
    }
    fields.finish();
    return fields;
}

pub fn compute_more_private_fields(
    allocator: std.mem.Allocator,
    file: auto,
    layout: LayoutId,
    cls: ClassRef,
    first: MemberId,
    mods: auto,
): OwnFields! {
    const shape = file.queries.class_shape(cls);
    let fields = OwnFields.init(allocator);
    errdefer fields.~init();

    add_brand(allocator, file, &fields, layout, cls, mods)?;
    const filter = FieldFilter{ use_class_layout: true, cls: cls.cls, first: first };
    add_named_fields(allocator, file, &fields, cls.file, layout, shape, null, 0, filter, mods)?;
    add_accessor_storages(allocator, file, &fields, layout, cls, first, mods)?;
    fields.finish();
    return fields;
}

pub fn add_brand(allocator: std.mem.Allocator, file: auto, fields: *OwnFields, layout: LayoutId, cls: ClassRef, mods: auto)! {
    const files = file.queries.files();
    const hir = files.hir(cls.file);
    const bound = files.bound(cls.file);
    const token_type = ir_types.typeOpaque(allocator, OpaqueKind.ClassToken);
    const token = file.fragment.types.intern(move token_type)?;

    let brand_flags: u32 = FieldFlags.IS_REQUIRED.bits
        | FieldFlags.IS_PRIVATE.bits
        | FieldFlags.IS_HIDDEN.bits
        | FieldFlags.IS_BRAND.bits
        | FieldFlags.IS_IMMUTABLE.bits;
    if (mods.class_mod.brand_is_of_methods(hir, bound, cls.cls)) brand_flags |= FieldFlags.IS_BRAND_OF_METHODS.bits;

    let brand_field = Field.default();
    brand_field.key = hidden_key(file, layout, "class brand");
    brand_field.declared = ir_declared.declaredTypeFromCompiler(token);
    brand_field.flags = FieldFlags{ bits: brand_flags };
    * = fields.add(brand_field)?;
}

pub fn add_accessor_storages(
    allocator: std.mem.Allocator,
    file: auto,
    fields: *OwnFields,
    layout: LayoutId,
    cls: ClassRef,
    first: MemberId?,
    mods: auto,
)! {
    const home = cls.file;
    const hir = file.queries.files().hir(home);
    const shape = file.queries.class_shape(cls);

    let mem_it = mods.class_mod.runtime_members(hir, cls.cls);
    while (member := mem_it.next()) {
        if (!is_instance_auto_accessor(hir, member, mods)) continue;
        if (!is_stored_in(hir, cls.cls, member, first, mods)) continue;

        let flags: u32 = FieldFlags.IS_REQUIRED.bits | FieldFlags.IS_PRIVATE.bits;
        let key: PropertyKeyId = undefined;
        switch (hir.runtime_member_key(member)) {
            .Private name => {
                const text = file.intern_private_name_of_member(home, member, name);
                key = private_key_of_text(file, layout, text);
            }
            .None, .Name, .Computed => {
                let buf: [32]u8 = undefined;
                const offset = member - hir.classAt(cls.cls).members.start;
                const text = std.fmt.bufPrint(&buf, "#{d}", .{offset}) catch "#0";
                key = hidden_key(file, layout, text);
                const is_in_weak_map = mods.class_mod.has_decorators(hir, hir.memberAt(member).modifiers)
                    && !(hir.has_typescript_semantics() && hir.legacy_decorators);
                if (is_in_weak_map) flags |= FieldFlags.IS_HIDDEN.bits;
            }
        }

        let declared = ir_declared.declaredTypeUntyped();
        for (entry of shape.members) {
            switch (entry.source) {
                .Member m => {
                    if (m == member) {
                        declared = create_field_position(file, home, entry.types);
                        break;
                    }
                }
                else => {}
            }
        }

        let storage = Field.default();
        storage.key = key;
        storage.declared = declared;
        storage.flags = FieldFlags{ bits: flags };
        fields.addAccessorStorage(member, storage)?;
    }
    * = allocator;
}

pub fn compute_constructor_function_fields(
    allocator: std.mem.Allocator,
    file: auto,
    function: FunctionRef,
    mods: auto,
): OwnFields! {
    let fields = OwnFields.init(allocator);
    errdefer fields.~init();

    const shape_opt = file.queries.constructor_function_shape(function);
    if (shape_opt == null) return fields;
    const shape = shape_opt.?;

    const key = LayoutKey{
        ConstructorFunction: .{
            .file = function.file,
            .function = function.function,
        },
    };
    const home = function.file;
    const layout = file.fragment.declare_layout(key);
    const limit = file.inputs.limits.get(LimitId.FieldsInKeyOrder);
    const declared_this = find_declared_this_type(file, function);

    let states = file.private_state_fields_function(allocator, layout, home, function.function)?;
    defer states.deinit();
    const limit_usize: usize = @intCast(limit);
    if (states.items.len > limit_usize) states.shrinkRetainingCapacity(limit_usize);
    const public_capacity = limit - @as(u64, @intCast(states.items.len));

    const filter = FieldFilter{ use_class_layout: false, cls: 0, first: null };
    add_named_fields(allocator, file, &fields, home, layout, shape, declared_this, public_capacity, filter, mods)?;
    for (state of states.items) {
        * = fields.add(state)?;
    }
    fields.finish();
    return fields;
}

pub fn find_base_class(file: auto, derived: ClassRef): ClassRef? {
    const ext = file.hir.classAt(derived.cls).extends_expr;
    if (ext == EXPR_NONE) return null;
    const ty_opt = file.queries.expression_type_opt(ext);
    if (ty_opt == null) return null;
    const shape_opt = file.queries.type_shape_opt(ty_opt.?);
    if (shape_opt == null) return null;

    switch (shape_opt.?.kind) {
        .ClassConstructor base => {
            if (!class_ref_eql(base, derived)) return base;
            return null;
        }
        else => {
            let base = file.queries.only_class_stored_in_variable(ext);
            if (base == null) base = find_class_exported_by_inner_module(file, ext);
            if (b := base) if (!class_ref_eql(b, derived)) return b;
            return null;
        }
    }
}

/// The class that a module of a bundle exports as a whole, where `heritage` holds the result of its require.
pub fn find_class_exported_by_inner_module(file: auto, heritage: ExprId): ClassRef? {
    const hir = file.hir;
    const bound = file.bound;
    const modules = file.inputs.modules;
    if (modules.wrapped().of_file(file.file).len == 0) return null;

    let followed: [16]SymbolId = undefined;
    let followed_len: usize = 0;
    let required = hir.skip_type_assertions(heritage);
    while (true) {
        switch (hir.exprAt(required).kind) { .Ident => {} else => break, }
        let symbol: SymbolId = 0;
        switch (bound.binding(required)) { .Symbol s => symbol = s, else => break, }
        let initializer: ExprId = EXPR_NONE;
        switch (bound.binding_initializer(hir, symbol)) { .Expression expr => initializer = expr, else => return null, }
        let seen = false;
        let i: usize = 0;
        while (i < followed_len) : (i += 1) {
            if (followed[i] == symbol) {
                seen = true;
                break;
            }
        }
        if (seen || followed_len >= followed.len) return null;
        followed[followed_len] = symbol;
        followed_len += 1;
        required = hir.skip_type_assertions(initializer);
    }

    const inner_opt = modules.wrapped().of_call(file.queries.files(), file.file, required);
    if (inner_opt == null) return null;
    const inner = inner_opt.?;
    if (inner.kind != .CommonJs) return null;

    const exported_opt = modules.commonjs().replacing_value_inner(file.file, inner.callback);
    if (exported_opt == null) return null;
    const exported = exported_opt.?;

    const ty_opt = file.queries.expression_type_opt(exported);
    if (ty_opt == null) return null;
    const shape_opt = file.queries.type_shape_opt(ty_opt.?);
    if (shape_opt == null) return null;
    switch (shape_opt.?.kind) {
        .ClassConstructor cls => return cls,
        else => return file.queries.only_class_stored_in_variable(exported),
    }
}

pub fn find_several_parents(allocator: std.mem.Allocator, file: auto, derived: ClassRef): std.array_list.Managed(ClassRef)! {
    let parents = std.array_list.Managed(ClassRef).init(allocator);
    errdefer parents.deinit();

    const ext = file.hir.classAt(derived.cls).extends_expr;
    if (ext == EXPR_NONE) return parents;
    const ty_opt = file.queries.predicted_expression_type_opt(ext);
    if (ty_opt == null) return parents;

    const most = MOST_PARENTS_THAT_A_CLASS_HAS_ROOM_FOR;
    if (shape := file.queries.type_shape_opt(ty_opt.?)) {
        switch (shape.kind) {
            .Union members => {
                for (member_ty of members) {
                    if (mem_shape := file.queries.type_shape_opt(member_ty)) {
                        switch (mem_shape.kind) {
                            .ClassConstructor parent => {
                                if (!class_ref_eql(parent, derived)) parents.append(parent)?;
                            }
                            else => {}
                        }
                    }
                }
                if (parents.items.len > most) parents.clearRetainingCapacity();
                return parents;
            }
            .ClassConstructor parent => {
                if (!class_ref_eql(parent, derived)) parents.append(parent)?;
                return parents;
            }
            .TypeVariable => {
                for (parent of file.queries.classes_handed_to_mixin(ext, most)) {
                    if (!class_ref_eql(parent, derived)) parents.append(parent)?;
                }
                return parents;
            }
            else => {}
        }
    }
    for (parent of file.queries.classes_stored_in_variable(ext, most)) {
        if (!class_ref_eql(parent, derived)) parents.append(parent)?;
    }
    return parents;
}

pub fn compute_static_fields(
    allocator: std.mem.Allocator,
    file: auto,
    layout: LayoutId,
    cls: ClassRef,
    known: KnownFunctionNames,
    mods: auto,
): std.array_list.Managed(StaticField)! {
    const hir = file.hir;
    const shape = file.queries.class_shape(cls);
    const plan = file.class_plan(cls.cls);

    let defined = std.AutoHashMap(MemberId, void).init(allocator);
    defer defined.deinit();
    for (element of plan.static_elements) {
        switch (element) { .Field fld => defined.put(fld.member, undefined)?, else => {} }
    }

    let static_fields = std.array_list.Managed(StaticField).init(allocator);
    errdefer static_fields.deinit();
    let keys = std.AutoHashMap(u32, void).init(allocator);
    defer keys.deinit();

    let fn_names = std.AutoHashMap(u64, void).init(allocator);
    defer fn_names.deinit();
    for (entry of shape.members) {
        if (entry.side == .Static && entry.kind != .Field) fn_names.put(entry.name.toHashKey(), undefined)?;
    }

    for (entry of shape.members) {
        if (entry.side != .Static || entry.kind != .Field) continue;
        if (fn_names.contains(entry.name.toHashKey())) continue;

        let node: MemberId = 0;
        switch (entry.source) {
            .Member n => {
                if (!defined.contains(n)) continue;
                node = n;
            }
            else => continue,
        }
        if (mods.class_mod.has_private_static_storage(hir, node)) continue;
        const key_flags_opt = find_field_key(file, layout, cls.file, entry, mods);
        if (key_flags_opt == null) continue;
        const key = key_flags_opt.?.key;

        const gop = keys.getOrPut(key.raw)?;
        if (!gop.found_existing) {
            const var_key = file.class_static_field_var_key(cls, node);
            static_fields.append(StaticField{ key: key, variable: file.ensure_variable(var_key) })?;
        }
    }

    let added = added_statics(allocator, file, cls, known, mods)?;
    defer added.deinit();
    for (property of added.items) {
        const key = file.name_key(file.bound.symbol(property).name);
        if (mods.layouts.can_be_field(file, key)) {
            const gop = keys.getOrPut(key.raw)?;
            if (!gop.found_existing) {
                const var_key = VariableKey{
                    AddedStatic: .{
                        .file = cls.file,
                        .id = property,
                    },
                };
                static_fields.append(StaticField{ key: key, variable: file.ensure_variable(var_key) })?;
            }
        }
    }
    return static_fields;
}

/// The names that plain assignments add to a class without heritage, in the order of the first
/// assignment of each. Until one has run the field is absent, as before its initializer.
pub fn added_statics(
    allocator: std.mem.Allocator,
    file: auto,
    cls: ClassRef,
    known: KnownFunctionNames,
    mods: auto,
): std.array_list.Managed(SymbolId)! {
    let out = std.array_list.Managed(SymbolId).init(allocator);
    errdefer out.deinit();

    if (cls.file != file.file || mods.class_mod.is_derived_class(file.hir, cls.cls)) return out;

    const owner = file.bound.classSymbol(cls.cls);
    let added = std.array_list.Managed(AddedStaticEntry).init(allocator);
    defer added.deinit();

    for (entry of file.bound.table(file.bound.symbol(owner).exports)) {
        const name = entry.name;
        const property = entry.symbol;
        const decls = file.bound.symbol(property).decls;
        if (decls.len == 0) continue;

        let first_expr: ExprId = EXPR_NONE;
        switch (decls[0]) { .Expando expr => first_expr = expr, else => continue, }
        let all_assigned = true;
        for (decl of decls) {
            switch (decl) {
                .Expando expr => {
                    switch (file.hir.exprAt(expr).kind) {
                        .Assign => {}
                        else => {
                            all_assigned = false;
                            break;
                        }
                    }
                }
                else => {
                    all_assigned = false;
                    break;
                }
            }
        }
        if (all_assigned && name != known.assignment_declaration && !is_name_of_functions(name, known)) {
            added.append(AddedStaticEntry{ first: first_expr, property: property })?;
        }
    }
    sort_added_statics(added.items);
    for (entry of added.items) {
        out.append(entry.property)?;
    }
    return out;
}

pub fn class_with_added_static(file: auto, property: SymbolId): ClassRef {
    const owner = file.bound.symbol(file.bound.symbol(property).parent);
    for (decl of owner.decls) {
        switch (decl) { .Class cls => return ClassRef{ file: file.file, cls: cls }, else => {} }
    }
    unreachable;
}

pub fn define_remaining_class_layouts(allocator: std.mem.Allocator, file: auto, known: KnownFunctionNames, mods: auto)! {
    const hir = file.hir;
    const bound = file.bound;

    const class_count: u32 = @intCast(hir.classesLen());
    let cls_idx: u32 = 0;
    while (cls_idx < class_count) : (cls_idx += 1) {
        const is_ambient = hir.classAt(cls_idx).flags.isAmbient();
        if (is_ambient
            || !bound.hasClassScope(cls_idx)
            || file.is_class_of_other_part(cls_idx))
        {
            continue;
        }
        const reference = ClassRef{ file: file.file, cls: cls_idx };
        const layout = file.class_layout(reference);
        if (!file.fragment.is_layout_defined(layout)) {
            const constructor = file.constructor_of_class_evaluated_elsewhere(cls_idx);
            * = define_class_layout(allocator, file, cls_idx, constructor, known, mods)?;
        }
    }

    const fn_count: u32 = @intCast(hir.fnsLen());
    let fn_idx: u32 = 0;
    while (fn_idx < fn_count) : (fn_idx += 1) {
        if (file.is_of_other_part(fn_idx)) continue;
        const reference = FunctionRef{ file: file.file, function: fn_idx };
        if (layout := declare_constructor_function_layout(file, reference, mods)) {
            if (!file.fragment.is_layout_defined(layout)) {
                define_constructor_function_layout(allocator, file, layout, reference, null, mods)?;
            }
        }
    }
}

pub fn private_key(file: auto, owner: LayoutId, name: PrivateNameId): PropertyKeyId {
    const text = file.intern_private_name(file.file, name);
    return private_key_of_text(file, owner, text);
}

pub fn private_state_key(file: auto, owner: LayoutId, home: FileId, state: SymbolId): PropertyKeyId {
    const text = file.intern_private_state_name(home, state);
    return private_key_of_text(file, owner, text);
}

pub fn class_position(node: auto): u32 {
    if (node.name != ATOM_NONE) return node.name_pos;
    return node.start;
}

pub fn is_stored_in(hir: auto, cls: ClassId, member: MemberId, first: MemberId?, mods: auto): bool {
    return mods.class_mod.find_first_of_more_private_names(hir, cls, member) == first;
}

pub fn is_of_layout(hir: auto, cls: ClassId, entry: auto, first: MemberId?, mods: auto): bool {
    switch (entry.name) {
        .Private => {
            switch (entry.source) {
                .Member member => return is_stored_in(hir, cls, member, first, mods),
                else => return first == null,
            }
        }
        else => return first == null,
    }
}

pub fn count_private_fields(hir: auto, cls: ClassId, shape: auto, first: MemberId?, mods: auto): usize {
    let count: usize = 0;
    for (entry of shape.members) {
        if (!is_of_layout(hir, cls, entry, first, mods)) continue;
        if (entry.side != .Instance || entry.kind != .Field) continue;
        switch (entry.name) {
            .Private => count += 1,
            .String, .Symbol => {}
        }
    }
    return count;
}

pub fn is_instance_auto_accessor(hir: auto, member: MemberId, mods: auto): bool {
    const node = hir.memberAt(member);
    return mods.class_mod.is_auto_accessor(hir, member)
        && !node.flags.isStatic()
        && !mods.class_mod.is_declaration_only(hir, member);
}

fn is_parent_class_defined(file: auto, constructor: FunctionId?, parent: ClassRef): bool {
    return constructor != null || file.has_module(parent.file);
}

pub fn define_class_layout(
    allocator: std.mem.Allocator,
    file: auto,
    cls: ClassId,
    constructor: FunctionId?,
    known: KnownFunctionNames,
    mods: auto,
): LayoutId! {
    const reference = ClassRef{ file: file.file, cls: cls };
    const layout = file.class_layout(reference);
    if (file.fragment.is_layout_defined(layout)) return layout;

    const node = file.hir.classAt(cls);
    const raw_base_class = find_base_class(file, reference);
    let is_parent_left_out = false;
    if (base_ref := raw_base_class) is_parent_left_out = !is_parent_class_defined(file, constructor, base_ref);
    const base_class: ClassRef? = if (is_parent_left_out) null else raw_base_class;

    let base: LayoutId? = null;
    if (b_cls := base_class) {
        base = file.class_layout(b_cls);
    } else if (!is_parent_left_out) {
        const is_of_program = file.source == .Program;
        if (parent := file.queries.class_parent(reference)) {
            let allow_parent = false;
            switch (parent) {
                .Declared decl => {
                    switch (decl) {
                        .Class p_cls => allow_parent = is_of_program && is_parent_class_defined(file, constructor, p_cls),
                        .Function p_fn => allow_parent = is_of_program || file.has_module(p_fn.file),
                    }
                }
                .Library => allow_parent = is_of_program,
            }
            if (allow_parent) base = find_layout_of_parent(file, parent, mods);
        }
    }
    if (b := base) if (b.raw == layout.raw) base = null;

    let supertypes = SupertypesList.init(allocator);
    defer supertypes.~init();
    if (b := base) supertypes.pushUnique(b)?;

    if (base == null && !is_parent_left_out) {
        let several = find_several_parents(allocator, file, reference)?;
        defer several.deinit();
        for (parent of several.items) {
            const parent_layout = file.class_layout(parent);
            if (is_parent_class_defined(file, constructor, parent)) supertypes.pushUnique(parent_layout)?;
        }
    }

    if (supertypes.items.items.len == 0) {
        if (unknown_parent := file.queries.unknown_parent_of_class(reference)) {
            note_names_of_heir(file, layout, file.class_decl_class(reference), unknown_parent, mods);
        }
    }

    let impl_it = file.hir.ids(node.implements);
    while (written := impl_it.next()) {
        if (ty := file.queries.written_type(written).written()) {
            if (implemented := find_layout_of_written_type(file, ty)) {
                if (implemented.raw != layout.raw) supertypes.pushUnique(implemented)?;
            }
        }
    }

    const own = mods.layouts.own_fields(file, layout);
    let fields = std.array_list.Managed(Field).init(allocator);
    defer fields.deinit();
    fields.appendSlice(own.asSlice())?;
    set_field_origins(file, fields.items, supertypes.items.items);

    const flags = if (mods.class_mod.is_derived_class(file.hir, cls))
        LayoutFlags.HAS_HERITAGE
    else
        LayoutFlags{ bits: 0 };

    let static_fields = compute_static_fields(allocator, file, layout, reference, known, mods)?;
    defer static_fields.deinit();

    let definition = Layout.default();
    definition.kind = LayoutKind.Instance;
    if (shows_own_class_name(file, cls)) definition.name = intern_class_name(file, cls);
    definition.module = file.module_id();
    definition.position = class_position(node);
    definition.base = base;
    definition.constructor = constructor;
    definition.fields = fields.items;
    definition.static_fields = static_fields.items;
    definition.flags = flags;
    file.fragment.define_layout(layout, definition);

    for (first of mods.class_mod.list_more_private_names(file.hir, cls)) {
        const more_layout = file.layout_of_more_private_names(reference, first);
        let more_def = Layout.default();
        more_def.kind = LayoutKind.Instance;
        more_def.module = file.module_id();
        more_def.position = class_position(node);
        more_def.fields = mods.layouts.own_fields(file, more_layout).asSlice();
        file.fragment.define_layout(more_layout, more_def);
    }

    for (supertype of supertypes.items.items) {
        file.add_conversion(layout, supertype);
    }
    record_heritage_flows(allocator, file, reference, base_class)?;
    return layout;
}
