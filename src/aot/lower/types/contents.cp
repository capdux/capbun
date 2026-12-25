// Source: bun-v1.5.0 src/aot/lower/types/contents.rs | Eco: decouple

import builtins_type_paths from "../../builtins/type_paths.cp";
import ir_gen from "../../ir/generated.cp";

pub const ContentsSlot = ir_gen.ContentsSlot;
pub const CheckerTypeId = u32;

pub fn find_contents_type(file: auto, ty: CheckerTypeId, slot: ContentsSlot): CheckerTypeId? {
    let current = ty;
    let visited = std.array_list.Managed(CheckerTypeId).init(file.allocator);
    defer visited.deinit();
    while (true) {
        current = file.queries.without_nullish(current) catch return null;
        for (v of visited.items) { if (v == current) return null; }
        visited.append(current) catch return null;
        const shape = file.queries.type_shape(current) catch return null;
        switch (shape.kind) {
            .Array a => return if (slot == .Element) a.element else null,
            .Builtin b => {
                if (info := builtins_type_paths.type_name_of(b.class_id)) {
                    let i: usize = 0;
                    while (i < info.type_arguments.len) : (i += 1) {
                        if (info.type_arguments[i] == slot) {
                            if (i < b.arguments.len) return b.arguments[i];
                            return null;
                        }
                    }
                }
                return null;
            }
            .TypeVariable tv => {
                if (c := tv.constraint) { current = c; } else return null;
            }
            .Int32 base => current = base,
            else => return null,
        }
    }
}
