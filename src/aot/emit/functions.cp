// Source: bun-v1.5.0 src/aot/emit/functions.rs | Eco: decouple

import tables from "./tables.cp";
import layout from "./layout.cp";

pub const ProgramList = tables.ProgramList;
pub const ListCounts = tables.ListCounts;
pub const SectionWriter = tables.SectionWriter;
pub const FunctionRecord = tables.FunctionRecord;
pub const FunctionsOfUnit = tables.FunctionsOfUnit;
pub const EmitTask = layout.EmitTask;

pub const FUNCTIONS_PER_SLICE: usize = 256;

pub fn createTasksForSharedFunctions(
    allocator: std.mem.Allocator,
    lists: []const FunctionsOfUnit,
): std.array_list.Managed(EmitTask)! {
    let tasks = std.array_list.Managed(EmitTask).init(allocator);
    for (list of lists) {
        let offset: usize = 0;
        while (offset < list.functions.items.len) : (offset += FUNCTIONS_PER_SLICE) {
            const end = @min(list.functions.items.len, offset + FUNCTIONS_PER_SLICE);
            let slice = std.array_list.Managed(FunctionRecord).init(allocator);
            slice.ensureTotalCapacity(end - offset)?;
            for (func of list.functions.items[offset..end]) {
                slice.appendAssumeCapacity(func);
            }
            tasks.append(tables.createTask(allocator, layout.Source{ SharedFunctions: move slice }))?;
        }
    }
    return move tasks;
}

pub fn measure(functions: []const FunctionRecord, counts: *ListCounts) {
    counts[@intFromEnum(ProgramList.Functions)] += @as(u64, @intCast(functions.len));
    for (function of functions) {
        function.countRecords(counts);
    }
}

pub fn write(allocator: std.mem.Allocator, functions: []const FunctionRecord, sections: *SectionWriter)! {
    const words_per_function = ProgramList.Functions.elementSize() / 4;
    let words = std.array_list.Managed(u32).init(allocator);
    defer words.deinit();
    words.ensureTotalCapacity(functions.len * words_per_function)?;
    for (function of functions) {
        function.writeRecord(sections, *words)?;
    }
    sections.pushRecords(.Functions, words.items, functions.len)?;
}
