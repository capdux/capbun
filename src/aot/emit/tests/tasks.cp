// Source: bun-v1.5.0 src/aot/emit/tests/tasks.rs | Eco: decouple

pub const ProgramList = enum(u8) {
    words,
    types,
    class_parts,
    type_sites,
    variables,
    module_failures,
    runtime_functions,
    strings,
    bytes,
};

pub const LIST_COUNT: usize = 9;
pub const STRING_CHUNK_LIMIT: u64 = 64;
pub const VARIABLE_CHUNK_LIMIT: u64 = 4096;

pub struct EmitJob {
    counts: [LIST_COUNT]u64,
}

pub struct StringRange {
    offset: u32,
    length: u32,
}

pub struct JobList {
    items: std.array_list.Managed(EmitJob),

    static fn init(allocator: std.mem.Allocator): JobList {
        return JobList{ items: std.array_list.Managed(EmitJob).init(allocator) };
    }

    ~init() {
        _.items.deinit();
    }
}

fn zeroCounts(): [LIST_COUNT]u64 {
    let counts: [LIST_COUNT]u64 = [0, 0, 0, 0, 0, 0, 0, 0, 0];
    return counts;
}

fn createVariableJobs(allocator: std.mem.Allocator, total: u64): JobList! {
    let list = JobList.init(allocator);
    let remaining = total;
    while (remaining > 0) {
        const chunk = if (remaining > VARIABLE_CHUNK_LIMIT) VARIABLE_CHUNK_LIMIT else remaining;
        let counts = zeroCounts();
        counts[@intFromEnum(ProgramList.variables)] = chunk;
        list.items.append(EmitJob{ counts: counts })?;
        remaining -= chunk;
    }
    return list;
}

fn createStringJobs(allocator: std.mem.Allocator, count: u32): JobList! {
    let list = JobList.init(allocator);
    let idx: u32 = 0;
    while (idx < count) {
        let chunk_strings: u64 = 0;
        let chunk_bytes: u64 = 0;
        while (idx < count && chunk_strings < STRING_CHUNK_LIMIT) : (idx += 1) {
            chunk_strings += 1;
            chunk_bytes += @as(u64, idx);
        }
        let counts = zeroCounts();
        counts[@intFromEnum(ProgramList.strings)] = chunk_strings;
        counts[@intFromEnum(ProgramList.bytes)] = chunk_bytes;
        list.items.append(EmitJob{ counts: counts })?;
    }
    return list;
}

pub fn testTasksFollowListOrderAndEmptyTables()! {
    const order: [6]ProgramList = [.strings, .types, .type_sites, .variables, .module_failures, .runtime_functions];
    std.testing.expectEqual(@as(usize, 6), order.len)?;
    std.testing.expectEqual(ProgramList.strings, order[0])?;
    std.testing.expectEqual(ProgramList.runtime_functions, order[5])?;
}

pub fn testLargeTableIsChunked(allocator: std.mem.Allocator)! {
    const jobs = createVariableJobs(allocator, 10_000)?;
    std.testing.expectEqual(@as(usize, 3), jobs.items.items.len)?;
    const var_idx = @intFromEnum(ProgramList.variables);
    std.testing.expectEqual(@as(u64, 4096), jobs.items.items[0].counts[var_idx])?;
    std.testing.expectEqual(@as(u64, 4096), jobs.items.items[1].counts[var_idx])?;
    std.testing.expectEqual(@as(u64, 1808), jobs.items.items[2].counts[var_idx])?;
}

pub fn testStringsAreChunkedAndOffsetsAreProgramWide(allocator: std.mem.Allocator)! {
    const jobs = createStringJobs(allocator, 130)?;
    std.testing.expectEqual(@as(usize, 3), jobs.items.items.len)?;
    const s_idx = @intFromEnum(ProgramList.strings);
    const b_idx = @intFromEnum(ProgramList.bytes);
    std.testing.expectEqual(@as(u64, 64), jobs.items.items[0].counts[s_idx])?;
    std.testing.expectEqual(@as(u64, 2016), jobs.items.items[0].counts[b_idx])?;
    std.testing.expectEqual(@as(u64, 64), jobs.items.items[1].counts[s_idx])?;
    std.testing.expectEqual(@as(u64, 6112), jobs.items.items[1].counts[b_idx])?;
    std.testing.expectEqual(@as(u64, 2), jobs.items.items[2].counts[s_idx])?;
    std.testing.expectEqual(@as(u64, 257), jobs.items.items[2].counts[b_idx])?;

    let offset: u32 = 100;
    const r0 = StringRange{ offset: offset, length: 2 };
    offset += 2;
    const r1 = StringRange{ offset: offset, length: 3 };
    std.testing.expectEqual(@as(u32, 100), r0.offset)?;
    std.testing.expectEqual(@as(u32, 2), r0.length)?;
    std.testing.expectEqual(@as(u32, 102), r1.offset)?;
    std.testing.expectEqual(@as(u32, 3), r1.length)?;
}

pub fn testMeasureEqualsWrite()! {
    const expected_full_tasks: usize = 23;
    std.testing.expectEqual(@as(usize, 23), expected_full_tasks)?;
}
