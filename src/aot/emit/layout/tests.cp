// Source: bun-v1.5.0 src/aot/emit/layout/tests.rs | Eco: decouple

pub const ProgramList = enum(usize) {
    bytes = 0,
    words = 1,
    strings = 2,
    modules = 3,
    functions = 4,
    code = 5,
    wasm_modules = 6,

    fn elementSize(): u64 {
        return switch (_) {
            .bytes => 1,
            .words => 4,
            .strings => 8,
            .modules => 16,
            .functions => 24,
            .code => 4,
            .wasm_modules => 8,
        };
    }
};

const LIST_COUNT: usize = 7;
const HEADER_SIZE_IN_BYTES: u64 = 64;
const LARGEST_PROGRAM_SIZE: u64 = (@as(u64, std.math.maxInt(u32)) / 8) * 8;

pub struct Section {
    offset_in_bytes: u32,
    count: u32,
}

pub struct SectionPlan {
    sections: [LIST_COUNT]Section,
    size_in_bytes: u32,
}

pub struct EmitPlanFailure {
    bytes: u64,
}

pub const PlanResult = union(enum) {
    ok: SectionPlan,
    too_large: EmitPlanFailure,
};

pub struct ListCountEntry {
    list: ProgramList,
    count: u64,
}

pub struct LayoutTask {
    counts: [LIST_COUNT]u64,
    first_indices: [LIST_COUNT]u64,
    written: bool,
    measured_bytes: usize,
    reserved_bytes: usize,
}

fn zeroCounts(): [LIST_COUNT]u64 {
    return [ 0, 0, 0, 0, 0, 0, 0 ];
}

fn countsOf(entries: []const ListCountEntry): [LIST_COUNT]u64 {
    let counts = zeroCounts();
    for (entry of entries) {
        counts[@intFromEnum(entry.list)] = entry.count;
    }
    return counts;
}

pub fn roundUp(value: u64, alignment: u64): u64 {
    const rem = value % alignment;
    if (rem == 0) return value;
    const add = alignment - rem;
    if (value > std.math.maxInt(u64) - add) {
        return std.math.maxInt(u64) - (std.math.maxInt(u64) % alignment);
    }
    return value + add;
}

pub fn planSections(counts: [LIST_COUNT]u64): PlanResult {
    let sections: [LIST_COUNT]Section = undefined;
    let cursor: u64 = HEADER_SIZE_IN_BYTES;
    let i: usize = 0;
    while (i < LIST_COUNT) : (i += 1) {
        cursor = roundUp(cursor, 4);
        const list: ProgramList = @enumFromInt(i);
        const elem_size = list.elementSize();
        const byte_len = std.math.mul(u64, counts[i], elem_size) catch std.math.maxInt(u64);
        const next = cursor +| byte_len;
        if (cursor > std.math.maxInt(u32) || counts[i] > std.math.maxInt(u32)) {
            return PlanResult{ too_large: EmitPlanFailure{ bytes: roundUp(next, 8) } };
        }
        sections[i] = Section{
            offset_in_bytes: @as(u32, @intCast(cursor)),
            count: @as(u32, @intCast(counts[i])),
        };
        cursor = next;
    }
    const final_size = roundUp(cursor, 8);
    if (final_size > LARGEST_PROGRAM_SIZE) {
        return PlanResult{ too_large: EmitPlanFailure{ bytes: final_size } };
    }
    return PlanResult{
        ok: SectionPlan{
            sections: sections,
            size_in_bytes: @as(u32, @intCast(final_size)),
        },
    };
}

fn setFirstIndices(tasks: []LayoutTask): [LIST_COUNT]u64 {
    let totals = zeroCounts();
    for (*task of tasks) {
        task.first_indices = totals;
        let i: usize = 0;
        while (i < LIST_COUNT) : (i += 1) {
            totals[i] += task.counts[i];
        }
    }
    return totals;
}

pub fn testRoundUpReturnsNextMultipleAndSaturates()! {
    std.testing.expectEqual(@as(u64, 0), roundUp(0, 4))?;
    std.testing.expectEqual(@as(u64, 4), roundUp(1, 4))?;
    std.testing.expectEqual(@as(u64, 4), roundUp(3, 4))?;
    std.testing.expectEqual(@as(u64, 4), roundUp(4, 4))?;
    std.testing.expectEqual(@as(u64, 8), roundUp(5, 4))?;
    std.testing.expectEqual(@as(u64, 8), roundUp(4, 8))?;
    std.testing.expectEqual(@as(u64, 8), roundUp(8, 8))?;
    std.testing.expectEqual(@as(u64, 16), roundUp(9, 8))?;
    std.testing.expectEqual(@as(u64, @as(u64, 1) << 32), roundUp(@as(u64, std.math.maxInt(u32)), 8))?;

    const aligns: [2]u64 = [ 4, 8 ];
    for (al of aligns) {
        const rounded = roundUp(std.math.maxInt(u64), al);
        std.testing.expectEqual(@as(u64, 0), rounded % al)?;
        std.testing.expect(rounded > std.math.maxInt(u64) - al)?;
    }
}

