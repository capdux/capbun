// Source: bun-v1.5.0 src/aot/link/united_layouts.rs | Eco: decouple

import ir_declared from "../ir/declared.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import ir_types from "../ir/types.cp";
import beside from "./beside.cp";
import grouped from "./grouped.cp";

pub const DeclaredType = ir_gen.DeclaredType;
pub const Field = ir_gen.Field;
pub const FieldFlags = ir_gen.FieldFlags;
pub const Layout = ir_gen.Layout;
pub const LayoutFlags = ir_gen.LayoutFlags;
pub const LayoutKind = ir_gen.LayoutKind;
pub const PositionFlags = ir_gen.PositionFlags;
pub const Primitives = ir_gen.Primitives;
pub const Type = ir_gen.Type;
pub const TypeFlags = ir_gen.TypeFlags;

pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const InParallel = ir_parallel.InParallel;
pub const Mapped = ir_declared.Mapped;
pub const TypeTable = ir_types.TypeTable;
pub const Grouped = grouped.Grouped;
pub const StepClockStub = beside.StepClockStub;

const LAYOUTS_IN_A_TASK: usize = 1024;
const UNITED_LAYOUTS_IN_A_TASK: usize = 64;

fn isDeclaredExpected(declared: DeclaredType): bool {
    return declared.flags.contains(PositionFlags.IS_EXPECTED);
}

fn unitePositions(first: DeclaredType, other: DeclaredType, ty: TypeId): DeclaredType {
    const mapped = if (isDeclaredExpected(first) || isDeclaredExpected(other))
        Mapped.expected(ty)
    else
        Mapped.checked(ty);
    const of_first = first.flags.bits & PositionFlags.IS_DECLARED_BY_DEPENDENCY.bits;
    let flags_bits = ((first.flags.bits & other.flags.bits) & ~PositionFlags.IS_EXPECTED.bits) | of_first;
    if (!mapped.is_checked) {
        flags_bits &= ~PositionFlags.IS_INT32_PROMISE.bits;
    }
    return ir_declared.declaredTypeNew(mapped, null, PositionFlags{ bits: flags_bits });
}

fn uniteSaidPositions(first: DeclaredType, others: []const DeclaredType, ty: TypeId): DeclaredType {
    let united = first;
    for (other of others) {
        united = unitePositions(united, other, ty);
    }
    return united;
}

union(enum) UnitedLayout {
    OfProgram: LayoutId,
    View: u32,
}

struct OpenPosition {
    members: std.array_list.Managed(TypeId),
    if_anything: DeclaredType,
    otherwise: DeclaredType,

    static fn new(
        allocator: std.mem.Allocator,
        first: DeclaredType,
        others: []const DeclaredType,
    ): OpenPosition! {
        let members = std.array_list.Managed(TypeId).init(allocator);
        errdefer members.deinit();
        members.ensureTotalCapacity(1 + others.len)?;
        members.appendAssumeCapacity(first.ty);
        for (other of others) {
            members.appendAssumeCapacity(other.ty);
        }
        sortTypeIds(members.items);
        dedupTypeIds(&members);
        return OpenPosition{
            members: move members,
            if_anything: uniteSaidPositions(first, others, TypeTable.ANYTHING),
            otherwise: uniteSaidPositions(first, others, TypeTable.NEVER),
        };
    }

    fn close(ty: TypeId): DeclaredType {
        if (ty.eql(TypeTable.ANYTHING)) {
            return _.if_anything;
        }
        let out = _.otherwise;
        out.ty = ty;
        return out;
    }

    ~init() {
        _.members.deinit();
    }
}

fn sortTypeIds(items: []TypeId) {
    const Ctx = struct {
        fn lessThan(c: @This(), a: TypeId, b: TypeId): bool {
            * = c;
            return a.toWord() < b.toWord();
        }
    };
    std.mem.sort(TypeId, items, Ctx{}, Ctx.lessThan);
}

