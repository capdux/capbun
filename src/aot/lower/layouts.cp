// Source: bun-v1.5.0 src/aot/lower/layouts.rs | Eco: decouple

pub import birth_targets from "./layouts/birth_targets.cp";
pub import classes from "./layouts/classes.cp";
pub import containers from "./layouts/containers.cp";
pub import dictionaries from "./layouts/dictionaries.cp";
pub import namespace_literals from "./layouts/namespace_literals.cp";
pub import object_types from "./layouts/object_types.cp";
pub import own_fields_mod from "./layouts/own_fields.cp";
pub import reached from "./layouts/reached.cp";

import tables_mod from "./tables.cp";
import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";

pub const Places = tables_mod.Places;
pub const DeclaredType = ir_declared.DeclaredType;
pub const LimitId = ir_gen.LimitId;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const TypeId = ir_ids.TypeId;
pub const LayoutKey = ir_keys.LayoutKey;

pub const class_position = classes.class_position;
pub const define_class_layout = classes.define_class_layout;
pub const private_key = classes.private_key;
pub const private_state_key = classes.private_state_key;
pub const NamesCreatedOnExports = containers.NamesCreatedOnExports;
pub const ObjectTypeKey = object_types.ObjectTypeKey;
pub const DescribedNames = object_types.DescribedNames;
pub const HolderInProgress = object_types.HolderInProgress;
pub const ListedFields = object_types.ListedFields;
pub const SortedMember = object_types.SortedMember;
pub const KnownOrders = object_types.KnownOrders;
pub const can_be_field = object_types.can_be_field;
pub const OwnFields = own_fields_mod.OwnFields;

pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const ExprId = u32;
pub const FileId = u32;
pub const SymbolId = u32;

pub struct ClassRef {
    file: FileId,
    cls: u32,
}

pub struct LayoutTypePair {
    layout: LayoutId,
    ty: CheckerTypeId,
}

pub struct WrittenLiteralType {
    layout: LayoutId,
    ty: CheckerTypeId,
}

pub struct ClassTypeEntry {
    cls: ClassRef,
    ty: CheckerTypeId,
}

pub struct NamedTypeKey {
    layout: LayoutId,
    key: ObjectTypeKey,
}

pub struct FilePos {
    file: FileId,
    pos: u32,
}

pub struct NamedTypeValue {
    index: u32,
    location: FilePos?,
}

pub struct SupertypeEdge {
    sub: LayoutId,
    sup: LayoutId,
}

pub struct LayoutRange {
    layout: LayoutId,
    start: usize,
    end: usize,
}

pub struct LayoutState {
    allocator: std.mem.Allocator,
    places: Places,
    own_fields_list: std.array_list.Managed(OwnFields?),
    listed_fields_list: std.array_list.Managed(ListedFields?),
    source_types_list: std.array_list.Managed(std.array_list.Managed(CheckerTypeId)),
    types_of_layouts: std.AutoHashMap(LayoutTypePair, void),
    holder_in_progress: HolderInProgress?,
    holders: std.AutoHashMap(CheckerTypeId, CheckerTypeId),
    growing: std.AutoHashMap(LayoutId, void),
    sorted_members: std.AutoHashMap(CheckerTypeId, []const SortedMember),
    described_names: DescribedNames,
    dictionaries: std.AutoHashMap(CheckerTypeId, bool),
    literals: std.AutoHashMap(ExprId, LayoutId),
    written_types_of_literals: std.AutoHashMap(ExprId, WrittenLiteralType),
    literals_in_progress: std.array_list.Managed(ExprId),
    first_namespace_literals: std.AutoHashMap(ExprId, ExprId)?,
    literals_opened_at_once: std.AutoHashMap(ExprId, void),
    names_on_literals: std.AutoHashMap(ExprId, std.array_list.Managed(Atom))?,
    variables_that_leave_whole: std.AutoHashMap(SymbolId, void)?,
    class_types: std.array_list.Managed(ClassTypeEntry),
    layouts_seen_as_objects: std.AutoHashMap(LayoutId, void),
    types_seen_of_objects: std.AutoHashMap(TypeId, void),
    named_types: std.AutoHashMap(NamedTypeKey, NamedTypeValue),