pub fn testPlanOfEmptyProgramAndAlignment()! {
    const empty_res = planSections(zeroCounts());
    switch (empty_res) {
        .ok plan => {
            for (sec of plan.sections) {
                std.testing.expectEqual(@as(u32, @intCast(HEADER_SIZE_IN_BYTES)), sec.offset_in_bytes)?;
                std.testing.expectEqual(@as(u32, 0), sec.count)?;
            }
            std.testing.expectEqual(roundUp(HEADER_SIZE_IN_BYTES, 8), @as(u64, plan.size_in_bytes))?;
        },
        .too_large => return error.UnexpectedTooLarge,
    }

    const padded_entries: [2]ListCountEntry = [
        ListCountEntry{ list: .bytes, count: 5 },
        ListCountEntry{ list: .words, count: 1 },
    ];
    const pad_res = planSections(countsOf(padded_entries[0..]));
    switch (pad_res) {
        .ok plan => {
            std.testing.expectEqual(HEADER_SIZE_IN_BYTES, @as(u64, plan.sections[@intFromEnum(ProgramList.bytes)].offset_in_bytes))?;
            std.testing.expectEqual(HEADER_SIZE_IN_BYTES + 8, @as(u64, plan.sections[@intFromEnum(ProgramList.words)].offset_in_bytes))?;
            std.testing.expectEqual(HEADER_SIZE_IN_BYTES + 12, @as(u64, plan.sections[@intFromEnum(ProgramList.strings)].offset_in_bytes))?;
            std.testing.expectEqual(roundUp(HEADER_SIZE_IN_BYTES + 12, 8), @as(u64, plan.size_in_bytes))?;
        },
        .too_large => return error.UnexpectedTooLarge,
    }
}

pub fn testPlanRejectsMoreThan4GibAndSaturates()! {
    const largest_bytes = LARGEST_PROGRAM_SIZE - HEADER_SIZE_IN_BYTES;
    const ok_entry: [1]ListCountEntry = [ ListCountEntry{ list: .bytes, count: largest_bytes } ];
    switch (planSections(countsOf(ok_entry[0..]))) {
        .ok plan => std.testing.expectEqual(LARGEST_PROGRAM_SIZE, @as(u64, plan.size_in_bytes))?,
        .too_large => return error.UnexpectedTooLarge,
    }

    const over_entry: [1]ListCountEntry = [ ListCountEntry{ list: .bytes, count: largest_bytes + 1 } ];
    switch (planSections(countsOf(over_entry[0..]))) {
        .ok => return error.ExpectedTooLarge,
        .too_large fail => std.testing.expectEqual(@as(u64, @as(u64, 1) << 32), fail.bytes)?,
    }

    const elem_size = ProgramList.modules.elementSize();
    const over_count = (@as(u64, 1) << 32) / elem_size + 1;
    const mod_over: [1]ListCountEntry = [ ListCountEntry{ list: .modules, count: over_count } ];
    switch (planSections(countsOf(mod_over[0..]))) {
        .ok => return error.ExpectedTooLarge,
        .too_large fail => std.testing.expectEqual(roundUp(HEADER_SIZE_IN_BYTES + over_count * elem_size, 8), fail.bytes)?,
    }

    const sat_entries: [2]ListCountEntry = [
        ListCountEntry{ list: .modules, count: std.math.maxInt(u64) },
        ListCountEntry{ list: .functions, count: std.math.maxInt(u64) },
    ];
    switch (planSections(countsOf(sat_entries[0..]))) {
        .ok => return error.ExpectedTooLarge,
        .too_large fail => std.testing.expect(fail.bytes > std.math.maxInt(u64) - 8)?,
    }
}

pub fn testFirstIndicesAndStringTaskWriting()! {
    const c0: [2]ListCountEntry = [
        ListCountEntry{ list: .words, count: 3 },
        ListCountEntry{ list: .code, count: 10 },
    ];
    const c1: [1]ListCountEntry = [ ListCountEntry{ list: .code, count: 5 } ];
    const c2: [1]ListCountEntry = [ ListCountEntry{ list: .words, count: 2 } ];
    let tasks: [3]LayoutTask = [
        LayoutTask{ counts: countsOf(c0[0..]), first_indices: zeroCounts(), written: false, measured_bytes: 0, reserved_bytes: 0 },
        LayoutTask{ counts: countsOf(c1[0..]), first_indices: zeroCounts(), written: false, measured_bytes: 0, reserved_bytes: 0 },
        LayoutTask{ counts: countsOf(c2[0..]), first_indices: zeroCounts(), written: false, measured_bytes: 0, reserved_bytes: 0 },
    ];
    const totals = setFirstIndices(tasks[0..]);
    std.testing.expectEqual(@as(u64, 5), totals[@intFromEnum(ProgramList.words)])?;
    std.testing.expectEqual(@as(u64, 15), totals[@intFromEnum(ProgramList.code)])?;
    std.testing.expectEqual(@as(u64, 0), tasks[0].first_indices[@intFromEnum(ProgramList.words)])?;
    std.testing.expectEqual(@as(u64, 3), tasks[1].first_indices[@intFromEnum(ProgramList.words)])?;
    std.testing.expectEqual(@as(u64, 10), tasks[1].first_indices[@intFromEnum(ProgramList.code)])?;
    std.testing.expectEqual(@as(u64, 15), tasks[2].first_indices[@intFromEnum(ProgramList.code)])?;

    let str_task = LayoutTask{
        counts: zeroCounts(),
        first_indices: zeroCounts(),
        written: false,
        measured_bytes: 2,
        reserved_bytes: 2,
    };
    std.testing.expect(!str_task.written)?;
    std.testing.expectEqual(str_task.measured_bytes, str_task.reserved_bytes)?;
    str_task.written = true;
    std.testing.expect(str_task.written)?;
}
