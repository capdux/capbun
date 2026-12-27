// Source: bun-v1.5.0 src/aot/emit/layout.rs | Eco: decouple

import output_mod from "./output.cp";
import tables from "./tables.cp";
import functions from "./functions.cp";
import mod from "./mod.cp";

pub const OutputSlice = output_mod.OutputSlice;
pub const ProgramList = tables.ProgramList;
pub const ALL_PROGRAM_LISTS = tables.ALL_PROGRAM_LISTS;
pub const PROGRAM_LIST_COUNT = tables.PROGRAM_LIST_COUNT;
pub const ListCounts = tables.ListCounts;
pub const SectionWriter = tables.SectionWriter;
pub const StringsOfTask = tables.StringsOfTask;
pub const TableSlice = tables.TableSlice;
pub const FunctionRecord = tables.FunctionRecord;
pub const ProgramTables = tables.ProgramTables;
pub const EmitErr = mod.EmitErr;
pub const ProgramBytes = mod.ProgramBytes;

pub const MAGIC: u32 = 0x5249_5442;
pub const SCHEMA_HASH: u64 = 0x06077cc1f3cffd85;
pub const HEADER_WORDS: usize = @as(usize, 4) + PROGRAM_LIST_COUNT * @as(usize, 2);
pub const HEADER_SIZE_IN_BYTES: usize = HEADER_WORDS * 4;

pub struct Section {
    offset_in_bytes: u32,
    count: u32,
}

pub struct Header {
    magic: u32,
    schema_hash: u64,
    size_in_bytes: u32,
    sections: [PROGRAM_LIST_COUNT]Section,

    static fn init(plan: SectionPlan): Header {
        return Header{
            magic: MAGIC,
            schema_hash: SCHEMA_HASH,
            size_in_bytes: plan.size_in_bytes,
            sections: plan.sections,
        };
    }

    fn appendTo(words: *std.array_list.Managed(u32))! {
        words.append(_.magic)?;
        words.append(@as(u32, @truncate(_.schema_hash)))?;
        words.append(@as(u32, @truncate(_.schema_hash >> 32)))?;
        words.append(_.size_in_bytes)?;
        for (sec of _.sections) {
            words.append(sec.offset_in_bytes)?;
            words.append(sec.count)?;
        }
    }
}

pub union(enum) Source {
    Strings: StringsOfTask,
    Table: TableSlice,
    SharedFunctions: std.array_list.Managed(FunctionRecord),
}

pub struct EmitTask {
    source: Source,
    counts: ListCounts,
    first_indices: ListCounts,
    outputs: std.array_list.Managed(OutputSlice),

    ~init() {
        _.outputs.deinit();
        switch (_.source) {
            .SharedFunctions => |*list| {
                for (*f of list.items) f.~init();
                list.deinit();
            },
            .Strings, .Table => {},
        }
    }

    fn measure(*_) {
        switch (_.source) {
            .Strings => |strings| {
                _.counts[@intFromEnum(ProgramList.Strings)] = @as(u64, @intCast(strings.len()));
                _.counts[@intFromEnum(ProgramList.Bytes)] = @as(u64, @intCast(strings.byteLen()));
            },
            .Table => |table| table.measure(*_.counts),
            .SharedFunctions => |slice| functions.measure(slice.items, *_.counts),
        }
    }

    fn write(*_, allocator: std.mem.Allocator)! {
        let sections = SectionWriter.init(allocator, _.first_indices);
        defer sections.~init();
        for (list of ALL_PROGRAM_LISTS) {
            if (list != .Bytes) {
                sections.reserve(list, byteCount(list, _.counts[@intFromEnum(list)]) / 4)?;
            }
        }
        switch (_.source) {
            .Strings => |strings| tables.writeStrings(allocator, strings, *sections)?,
            .Table => |table| table.write(allocator, *sections)?,
            .SharedFunctions => |slice| functions.write(allocator, slice.items, *sections)?,
        }
        for (i of 0..PROGRAM_LIST_COUNT) {
            const list = ALL_PROGRAM_LISTS[i];
            std.debug.assert(sections.countOf(list) == _.counts[i]);
            if (list == .Bytes) {
                for (blob of sections.blobs.items) {
                    _.outputs.items[i].putBytes(blob);
                }
            } else {
                _.outputs.items[i].putWords(sections.wordsOf(list));
            }
            std.debug.assert(_.outputs.items[i].isEmpty());
        }
        switch (_.source) {
            .SharedFunctions => |*slice| {
                for (*f of slice.items) f.~init();
                slice.clearRetainingCapacity();
            },
            .Strings, .Table => {},
        }
    }

    fn isWritten(): bool {
        for (out of _.outputs.items) {
            if (!out.isEmpty()) return false;
        }
        return true;
    }
}

pub struct SectionPlan {
    sections: [PROGRAM_LIST_COUNT]Section,
    size_in_bytes: u32,
}