    static fn init(allocator: std.mem.Allocator, move places: Places): LayoutState {
        return LayoutState{
            allocator: allocator,
            places: move places,
            own_fields_list: std.array_list.Managed(OwnFields?).init(allocator),
            listed_fields_list: std.array_list.Managed(ListedFields?).init(allocator),
            source_types_list: std.array_list.Managed(std.array_list.Managed(CheckerTypeId)).init(allocator),
            types_of_layouts: std.AutoHashMap(LayoutTypePair, void).init(allocator),
            holder_in_progress: null,
            holders: std.AutoHashMap(CheckerTypeId, CheckerTypeId).init(allocator),
            growing: std.AutoHashMap(LayoutId, void).init(allocator),
            sorted_members: std.AutoHashMap(CheckerTypeId, []const SortedMember).init(allocator),
            described_names: DescribedNames.init(allocator),
            dictionaries: std.AutoHashMap(CheckerTypeId, bool).init(allocator),
            literals: std.AutoHashMap(ExprId, LayoutId).init(allocator),
            written_types_of_literals: std.AutoHashMap(ExprId, WrittenLiteralType).init(allocator),
            literals_in_progress: std.array_list.Managed(ExprId).init(allocator),
            first_namespace_literals: null,
            literals_opened_at_once: std.AutoHashMap(ExprId, void).init(allocator),
            names_on_literals: null,
            variables_that_leave_whole: null,
            class_types: std.array_list.Managed(ClassTypeEntry).init(allocator),
            layouts_seen_as_objects: std.AutoHashMap(LayoutId, void).init(allocator),
            types_seen_of_objects: std.AutoHashMap(TypeId, void).init(allocator),
            named_types: std.AutoHashMap(NamedTypeKey, NamedTypeValue).init(allocator),
        };
    }

    ~init() {
        for (*slot of _.own_fields_list.items) { if (f := slot.*) { let mf = f; mf.~init(); } }
        _.own_fields_list.deinit();
        for (*slot of _.listed_fields_list.items) { if (f := slot.*) { let mf = f; mf.~init(); } }
        _.listed_fields_list.deinit();
        for (*list of _.source_types_list.items) list.deinit();
        _.source_types_list.deinit();
        _.types_of_layouts.deinit();
        _.holders.deinit();
        _.growing.deinit();
        _.sorted_members.deinit();
        _.dictionaries.deinit();
        _.literals.deinit();
        _.written_types_of_literals.deinit();
        _.literals_in_progress.deinit();
        if (m := _.first_namespace_literals) { let mm = m; mm.deinit(); }
        _.literals_opened_at_once.deinit();
        if (m := _.names_on_literals) {
            let mm = m;
            let it = mm.valueIterator();
            while (v := it.next()) v.deinit();
            mm.deinit();
        }
        if (m := _.variables_that_leave_whole) { let mm = m; mm.deinit(); }
        _.class_types.deinit();
        _.layouts_seen_as_objects.deinit();
        _.types_seen_of_objects.deinit();
        _.named_types.deinit();
    }

    fn into_places(move _): Places { return move _.places; }

    fn stored_fields(layout: LayoutId): OwnFields? {
        const place = _.places.find(layout.index()) ?? return null;
        if (place >= _.own_fields_list.items.len) return null;
        return _.own_fields_list.items[place];
    }

    fn has_stored_fields(layout: LayoutId): bool { return _.stored_fields(layout) != null; }

    fn store_fields(*_, layout: LayoutId, move fields: OwnFields): OwnFields! {
        const place = _.places.place(layout.index())?;
        while (_.own_fields_list.items.len <= place) _.own_fields_list.append(null)?;
        if (prev := _.own_fields_list.items[place]) { let mp = prev; mp.~init(); }
        _.own_fields_list.items[place] = move fields;
        return _.own_fields_list.items[place].?;
    }

    fn forget_fields(*_, layout: LayoutId) {
        if (place := _.places.find(layout.index())) {
            if (place < _.own_fields_list.items.len) {
                if (prev := _.own_fields_list.items[place]) {
                    let mp = prev;
                    mp.~init();
                    _.own_fields_list.items[place] = null;
                }
            }
        }
    }

    fn stored_listed_fields(layout: LayoutId): ListedFields? {
        const place = _.places.find(layout.index()) ?? return null;
        if (place >= _.listed_fields_list.items.len) return null;
        return _.listed_fields_list.items[place];
    }

    fn source_types(layout: LayoutId): []const CheckerTypeId {
        const empty: [0]CheckerTypeId = undefined;
        const place = _.places.find(layout.index()) ?? return empty[0..0];
        if (place >= _.source_types_list.items.len) return empty[0..0];
        return _.source_types_list.items[place].items;
    }

