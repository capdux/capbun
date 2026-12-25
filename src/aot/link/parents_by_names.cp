// Source: bun-v1.5.0 src/aot/link/parents_by_names.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import unit_mod from "./unit.cp";
pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const LinkUnit = unit_mod.LinkUnit;
pub const NameOfHeirEntry = unit_mod.NameOfHeirEntry;
pub enum UnknownParent: u8 { Parameter = 0, Value = 1 }
pub enum LayoutKindTag: u8 { Instance = 0, Other = 1 }
pub struct LayoutFieldView { key: PropertyKeyId? = null }
pub struct TableLayoutKeyMap { layouts: []const LayoutId?, property_keys: []const PropertyKeyId? }
pub struct ParentLayoutView { kind: LayoutKindTag = .Other, base: LayoutId? = null, has_constructor: bool = false, fields: []const LayoutFieldView = [] }

fn nameLessThan(_: void, a: NameOfHeirEntry, b: NameOfHeirEntry): bool {
    if (a.heir.index() != b.heir.index()) return a.heir.index() < b.heir.index();
    if (a.name.index() != b.name.index()) return a.name.index() < b.name.index();
    return a.parent_kind < b.parent_kind;
}

fn collectNames(allocator: std.mem.Allocator, units: []const LinkUnit, table_maps: []const TableLayoutKeyMap): (std.array_list.Managed(NameOfHeirEntry))! {
    let names = std.array_list.Managed(NameOfHeirEntry).init(allocator);
    errdefer names.deinit();
    for (u of units) {
        if (u.names_of_heirs.items.len == 0) continue;
        const ids = table_maps[@as(usize, u.tables)];
        for (entry of u.names_of_heirs.items) {
            const heir = ids.layouts[entry.heir.index()] ?? continue;
            const key = ids.property_keys[entry.name.index()] ?? continue;
            names.append(NameOfHeirEntry{ heir: heir, name: key, parent_kind: entry.parent_kind })?;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(NameOfHeirEntry, names.items, empty_ctx, nameLessThan);
    let w: usize = 0; let r: usize = 0;
    while (r < names.items.len) : (r += 1) {
        if (w == 0 || !std.meta.eql(names.items[w - 1], names.items[r])) { names.items[w] = names.items[r]; w += 1; }
    }
    names.items.len = w;
    return move names;
}
struct ParentHeirPair { parent: LayoutId, heir: LayoutId }
fn pairLessThan(_: void, a: ParentHeirPair, b: ParentHeirPair): bool {
    return if (a.parent.index() != b.parent.index()) a.parent.index() < b.parent.index() else a.heir.index() < b.heir.index();
}
struct ClassIndex {
    layouts: []const ParentLayoutView,
    heirs: std.AutoHashMap(LayoutId, void),
    has_class_below: std.array_list.Managed(bool),
    holders: std.AutoHashMap(PropertyKeyId, std.array_list.Managed(LayoutId)),

    static fn init(allocator: std.mem.Allocator, layouts: []const ParentLayoutView, names: []const NameOfHeirEntry): ClassIndex! {
        let heirs = std.AutoHashMap(LayoutId, void).init(allocator); errdefer heirs.deinit();
        let keys = std.AutoHashMap(PropertyKeyId, void).init(allocator); defer keys.deinit();
        for (n of names) { heirs.put(n.heir, {})?; keys.put(n.name, {})?; }
        let has_below = std.array_list.Managed(bool).init(allocator); errdefer has_below.deinit();
        has_below.resize(layouts.len)?; @memset(has_below.items, false);
        let holders = std.AutoHashMap(PropertyKeyId, std.array_list.Managed(LayoutId)).init(allocator); errdefer holders.deinit();
        let idx: usize = 0;
        while (idx < layouts.len) : (idx += 1) {
            const layout = layouts[idx];
            if (base := layout.base) has_below.items[base.index()] = true;
            const id = LayoutId.new(idx);
            if (layout.kind != .Instance || !layout.has_constructor || heirs.contains(id)) continue;
            for (field of layout.fields) {
                const key = field.key ?? continue;
                if (!keys.contains(key)) continue;
                const gop = holders.getOrPut(key)?;
                if (!gop.found_existing) gop.value_ptr.* = std.array_list.Managed(LayoutId).init(allocator);
                gop.value_ptr.append(id)?;
            }
        }
        return ClassIndex{ layouts: layouts, heirs: move heirs, has_class_below: move has_below, holders: move holders };
    }

    fn rowOf(cls: LayoutId, out_row: *std.array_list.Managed(LayoutId)): bool! {
        out_row.clearRetainingCapacity(); out_row.append(cls)?;
        let current = cls;
        while (base := _.layouts[current.index()].base) {
            for (existing of out_row.items) { if (existing.eql(base)) return false; }
            out_row.append(base)?; current = base;
        }
        for (item of out_row.items) { if (_.heirs.contains(item)) return false; }
        return true;
    }
    fn findParent(names: []const NameOfHeirEntry, row_buf: *std.array_list.Managed(LayoutId)): (LayoutId?)! {
        let fewest: ([]const LayoutId)? = null;
        for (n of names) {
            if (list := _.holders.get(n.name)) {
                if (cur := fewest) { if (list.items.len < cur.len) fewest = list.items; } else fewest = list.items;
            }
        }
        const candidates = fewest ?? return null;
        let found_parent: LayoutId? = null;
        for (candidate of candidates) {
            if (_.has_class_below.items[candidate.index()] || !_.rowOf(candidate, row_buf)?) continue;
            let has_all = true;
            for (n of names) {
                const of_name = _.holders.get(n.name) ?? continue;
                let matched = false;
                for (r of row_buf.items) {
                    for (h of of_name.items) { if (h.eql(r)) { matched = true; break; } }
                    if (matched) break;
                }
                if (!matched) { has_all = false; break; }
            }
            if (!has_all) continue;
            if (found_parent != null) return null;
            found_parent = candidate;
        }
        return found_parent;
    }

    ~init() {
        let it = _.holders.valueIterator();
        while (val := it.next()) val.deinit();
        _.holders.deinit(); _.heirs.deinit(); _.has_class_below.deinit();
    }
}

pub fn expectParentsByNames(allocator: std.mem.Allocator, layouts: []ParentLayoutView, units: []const LinkUnit, table_maps: []const TableLayoutKeyMap)! {
    let names = collectNames(allocator, units, table_maps)?; defer names.deinit();
    if (names.items.len == 0) return;
    let classes = ClassIndex.init(allocator, layouts, names.items)?;
    let row_buf = std.array_list.Managed(LayoutId).init(allocator); defer row_buf.deinit();
    let found = std.array_list.Managed(ParentHeirPair).init(allocator); defer found.deinit();
    let i: usize = 0;
    while (i < names.items.len) {
        let end = i + 1;
        while (end < names.items.len && names.items[end].heir.eql(names.items[i].heir)) : (end += 1) {}
        const of_heir = names.items[i..end];
        if (of_heir[0].parent_kind == @intFromEnum(UnknownParent.Value) || !classes.has_class_below.items[of_heir[0].heir.index()]) {
            if (parent := classes.findParent(of_heir, &row_buf)?) found.append(ParentHeirPair{ parent: parent, heir: of_heir[0].heir })?;
        }
        i = end;
    }
    const empty_ctx: void = undefined;
    std.mem.sort(ParentHeirPair, found.items, empty_ctx, pairLessThan);
    let j: usize = 0;
    while (j < found.items.len) {
        let end = j + 1;
        while (end < found.items.len && found.items[end].parent.eql(found.items[j].parent)) : (end += 1) {}
        if (end - j == 1 && layouts[found.items[j].heir.index()].base == null) layouts[found.items[j].heir.index()].base = found.items[j].parent;
        j = end;
    }
}
