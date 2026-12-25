// Source: bun-v1.5.0 src/aot/builtins/table/tests.rs | Eco: decouple

import ids from "./ids.cp";
import lookup from "./lookup.cp";

pub const BuiltinId = ids.BuiltinId;
pub const BuiltinName = ids.BuiltinName;

pub fn allIds(): []const BuiltinId {
    return ids.ALL_BUILTINS[0..];
}

pub fn allNames(allocator: std.mem.Allocator): std.array_list.Managed(BuiltinName)! {
    let list = std.array_list.Managed(BuiltinName).init(allocator);
    errdefer list.deinit();
    let idx: u32 = 0;
    while (idx < BuiltinName.COUNT) : (idx += 1) {
        list.append(BuiltinName{ raw: idx })?;
    }
    return list;
}

pub fn name(text: []const u8): BuiltinName! {
    if (found := lookup.find_name(text)) return found;
    return error.NameNotInTable;
}