fn dedupTypeIds(list: *std.array_list.Managed(TypeId)) {
    if (list.items.len <= 1) return;
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (!list.items[write - 1].eql(list.items[read])) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

struct OpenField {
    layout: UnitedLayout,
    field: u32,
    position: OpenPosition,

    ~init() {
        _.position.~init();
    }
}

struct UnionCacheEntry {
    members: std.array_list.Managed(TypeId),
    result: TypeId,

    ~init() {
        _.members.deinit();
    }
}

struct Unions {
    allocator: std.mem.Allocator,
    types: *TypeTable,
    known: std.array_list.Managed(UnionCacheEntry),

    static fn init(allocator: std.mem.Allocator, types: *TypeTable): Unions {
        return Unions{
            allocator: allocator,
            types: types,
            known: std.array_list.Managed(UnionCacheEntry).init(allocator),
        };
    }

    fn unite(*_, members: []const TypeId): TypeId! {
        for (entry of _.known.items) {
            if (typeSlicesEqual(entry.members.items, members)) {
                return entry.result;
            }
        }
        const ty = _.types.unionAll(members)?;
        let copy = std.array_list.Managed(TypeId).init(_.allocator);
        errdefer copy.deinit();
        copy.appendSlice(members)?;
        _.known.append(UnionCacheEntry{ members: move copy, result: ty })?;
        return ty;
    }

    ~init() {
        for (*entry of _.known.items) entry.~init();
        _.known.deinit();
    }
}

fn typeSlicesEqual(a: []const TypeId, b: []const TypeId): bool {
    if (a.len != b.len) return false;
    let idx: usize = 0;
    while (idx < a.len) : (idx += 1) {
        if (!a[idx].eql(b[idx])) return false;
    }
    return true;
}

fn optPropertyKeyEql(a: PropertyKeyId?, b: PropertyKeyId?): bool {
    if (va := a) {
        if (vb := b) return va.eql(vb);
        return false;
    }
    return b == null;
}

fn isTwinField(twin: *const Field, field: *const Field): bool {
    return optPropertyKeyEql(twin.key, field.key) &&
        twin.computed_key == field.computed_key;
}

fn findTwin(other: *const Layout, index: usize, field: *const Field): (*const Field)? {
    if (index < other.fields.items.len) {
        const candidate = &other.fields.items[index];
        if (isTwinField(candidate, field)) return candidate;
    }
    for (candidate of other.fields.items) {
        if (isTwinField(&candidate, field)) {
            let idx: usize = 0;
            while (idx < other.fields.items.len) : (idx += 1) {
                if (isTwinField(&other.fields.items[idx], field)) {
                    return &other.fields.items[idx];
                }
            }
        }
    }
    return null;
}

fn uniteFields(
    united: *Field,
    other: *const Field,
    said: *std.array_list.Managed(DeclaredType),
)! {
    if (ir_declared.declaredTypeIsSaid(other.declared)) {
        said.append(other.declared)?;
    }
    const all_mask = FieldFlags.IS_REQUIRED.bits |
        FieldFlags.IS_METHOD.bits |
        FieldFlags.IS_IMMUTABLE.bits;
    const given_by_all = united.flags.bits & other.flags.bits & all_mask;
    united.flags = FieldFlags{ bits: (united.flags.bits & ~all_mask) | given_by_all };
}

fn uniteLayouts(
    allocator: std.mem.Allocator,
    united: *Layout,
    others: []const *const Layout,
    types: *const TypeTable,
    target_layout: UnitedLayout,
    open_fields: *std.array_list.Managed(OpenField),
)! {
    const field_count = united.fields.items.len;
    for (other of others) {
        std.debug.assert(other.fields.items.len == field_count);
    }
    let said = std.array_list.Managed(DeclaredType).init(allocator);
    defer said.deinit();

    let idx: usize = 0;
    while (idx < united.fields.items.len) : (idx += 1) {
        const field = &united.fields.items[idx];
        said.clearRetainingCapacity();
        if (ir_declared.declaredTypeIsSaid(field.declared)) {
            said.append(field.declared)?;
        }
        for (other of others) {
            if (twin := findTwin(other, idx, field)) {
                uniteFields(field, twin, &said)?;
            } else {
                field.flags = FieldFlags{
                    bits: field.flags.bits & ~FieldFlags.IS_REQUIRED.bits,
                };
            }
        }
        let has_written = false;
        for (decl of said.items) {
            if (!ir_declared.declaredTypeIsInferred(decl)) {
                has_written = true;
                break;
            }
        }
        if (has_written) {
            let write: usize = 0;
            for (decl of said.items) {
                if (!ir_declared.declaredTypeIsInferred(decl)) {
                    said.items[write] = decl;
                    write += 1;
                }
            }
            said.items.len = write;
        }
        if (said.items.len == 0) continue;

        const first = said.items[0];
        const rest = said.items[1..];
        let all_same = true;
        for (other_decl of rest) {
            if (!other_decl.ty.eql(first.ty)) {
                all_same = false;
                break;
            }
        }
        if (all_same) {
            field.declared = uniteSaidPositions(first, rest, first.ty);
            continue;
        }

        let position = OpenPosition.new(allocator, first, rest)?;
        if (found_ty := types.findUnion(position.members.items)) {
            field.declared = position.close(found_ty);
            drop(position);
        } else {
            open_fields.append(OpenField{
                layout: target_layout,
                field: @intCast(idx),
                position: move position,
            })?;
        }
    }
}

union(enum) Literal {
    Integer: i64,
    String: StringId,

    fn order(other: Literal): std.math.Order {
        return switch (_) {
            .Integer a => switch (other) {
                .Integer b => std.math.order(a, b),
                .String => .lt,
            },
            .String a => switch (other) {
                .Integer => .gt,
                .String b => a.order(b),
            },
        };
    }

    fn eql(other: Literal): bool {
        return _.order(other) == .eq;
    }
}

struct KeyLiteral {
    key: PropertyKeyId,
    literal: Literal,

    fn order(other: KeyLiteral): std.math.Order {
        const kord = _.key.order(other.key);
        if (kord != .eq) return kord;
        return _.literal.order(other.literal);
    }

    fn eql(other: KeyLiteral): bool {
        return _.order(other) == .eq;
    }
}

fn findOnlyLiteral(types: *const TypeTable, ty_id: TypeId): Literal? {
    const ty = types.get(ty_id);
    const nullish = Primitives.UNDEFINED.bits | Primitives.NULL.bits;
    const has_objects = !(ty.layouts.items.len == 0 &&
        ty.classes.items.len == 0 &&
        ty.builtins.items.len == 0 &&
        ty.functions.items.len == 0);
    if (has_objects || ty.isInternal() || (ty.primitives.bits & ~nullish) != 0) {
        return null;
    }
    if (range := ty.integerRange()) {
        if (ty.strings.items.len == 0 && ty.flags.bits == TypeFlags.HAS_INTEGERS.bits) {
            if (range.minimum == range.maximum) {
                return Literal{ Integer: range.minimum };
            }
        }
        return null;
    }
    if (ty.strings.items.len == 1 && ty.flags.bits == 0) {
        return Literal{ String: ty.strings.items[0] };
    }
    return null;
}

fn listLiterals(
    allocator: std.mem.Allocator,
    definition: *const Layout,
    types: *const TypeTable,
): (std.array_list.Managed(KeyLiteral))! {
    let literals = std.array_list.Managed(KeyLiteral).init(allocator);
    errdefer literals.deinit();
    for (field of definition.fields.items) {
        if (isDeclaredExpected(field.declared)) continue;
        const key = field.key ?? continue;
        const lit = findOnlyLiteral(types, field.declared.ty) ?? continue;
        literals.append(KeyLiteral{ key: key, literal: lit })?;
    }
    const Ctx = struct {
        fn lessThan(c: @This(), a: KeyLiteral, b: KeyLiteral): bool {
            * = c;
            return a.order(b) == .lt;
        }
    };
    std.mem.sort(KeyLiteral, literals.items, Ctx{}, Ctx.lessThan);
    return move literals;
}

fn keyLiteralSlicesEqual(a: []const KeyLiteral, b: []const KeyLiteral): bool {
    if (a.len != b.len) return false;
    let idx: usize = 0;
    while (idx < a.len) : (idx += 1) {
        if (!a[idx].eql(b[idx])) return false;
    }
    return true;
}

fn keyLiteralSlicesOrder(a: []const KeyLiteral, b: []const KeyLiteral): std.math.Order {
    const min_len = @min(a.len, b.len);
    let idx: usize = 0;
    while (idx < min_len) : (idx += 1) {
        const ord = a[idx].order(b[idx]);
        if (ord != .eq) return ord;
    }
    return std.math.order(a.len, b.len);
}

fn createView(
    allocator: std.mem.Allocator,
    above: LayoutId,
    definition: *const Layout,
): Layout! {
    let view = Layout.default(allocator);
    errdefer view.deinit();
    view.kind = definition.kind;
    view.name = definition.name;
    view.module = definition.module;
    view.position = definition.position;
    view.fields.appendSlice(definition.fields.items)?;
    view.supertypes.append(above)?;
    view.flags = LayoutFlags.IS_NEVER_ALLOCATED;
    return move view;
}

struct UnitedDefinitions {
    views: std.array_list.Managed(Layout),
    open_fields: std.array_list.Managed(OpenField),

    static fn init(allocator: std.mem.Allocator): UnitedDefinitions {
        return UnitedDefinitions{
            views: std.array_list.Managed(Layout).init(allocator),
            open_fields: std.array_list.Managed(OpenField).init(allocator),
        };
    }

    ~init() {
        for (*v of _.views.items) v.deinit();
        _.views.deinit();
        for (*f of _.open_fields.items) f.~init();
        _.open_fields.deinit();
    }
}

struct ListedLiterals {
    literals: std.array_list.Managed(KeyLiteral),
    definition: *const Layout,

    ~init() {
        _.literals.deinit();
    }
}

fn allFieldsWritten(definition: *const Layout): bool {
    for (field of definition.fields.items) {
        if (!ir_declared.declaredTypeIsSaid(field.declared) ||
            ir_declared.declaredTypeIsInferred(field.declared))
        {
            return false;
        }
    }
    return true;
}

fn collectViewsOfLiterals(
    allocator: std.mem.Allocator,
    id: LayoutId,
    first: *const Layout,
    others: []const *const Layout,
    types: *const TypeTable,
    united: *UnitedDefinitions,
)! {
    let listed = std.array_list.Managed(ListedLiterals).init(allocator);
    defer {
        for (*entry of listed.items) entry.~init();
        listed.deinit();
    }
    if (allFieldsWritten(first)) {
        let lits = listLiterals(allocator, first, types)?;
        listed.append(ListedLiterals{ literals: move lits, definition: first })?;
    }
    for (other of others) {
        if (allFieldsWritten(other)) {
            let lits = listLiterals(allocator, other, types)?;
            listed.append(ListedLiterals{ literals: move lits, definition: other })?;
        }
    }
    if (listed.items.len == 0) return;

    let all_equal = true;
    let check_idx: usize = 1;
    while (check_idx < listed.items.len) : (check_idx += 1) {
        if (!keyLiteralSlicesEqual(listed.items[check_idx].literals.items, listed.items[0].literals.items)) {
            all_equal = false;
            break;
        }
    }
    if (all_equal) return;

    let write: usize = 0;
    let read: usize = 0;
    while (read < listed.items.len) : (read += 1) {
        if (listed.items[read].literals.items.len > 0) {
            if (write != read) {
                listed.items[write] = listed.items[read];
            }
            write += 1;
        } else {
            listed.items[read].literals.deinit();
        }
    }
    listed.items.len = write;
    if (listed.items.len == 0) return;

    const SortCtx = struct {
        fn lessThan(c: @This(), a: ListedLiterals, b: ListedLiterals): bool {
            * = c;
            return keyLiteralSlicesOrder(a.literals.items, b.literals.items) == .lt;
        }
    };
    std.mem.sort(ListedLiterals, listed.items, SortCtx{}, SortCtx.lessThan);

    let chunk_start: usize = 0;
    while (chunk_start < listed.items.len) {
        let chunk_end = chunk_start + 1;
        while (chunk_end < listed.items.len) : (chunk_end += 1) {
            if (!keyLiteralSlicesEqual(
                listed.items[chunk_start].literals.items,
                listed.items[chunk_end].literals.items,
            )) {
                break;
            }
        }
        let view = createView(allocator, id, listed.items[chunk_start].definition)?;
        errdefer view.deinit();
        let rest_defs = std.array_list.Managed(*const Layout).init(allocator);
        defer rest_defs.deinit();
        let ri = chunk_start + 1;
        while (ri < chunk_end) : (ri += 1) {
            rest_defs.append(listed.items[ri].definition)?;
        }
        const view_slot = UnitedLayout{ View: @intCast(united.views.items.len) };
        uniteLayouts(allocator, &view, rest_defs.items, types, view_slot, &united.open_fields)?;
        united.views.append(move view)?;
        chunk_start = chunk_end;
    }
}

pub struct OtherLayoutDef {
    id: LayoutId,
    layout: Layout,
}

struct Place {
    list: u32,
    index: u32,
}

pub fn uniteLayoutDefinitions(
    allocator: std.mem.Allocator,
    layouts: []Layout,
    others: []const std.array_list.Managed(OtherLayoutDef),
    types: *TypeTable,
    in_parallel: InParallel,
): (std.array_list.Managed(Layout))! {
    let steps = StepClockStub.init(false);
    let count: usize = 0;
    for (defs of others) count += defs.items.len;

    let places = std.array_list.Managed(Place).init(allocator);
    defer places.deinit();
    places.ensureTotalCapacity(count)?;
    let defined_layouts = std.array_list.Managed(u32).init(allocator);
    defer defined_layouts.deinit();
    defined_layouts.ensureTotalCapacity(count)?;

    let list_idx: u32 = 0;
    while (@as(usize, list_idx) < others.len) : (list_idx += 1) {
        const defs = others[@as(usize, list_idx)].items;
        let def_idx: u32 = 0;
        while (@as(usize, def_idx) < defs.len) : (def_idx += 1) {
            places.appendAssumeCapacity(Place{ list: list_idx, index: def_idx });
            defined_layouts.appendAssumeCapacity(defs[@as(usize, def_idx)].id.toWord());
        }
    }

    let places_by_layout = Grouped(Place).new(allocator, places.items, defined_layouts.items, layouts.len)?;
    defer drop(places_by_layout);

    let united = UnitedDefinitions.init(allocator);
    defer drop(united);

    let defs_scratch = std.array_list.Managed(*const Layout).init(allocator);
    defer defs_scratch.deinit();

    let lay_idx: usize = 0;
    while (lay_idx < layouts.len) : (lay_idx += 1) {
        const group_places = places_by_layout.inGroup(lay_idx);
        if (group_places.len == 0) continue;
        defs_scratch.clearRetainingCapacity();
        defs_scratch.ensureTotalCapacity(group_places.len)?;
        for (p of group_places) {
            defs_scratch.appendAssumeCapacity(&others[@as(usize, p.list)].items[@as(usize, p.index)].layout);
        }
        const lay_id = LayoutId.new(lay_idx);
        collectViewsOfLiterals(allocator, lay_id, &layouts[lay_idx], defs_scratch.items, types, &united)?;
        uniteLayouts(
            allocator,
            &layouts[lay_idx],
            defs_scratch.items,
            types,
            UnitedLayout{ OfProgram: lay_id },
            &united.open_fields,
        )?;
    }
    steps.end("unite: definitions");

    let unions = Unions.init(allocator, types);
    defer drop(unions);
    for (open of united.open_fields.items) {
        const target = switch (open.layout) {
            .OfProgram id => &layouts[id.index()],
            .View place => &united.views.items[@as(usize, place)],
        };
        const ty = unions.unite(open.position.members.items)?;
        target.fields.items[@as(usize, open.field)].declared = open.position.close(ty);
    }

    let views = std.array_list.Managed(Layout).init(allocator);
    errdefer {
        for (*v of views.items) v.deinit();
        views.deinit();
    }
    views.appendSlice(united.views.items)?;
    united.views.items.len = 0;

    const CleanCtx = struct {
        layouts: []Layout,

        fn step(raw: *!?, task_idx: usize) {
            const st: *@This() = unsafe { @ptrCast(@alignCast(raw.?)) };
            const start = task_idx * LAYOUTS_IN_A_TASK;
            const end = @min(start + LAYOUTS_IN_A_TASK, st.layouts.len);
            let idx = start;
            while (idx < end) : (idx += 1) {
                const layout = &st.layouts[idx];
                if (layout.kind != .Record) continue;
                for (*field of layout.fields.items) {
                    const is_inferred = field.declared.flags.contains(PositionFlags.IS_FROM_COMPILER);
                    if (!ir_declared.declaredTypeIsSaid(field.declared) ||
                        (is_inferred && field.declared.ty.eql(TypeTable.ANYTHING)))
                    {
                        field.declared = ir_declared.declaredTypeUntyped();
                    }
                }
            }
        }
    };
    const chunk_count = (layouts.len + LAYOUTS_IN_A_TASK - 1) / LAYOUTS_IN_A_TASK;
    if (chunk_count > 0) {
        let clean_state = CleanCtx{ layouts: layouts };
        in_parallel.run(chunk_count, unsafe { @ptrCast(&clean_state) }, CleanCtx.step);
    }
    steps.end("unite: fields that nothing says, drop the other definitions");
    return move views;
}

fn isMaker(layout: *const Layout): bool {
    return layout.kind == .Instance &&
        layout.constructor != null &&
        !layout.flags.contains(LayoutFlags.HAS_HERITAGE);
}

fn findTypesOfMadeObjects(
    allocator: std.mem.Allocator,
    layouts: []const Layout,
): (std.array_list.Managed(bool))! {
    let starts = std.array_list.Managed(u32).init(allocator);
    defer starts.deinit();
    starts.resize(layouts.len + 2)?;
    @memset(starts.items, 0);

    for (layout of layouts) {
        for (supertype of layout.supertypes.items) {
            starts.items[supertype.index() + 2] += 1;
        }
    }
    let idx: usize = 2;
    while (idx < starts.items.len) : (idx += 1) {
        starts.items[idx] += starts.items[idx - 1];
    }

    let below = std.array_list.Managed(LayoutId).init(allocator);
    defer below.deinit();
    below.resize(@as(usize, starts.items[layouts.len + 1]))?;
    let lay_idx: usize = 0;
    while (lay_idx < layouts.len) : (lay_idx += 1) {
        for (supertype of layouts[lay_idx].supertypes.items) {
            const place = starts.items[supertype.index() + 1];
            below.items[@as(usize, place)] = LayoutId.new(lay_idx);
            starts.items[supertype.index() + 1] = place + 1;
        }
    }

    let worklist = std.array_list.Managed(LayoutId).init(allocator);
    defer worklist.deinit();
    for (layout of layouts) {
        if (isMaker(&layout)) {
            worklist.appendSlice(layout.supertypes.items)?;
        }
    }

    let is_found = std.array_list.Managed(bool).init(allocator);
    errdefer is_found.deinit();
    is_found.resize(layouts.len)?;
    @memset(is_found.items, false);

    while (worklist.items.len > 0) {
        const cur = worklist.items[worklist.items.len - 1];
        worklist.items.len -= 1;
        if (!is_found.items[cur.index()]) {
            is_found.items[cur.index()] = true;
            const lo = @as(usize, starts.items[cur.index()]);
            const hi = @as(usize, starts.items[cur.index() + 1]);
            worklist.appendSlice(below.items[lo..hi])?;
        }
    }
    return move is_found;
}

pub fn addViewsOfLiterals(
    allocator: std.mem.Allocator,
    layouts: *std.array_list.Managed(Layout),
    views: *std.array_list.Managed(Layout),
)! {
    if (views.items.len == 0) return;
    let is_type_of_made = findTypesOfMadeObjects(allocator, layouts.items)?;
    defer is_type_of_made.deinit();

    let vi: usize = 0;
    while (vi < views.items.len) : (vi += 1) {
        let view = views.items[vi];
        const above_idx = view.supertypes.items[0].index();
        if (!is_type_of_made.items[above_idx]) {
            view.deinit();
            continue;
        }
        const above = &layouts.items[above_idx];
        let fi: usize = 0;
        while (fi < view.fields.items.len) : (fi += 1) {
            const field = &view.fields.items[fi];
            if (twin := findTwin(above, fi, field)) {
                if (twin.flags.contains(FieldFlags.IS_NEVER_WRITTEN)) {
                    field.flags = FieldFlags{ bits: (field.flags.bits & ~FieldFlags.IS_REQUIRED.bits) | FieldFlags.IS_NEVER_WRITTEN.bits };
                }
            }
        }
        layouts.append(move view)?;
    }
    views.items.len = 0;
}

fn makeTestField(key: usize, declared: DeclaredType, flags: FieldFlags): Field {
    let f = Field.default();
    f.key = PropertyKeyId.new(key);
    f.declared = declared;
    f.flags = flags;
    return f;
}

fn makeChecked(ty: TypeId): DeclaredType {
    return ir_declared.declaredTypeNew(Mapped.checked(ty), null, PositionFlags.default());
}

fn makeTestHolder(allocator: std.mem.Allocator, declared: DeclaredType): Layout! {
    let lay = Layout.default(allocator);
    errdefer lay.deinit();
    lay.fields.append(makeTestField(0, declared, FieldFlags.default()))?;
    return move lay;
}

pub fn runUnitedLayoutsSelfTest(allocator: std.mem.Allocator)! {
    const first_pos = makeChecked(TypeTable.STRING);
    const second_pos = ir_declared.declaredTypeNew(
        Mapped.expected(TypeTable.INT32),
        null,
        PositionFlags.default(),
    );
    const others_pos: [1]DeclaredType = [ second_pos ];
    let open = OpenPosition.new(allocator, first_pos, others_pos[0..])?;
    defer drop(open);
    std.debug.assert(open.members.items.len == 2);
    const closed_any = open.close(TypeTable.ANYTHING);
    std.debug.assert(closed_any.ty.eql(TypeTable.ANYTHING));
    std.debug.assert(!isDeclaredExpected(closed_any));

    let types = TypeTable.init(allocator)?;
    defer types.deinit();
    let layouts = std.array_list.Managed(Layout).init(allocator);
    defer {
        for (*l of layouts.items) l.deinit();
        layouts.deinit();
    }
    layouts.append(makeTestHolder(allocator, makeChecked(TypeTable.STRING))?)?;

    let other_list = std.array_list.Managed(OtherLayoutDef).init(allocator);
    defer {
        for (*o of other_list.items) o.layout.deinit();
        other_list.deinit();
    }
    other_list.append(OtherLayoutDef{
        id: LayoutId.new(0),
        layout: makeTestHolder(allocator, makeChecked(TypeTable.NUMBER))?,
    })?;
    const other_lists: [1]std.array_list.Managed(OtherLayoutDef) = [ other_list ];
    let views = uniteLayoutDefinitions(allocator, layouts.items, other_lists[0..], &types, InParallel.serial())?;
    defer {
        for (*v of views.items) v.deinit();
        views.deinit();
    }
    const expected_union = types.unionTypes(TypeTable.STRING, TypeTable.NUMBER)?;
    std.debug.assert(layouts.items[0].fields.items[0].declared.ty.eql(expected_union));
}