pub fn measureTasks(tasks: []EmitTask) {
    for (*task of tasks) task.measure();
}

pub fn emitProgram(
    allocator: std.mem.Allocator,
    program: *const ProgramTables!,
    move function_tasks: std.array_list.Managed(EmitTask),
): ProgramBytes! {
    let tasks = tables.createTableTasks(allocator, program)?;
    defer {
        for (*t of tasks.items) t.~init();
        tasks.deinit();
    }
    measureTasks(tasks.items);
    for (ft of function_tasks.items) {
        tasks.append(ft)?;
    }
    let fn_tasks = move function_tasks;
    fn_tasks.deinit();

    const totals = setFirstIndices(tasks.items);
    const plan = planSections(totals)?;
    const size_in_bytes = @as(usize, plan.size_in_bytes);
    let storage = std.array_list.Managed(u64).init(allocator);
    storage.resize(size_in_bytes / 8)?;
    const raw_bytes = std.mem.sliceAsBytes(storage.items)[0..size_in_bytes];
    const output = OutputSlice.init(raw_bytes);
    carve(allocator, output, plan, tasks.items)?;

    for (*task of tasks.items) {
        task.write(allocator)?;
    }
    for (task of tasks.items) {
        std.debug.assert(task.isWritten());
    }
    return ProgramBytes.init(move storage);
}

fn setFirstIndices(tasks: []EmitTask): ListCounts {
    let running: ListCounts = @splat(@as(u64, 0));
    for (*task of tasks) {
        task.first_indices = running;
        for (i of 0..PROGRAM_LIST_COUNT) {
            running[i] += task.counts[i];
        }
    }
    return running;
}

pub fn planSections(totals: ListCounts): SectionPlan! {
    let offset: u64 = @as(u64, HEADER_SIZE_IN_BYTES);
    let starts: [PROGRAM_LIST_COUNT]u64 = @splat(@as(u64, 0));
    for (i of 0..PROGRAM_LIST_COUNT) {
        const list = ALL_PROGRAM_LISTS[i];
        starts[i] = offset;
        const size = totals[i] *| @as(u64, list.elementSize());
        offset = roundUp(offset +| size, 4);
    }
    offset = roundUp(offset, 8);
    if (offset > std.math.maxInt(u32)) return error.ProgramTooLarge;
    const size_in_bytes = @as(u32, @intCast(offset));
    let sections: [PROGRAM_LIST_COUNT]Section = undefined;
    for (i of 0..PROGRAM_LIST_COUNT) {
        sections[i] = Section{
            offset_in_bytes: @as(u32, @intCast(starts[i])),
            count: @as(u32, @intCast(totals[i])),
        };
    }
    return SectionPlan{ sections: sections, size_in_bytes: size_in_bytes };
}

pub fn roundUp(offset: u64, alignment: u64): u64 {
    return (offset +| (alignment - 1)) / alignment * alignment;
}

pub fn byteCount(list: ProgramList, record_count: u64): usize {
    return @as(usize, @intCast(record_count)) * list.elementSize();
}

fn carve(
    allocator: std.mem.Allocator,
    output_in: OutputSlice,
    plan: SectionPlan,
    tasks: []EmitTask,
)! {
    let output = output_in;
    writeHeader(allocator, output.take(HEADER_SIZE_IN_BYTES), plan)?;
    let outputs: [PROGRAM_LIST_COUNT]OutputSlice = undefined;
    let end: usize = HEADER_SIZE_IN_BYTES;
    for (i of 0..PROGRAM_LIST_COUNT) {
        const list = ALL_PROGRAM_LISTS[i];
        const sec = plan.sections[i];
        const start = @as(usize, sec.offset_in_bytes);
        let pad = output.take(start - end);
        pad.fillWithZeros();
        const size = byteCount(list, @as(u64, sec.count));
        outputs[i] = output.take(size);
        end = start + size;
    }
    let tail = output.take(@as(usize, plan.size_in_bytes) - end);
    tail.fillWithZeros();
    std.debug.assert(output.isEmpty());
    for (*task of tasks) {
        task.outputs.ensureTotalCapacity(PROGRAM_LIST_COUNT)?;
        for (i of 0..PROGRAM_LIST_COUNT) {
            const list = ALL_PROGRAM_LISTS[i];
            task.outputs.appendAssumeCapacity(outputs[i].take(byteCount(list, task.counts[i])));
        }
    }
    for (i of 0..PROGRAM_LIST_COUNT) {
        std.debug.assert(outputs[i].isEmpty());
    }
}

fn writeHeader(allocator: std.mem.Allocator, output_in: OutputSlice, plan: SectionPlan)! {
    let output = output_in;
    let words = std.array_list.Managed(u32).init(allocator);
    defer words.deinit();
    words.ensureTotalCapacity(HEADER_WORDS)?;
    const hdr = Header.init(plan);
    hdr.appendTo(*words)?;
    output.putWords(words.items);
    std.debug.assert(output.isEmpty());
}
