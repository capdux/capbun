// Source: bun-v1.5.0 src/aot/link/fields_of_base_functions.rs | Eco: decouple

import ir_ids from "../ir/ids.cp";
import ir_parallel from "../ir/parallel.cp";
import pkeys from "./program_keys.cp";

pub const LayoutId = ir_ids.LayoutId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const InParallel = ir_parallel.InParallel;
pub const ProgramLayoutKey = pkeys.ProgramLayoutKey;

pub const FIELD_FLAG_IS_PRIVATE: u32 = 1 << 0;
pub const FIELD_FLAG_IS_BRAND: u32 = 1 << 1;
pub const FIELD_FLAG_IS_HIDDEN: u32 = 1 << 2;
pub const FIELD_FLAG_IS_REQUIRED: u32 = 1 << 3;
pub const LAYOUT_FLAG_IS_CONSTRUCTOR_FUNCTION: u32 = 1 << 0;

const LAYOUTS_IN_A_TASK: usize = 1024;

pub struct BaseFieldRecord {
    key: PropertyKeyId? = null,
    flags: u32 = 0,
    origin_layout: LayoutId? = null,
    origin_field: u32? = null,
}

pub struct BaseFunctionLayout {
    base: LayoutId? = null,
    flags: u32 = 0,
    fields: std.array_list.Managed(BaseFieldRecord),

    ~init() {
        _.fields.deinit();
    }
}

fn findFunctionOfOtherProject(
    layouts: []const BaseFunctionLayout,
    keys: []const ProgramLayoutKey,
    layout_idx: usize,
): LayoutId? {
    const base = layouts[layout_idx].base ?? return null;
    const is_function = (layouts[base.index()].flags & LAYOUT_FLAG_IS_CONSTRUCTOR_FUNCTION) != 0;
    if (is_function && !keys[base.index()].project.eql(keys[layout_idx].project)) {
        return base;
    }
    return null;
}

fn isNamedByNumber(field: BaseFieldRecord): bool {
    const unnamed = FIELD_FLAG_IS_PRIVATE | FIELD_FLAG_IS_BRAND | FIELD_FLAG_IS_HIDDEN;
    return field.key == null || (field.flags & unnamed) != 0;
}

fn copyField(field: BaseFieldRecord): BaseFieldRecord {
    let copied = field;
    copied.flags = field.flags & ~FIELD_FLAG_IS_REQUIRED;
    return copied;
}

fn hasKey(fields: []const BaseFieldRecord, key: PropertyKeyId?): bool {
    for (own of fields) {
        if (std.meta.eql(own.key, key)) return true;
    }
    return false;
}

fn takeFields(
    allocator: std.mem.Allocator,
    layouts: []BaseFunctionLayout,
    layout_idx: usize,
    base: LayoutId,
): u32! {
    const own_fields = layouts[layout_idx].fields.items;
    for (f of own_fields) {
        if (isNamedByNumber(f)) return 0;
    }
    let fields = std.array_list.Managed(BaseFieldRecord).init(allocator);
    errdefer fields.deinit();
    for (bf of layouts[base.index()].fields.items) {
        if (!isNamedByNumber(bf) && !hasKey(own_fields, bf.key)) {
            fields.append(copyField(bf))?;
        }
    }
    const taken = @as(u32, @intCast(fields.items.len));
    if (taken > 0) {
        fields.appendSlice(own_fields)?;
        layouts[layout_idx].fields.deinit();
        layouts[layout_idx].fields = move fields;
    } else {
        fields.deinit();
    }
    return taken;
}

struct ShiftChunkCtx {
    taken: []const u32,
}

fn shiftChunkFields(ctx: ShiftChunkCtx, chunk_ptr: *[]BaseFunctionLayout) {
    for (*layout of chunk_ptr.*) {
        for (*field of layout.fields.items) {
            if (origin := field.origin_layout) {
                if (field.origin_field != null) {
                    field.origin_field = field.origin_field.? + ctx.taken[origin.index()];
                }
            }
        }
    }
}

pub fn takeFieldsOfBaseFunctions(
    allocator: std.mem.Allocator,
    layouts: []BaseFunctionLayout,
    keys: []const ProgramLayoutKey,
    in_parallel: InParallel,
)! {
    let taken = std.array_list.Managed(u32).init(allocator);
    defer taken.deinit();
    taken.resize(layouts.len)?;
    @memset(taken.items, 0);

    let any_taken = false;
    let idx: usize = 0;
    while (idx < layouts.len) : (idx += 1) {
        if (base := findFunctionOfOtherProject(layouts, keys, idx)) {
            const count = takeFields(allocator, layouts, idx, base)?;
            taken.items[idx] = count;
            if (count > 0) any_taken = true;
        }
    }
    if (!any_taken) return;

    const chunk_count = (layouts.len + LAYOUTS_IN_A_TASK - 1) / LAYOUTS_IN_A_TASK;
    let chunks = std.array_list.Managed([]BaseFunctionLayout).init(allocator);
    defer chunks.deinit();
    chunks.ensureTotalCapacity(chunk_count)?;
    let c: usize = 0;
    while (c < chunk_count) : (c += 1) {
        const start = c * LAYOUTS_IN_A_TASK;
        const end = @min(start + LAYOUTS_IN_A_TASK, layouts.len);
        chunks.appendAssumeCapacity(layouts[start..end]);
    }
    ir_parallel.forEachMut(
        []BaseFunctionLayout,
        chunks.items,
        in_parallel,
        ShiftChunkCtx{ taken: taken.items },
        shiftChunkFields,
    );
}