    fn is_growing(layout: LayoutId): bool { return _.growing.contains(layout); }

    fn mark_growing(*_, layout: LayoutId)! {
        const gop = _.growing.getOrPut(layout)?;
        if (!gop.found_existing) _.forget_fields(layout);
    }

    fn add_source_type(*_, layout: LayoutId, ty: CheckerTypeId): bool! {
        const gop = _.types_of_layouts.getOrPut(LayoutTypePair{ layout: layout, ty: ty })?;
        if (gop.found_existing) return false;
        const place = _.places.place(layout.index())?;
        while (_.source_types_list.items.len <= place) {
            _.source_types_list.append(std.array_list.Managed(CheckerTypeId).init(_.allocator))?;
        }
        _.source_types_list.items[place].append(ty)?;
        _.forget_fields(layout);
        return true;
    }
}

pub fn add_conversion(file: auto, source: LayoutId, target: LayoutId) {
    file.layouts.layouts_seen_as_objects.put(target, {}) catch unreachable;
    file.fragment.add_supertype(source, target);
}

pub fn note_layout_of_objects(file: auto, layout: LayoutId) {
    file.layouts.layouts_seen_as_objects.put(layout, {}) catch unreachable;
}

pub fn note_layouts_of_objects(file: auto, ty: TypeId) {
    const gop = file.layouts.types_seen_of_objects.getOrPut(ty) catch unreachable;
    if (!gop.found_existing) {
        for (named of file.fragment.types.get(ty).layouts) {
            file.layouts.layouts_seen_as_objects.put(named, {}) catch unreachable;
        }
    }
}

pub fn class_layout(file: auto, cls: ClassRef): LayoutId {
    return file.fragment.declare_layout(LayoutKey{ Class: cls });
}

pub fn class_type_layout(file: auto, cls: ClassRef, ty: CheckerTypeId): LayoutId {
    file.layouts.class_types.append(ClassTypeEntry{ cls: cls, ty: ty }) catch unreachable;
    return class_layout(file, cls);
}

pub fn find_field(file: auto, layout: LayoutId, key: PropertyKeyId): u32? {
    if (listed := find_fields_without_types(file, layout)) {
        return listed.find(file, key);
    }
    const fields = own_fields(file, layout);
    return fields.find(key);
}

fn find_fields_without_types(file: auto, layout: LayoutId): ListedFields? {
    if (file.layouts.has_stored_fields(layout)) return null;
    return switch (file.fragment.layout_key(layout)) {
        .ObjectType => file.list_fields(layout),
        else => null,
    };
}

pub fn field_position(file: auto, layout: LayoutId, field: u32): DeclaredType {
    if (listed := find_fields_without_types(file, layout)) {
        return file.listed_field_position(layout, listed, field);
    }
    return own_fields(file, layout).get(field).declared;
}

pub fn note_what_is_built(file: auto, ty: TypeId, limit: LimitId) {
    const layouts_opt = file.collect_reached_layouts(ty, limit, true);
    if (layouts_opt == null) {
        return;
    }
    for (layout of layouts_opt.?) {
        file.fragment.note_allocation(layout);
        if (listed := file.list_fields_without_unions(layout)) {
            for (key of listed.keys()) {
                note_key_of_parsed_object(file, key);
            }
            continue;
        }
        const fields = own_fields(file, layout);
        for (field of fields.as_slice()) {
            if (key := field.key) {
                note_key_of_parsed_object(file, key);
            }
        }
    }
}

fn note_key_of_parsed_object(file: auto, key: PropertyKeyId) {
    if (file.inputs.options.obfuscates) {
        file.fragment.note_key_written_by_parser(key);
    } else {
        file.fragment.note_write(key);
    }
}

pub fn define_remaining_layouts(file: auto) {
    file.record_type_arguments_of_class_types();
    file.define_remaining_class_layouts();
    const mentioned_count = file.fragment.end_layouts_of_code();
    let index: usize = 0;
    while (index < mentioned_count) : (index += 1) {
        const layout = file.fragment.layouts_named_in_file()[index];
        switch (file.fragment.layout_key(layout)) {
            .Container symbol => {
                if (symbol.file == file.file && !file.fragment.is_layout_defined(layout)) {
                    file.define_container_layout(layout, symbol);
                }
            }
            .ObjectType, .Class, .ConstructorFunction, .Library, .UntypedLiteral,
            .CreatedObject, .PrototypeMaker, .Environment, .ModuleInstance,
            .MorePrivateNames => {}
        }
    }
    define_object_types(file);
}

