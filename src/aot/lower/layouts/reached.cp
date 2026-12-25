// Source: bun-v1.5.0 src/aot/lower/layouts/reached.rs | Eco: decouple

import ir_gen from "../../ir/generated.cp";
import ir_ids from "../../ir/ids.cp";
import ir_refs from "../../ir/references.cp";

pub const LimitId = ir_gen.LimitId;
pub const LayoutId = ir_ids.LayoutId;
pub const TypeId = ir_ids.TypeId;
pub const Reference = ir_refs.Reference;

pub union(enum) PendingItem { Type: TypeId, Layout: LayoutId }

pub fn collect_reached_layouts(allocator: std.mem.Allocator, file: auto, ty: TypeId, limit_id: LimitId, is_made_by_parser: bool): (std.array_list.Managed(LayoutId)?)! {
    const limit = file.inputs.limits.get(limit_id);
    let pending = std.array_list.Managed(PendingItem).init(allocator);
    defer pending.deinit();
    pending.append(PendingItem{ Type: ty })?;
    let types = std.AutoHashMap(TypeId, void).init(allocator);
    defer types.deinit();
    types.put(ty, undefined)?;
    let layouts = std.AutoHashMap(LayoutId, void).init(allocator);
    defer layouts.deinit();
    // A parser makes no functions, so it makes no object of a type that requires a method.
    let refused = std.AutoHashMap(LayoutId, void).init(allocator);
    defer refused.deinit();
    let followed = std.AutoHashMap(LayoutId, usize).init(allocator);
    defer followed.deinit();
    let met = std.array_list.Managed(LayoutId).init(allocator);
    defer met.deinit();

    while (true) {
        if (pending.items.len == 0) {
            let late = std.array_list.Managed(LayoutId).init(allocator);
            defer late.deinit();
            let it = followed.iterator();
            while (entry := it.next()) {
                const layout = entry.key_ptr.*;
                if (listed := file.layouts.stored_listed_fields(layout)) {
                    if (listed.count_types() > entry.value_ptr.*) late.append(layout)?;
                }
            }
            sort_layouts_by_key(file, late.items);
            for (layout of late.items) pending.append(PendingItem{ Layout: layout })?;
            if (pending.items.len == 0) break;
            continue;
        }
        const next = pending.pop().?;
        if (@as(u64, @intCast(layouts.count())) > limit) return null;
        met.clearRetainingCapacity();
        switch (next) {
            .Type t => {
                const refs = file.fragment.types.get(t).collect_references(allocator)?;
                defer refs.deinit();
                for (r of refs.items) add_reference(r, *types, *layouts, *refused, *pending, *met)?;
            }
            .Layout layout => {
                if (listed := file.list_fields_without_unions(layout)) {
                    if (file.layouts.is_growing(layout)) {
                        * = followed.remove(layout);
                    } else {
                        let idx: usize = followed.get(layout) ?? 0;
                        const total = listed.count_types();
                        followed.put(layout, total)?;
                        while (idx < total) : (idx += 1) {
                            add_reference(Reference{ Type: listed.type_at(idx) }, *types, *layouts, *refused, *pending, *met)?;
                        }
                    }
                } else {
                    * = followed.remove(layout);
                    for (field of file.own_fields(layout)) {
                        add_reference(Reference{ Type: field.declared.ty }, *types, *layouts, *refused, *pending, *met)?;
                    }
                }
            }
        }
        if (is_made_by_parser) {
            let w: usize = 0;
            for (layout of met.items) {
                if (requires_method(file, layout)) {
                    refused.put(layout, undefined)?;
                    * = layouts.remove(layout);
                } else {
                    met.items[w] = layout;
                    w += 1;
                }
            }
            met.shrinkRetainingCapacity(w);
        }
        sort_layouts_by_key(file, met.items);
        for (layout of met.items) pending.append(PendingItem{ Layout: layout })?;
    }

    let out = std.array_list.Managed(LayoutId).init(allocator);
    errdefer out.deinit();
    let it = layouts.keyIterator();
    while (lp := it.next()) out.append(lp.*)?;
    const empty_ctx: void = undefined;
    std.mem.sort(LayoutId, out.items, empty_ctx, compare_layout_id);
    return out;
}

fn add_reference(r: Reference, types: *std.AutoHashMap(TypeId, void), layouts: *std.AutoHashMap(LayoutId, void), refused: *std.AutoHashMap(LayoutId, void), pending: *std.array_list.Managed(PendingItem), met: *std.array_list.Managed(LayoutId))! {
    switch (r) {
        .Type ty => { if (!types.contains(ty)) { types.put(ty, undefined)?; pending.append(PendingItem{ Type: ty })?; } }
        .Layout layout => { if (!refused.contains(layout) && !layouts.contains(layout)) { layouts.put(layout, undefined)?; met.append(layout)?; } }
        else => {}
    }
}

fn requires_method(file: auto, layout: LayoutId): bool {
    if (listed := file.list_fields_without_unions(layout)) return listed.requires_method();
    return false;
}

fn compare_layout_id(_: void, a: LayoutId, b: LayoutId): bool { return a.raw < b.raw; }

fn sort_layouts_by_key(file: auto, items: []LayoutId) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key_item = items[i];
        const key_val = file.fragment.layout_key(key_item);
        let j: usize = i;
        while (j > 0 && file.fragment.layout_key(items[j - 1]) > key_val) : (j -= 1) items[j] = items[j - 1];
        items[j] = key_item;
    }
}
