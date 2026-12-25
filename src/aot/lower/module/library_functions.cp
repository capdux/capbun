// Source: bun-v1.5.0 src/aot/lower/module/library_functions.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import load_proj from "../../load/project.cp";

pub const FileId = load_proj.FileId;
pub const RuntimeFunction = builtins_id.RuntimeFunction;
pub const FnId = u32;

pub struct FunctionRef {
    file: FileId,
    function: FnId,
}

pub fn collect_linked_functions(
    allocator: std.mem.Allocator,
    files: auto,
    file_inputs: auto,
    sources: auto,
    collect_link_time_constant_functions: auto,
): std.AutoHashMap(RuntimeFunction, FunctionRef)! {
    let by_id = std.AutoHashMap(RuntimeFunction, FunctionRef).init(allocator);
    errdefer by_id.deinit();
    let index: usize = 0;
    while (index < file_inputs.len) : (index += 1) {
        const inputs = file_inputs[index] ?? continue;
        switch (inputs.source) {
            .Program, .RuntimeModule => continue,
            .RuntimeFunctions => {}
        }
        const file = FileId{ raw: @as(u32, @intCast(index)) };
        const hir = files.hir(file);
        const fns = collect_link_time_constant_functions(files, file, inputs.builtins);
        for (function of fns) {
            const export_name = files.atoms.bytes(hir.fnAt(function).name);
            if (id := sources.runtime_function(file, export_name)) {
                by_id.put(id, FunctionRef{ file: file, function: function })?;
            }
        }
    }
    return by_id;
}