fn edge_less_than(ctx: void, a: SupertypeEdge, b: SupertypeEdge): bool {
    * = ctx;
    if (a.sub.to_word() != b.sub.to_word()) {
        return a.sub.to_word() < b.sub.to_word();
    }
    return a.sup.to_word() < b.sup.to_word();
}

fn find_layouts_of_objects(allocator: std.mem.Allocator, file: auto): std.AutoHashMap(LayoutId, void)! {
    let found = std.AutoHashMap(LayoutId, void).init(allocator);
    let seen_it = file.layouts.layouts_seen_as_objects.keyIterator();
    while (k := seen_it.next()) {
        found.put(k.*, {})?;
    }
    for (alloc_layout of file.fragment.allocated_layouts()) {
        found.put(alloc_layout, {})?;
    }
    for (conv of file.fragment.family_facts.conversions.items) {
        for (l of file.fragment.types.get(conv.target).layouts) {
            found.put(l, {})?;
        }
    }
    const raw_edges = file.fragment.supertype_edges();
    if (raw_edges.len == 0) {
        return found;
    }
    let edges = std.array_list.Managed(SupertypeEdge).init(allocator);
    defer edges.deinit();
    for (e of raw_edges) {
        edges.append(SupertypeEdge{ sub: e.sub, sup: e.sup })?;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SupertypeEdge, edges.items, empty_ctx, edge_less_than);

    let pending = std.array_list.Managed(LayoutId).init(allocator);
    defer pending.deinit();
    let f_it = found.keyIterator();
    while (k := f_it.next()) {
        pending.append(k.*)?;
    }
    while (pending.items.len > 0) {
        const layout = pending.pop().?;
        let lo: usize = 0;
        let hi: usize = edges.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (edges.items[mid].sub.to_word() < layout.to_word()) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        let pos = lo;
        while (pos < edges.items.len && edges.items[pos].sub.to_word() == layout.to_word()) : (pos += 1) {
            const supertype = edges.items[pos].sup;
            const gop = found.getOrPut(supertype)?;
            if (!gop.found_existing) {
                pending.append(supertype)?;
            }
        }
    }
    return found;
}

fn define_object_types(file: auto) {
    let types = std.array_list.Managed(CheckerTypeId).init(file.layouts.allocator);
    defer types.deinit();
    let types_of_layouts = std.array_list.Managed(LayoutRange).init(file.layouts.allocator);
    defer types_of_layouts.deinit();
    for (layout of file.fragment.layouts_named_in_file()) {
        if (file.fragment.layout_key(layout) != .ObjectType) {
            continue;
        }
        const start = types.items.len;
        types.appendSlice(file.layouts.source_types(layout)) catch unreachable;
        if (start < types.items.len) {
            types_of_layouts.append(LayoutRange{ layout: layout, start: start, end: types.items.len }) catch unreachable;
        }
    }
    if (types_of_layouts.items.len == 0) {
        return;
    }
    let layouts_of_objects = find_layouts_of_objects(file.layouts.allocator, file) catch unreachable;
    defer layouts_of_objects.deinit();
    for (entry of types_of_layouts.items) {
        const has_home = file.fragment.layout_key(entry.layout).home_file() != null;
        const slice = types.items[entry.start..entry.end];
        if (has_home || layouts_of_objects.contains(entry.layout)) {
            file.define_object_type_layout(entry.layout, slice);
            continue;
        }
        for (ty of slice) {
            file.define_names_of_type(entry.layout, ty);
        }
    }
}

pub fn own_fields(file: auto, layout: LayoutId): OwnFields {
    if (fields := file.layouts.stored_fields(layout)) return fields;
    const computed: OwnFields = switch (file.fragment.layout_key(layout)) {
        .Class cls => file.compute_class_fields(layout, cls),
        .ConstructorFunction func => file.compute_constructor_function_fields(func),
        .ObjectType => file.compute_object_type_fields(layout),
        .Container symbol => file.compute_container_fields(symbol),
        .MorePrivateNames mpn => file.compute_more_private_fields(layout, mpn.class, mpn.first),
        else => OwnFields.init(file.layouts.allocator),
    };
    return file.layouts.store_fields(layout, move computed) catch unreachable;
}
