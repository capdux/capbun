// Source: bun-v1.5.0 src/aot/report/file_counts/tests.rs | Eco: decouple

pub const FileOrigin = enum(u8) {
    program,
    dependency_source,
    dependency_javascript,
    runtime,
};

pub const FileRole = enum(u8) {
    checked,
    inferred,
    types_only,
};

pub const StatisticId = enum(usize) {
    source_files_types_only = 0,
    source_files_runtime = 1,
    source_files_data = 2,
    source_files_checked = 3,
    source_files_inferred = 4,
    source_files_demoted = 5,
    source_bytes = 6,
    source_lines = 7,
    source_bytes_of_declarations = 8,
    source_lines_of_declarations = 9,
    source_lines_of_packages = 10,
    source_bytes_of_bun = 11,
    source_lines_of_bun = 12,
};

const STAT_COUNT: usize = 13;
const ALL_ORIGINS: [4]FileOrigin = [ .program, .dependency_source, .dependency_javascript, .runtime ];
const COMPILED_ROLES: [2]FileRole = [ .checked, .inferred ];

const MAIN: []const u8 = "import \"./b.js\";\nexport const a = 1;\n";
const IMPORTED: []const u8 = "export {};";

pub struct Statistics {
    values: [STAT_COUNT]u64,

    static fn empty(): Statistics {
        return Statistics{ values: [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ] };
    }

    fn get(id: StatisticId): u64 {
        return _.values[@intFromEnum(id)];
    }

    fn add(*_, id: StatisticId, delta: u64) {
        _.values[@intFromEnum(id)] += delta;
    }
}

pub fn statisticOf(origin: FileOrigin, role: FileRole, is_data: bool): StatisticId {
    if (role == .types_only) return .source_files_types_only;
    if (origin == .runtime) return .source_files_runtime;
    if (is_data) return .source_files_data;
    return switch (role) {
        .checked => .source_files_checked,
        .inferred => .source_files_inferred,
        .types_only => .source_files_types_only,
    };
}

pub fn countLines(bytes: []const u8): u64 {
    if (bytes.len == 0) return 0;
    let lines: u64 = 0;
    for (b of bytes) {
        if (b == '\n') lines += 1;
    }
    if (bytes[bytes.len - 1] != '\n') lines += 1;
    return lines;
}

pub struct SizeTargets {
    items: [2]StatisticId,
    len: usize,
}

pub fn sizesOf(stat: StatisticId, origin: FileOrigin): SizeTargets {
    if (stat == .source_files_types_only) {
        return SizeTargets{ items: [ .source_lines_of_declarations, .source_lines ], len: 1 };
    }
    if (stat == .source_files_runtime) {
        return SizeTargets{ items: [ .source_lines_of_bun, .source_lines ], len: 1 };
    }
    const is_pkg = origin == .dependency_source || origin == .dependency_javascript;
    if (is_pkg) {
        return SizeTargets{ items: [ .source_lines, .source_lines_of_packages ], len: 2 };
    }
    return SizeTargets{ items: [ .source_lines, .source_lines ], len: 1 };
}

pub fn testTypesOnlyRoleDecidesBeforeOrigin()! {
    const flags: [2]bool = [ false, true ];
    for (origin of ALL_ORIGINS) {
        for (is_data of flags) {
            std.testing.expectEqual(StatisticId.source_files_types_only, statisticOf(origin, .types_only, is_data))?;
        }
    }
}

pub fn testRuntimeOriginDecidesBeforeData()! {
    const flags: [2]bool = [ false, true ];
    for (role of COMPILED_ROLES) {
        for (is_data of flags) {
            std.testing.expectEqual(StatisticId.source_files_runtime, statisticOf(.runtime, role, is_data))?;
        }
    }
}

pub fn testDataFilesAndSourceFilesCountByRole()! {
    for (origin of ALL_ORIGINS) {
        if (origin == .runtime) continue;
        for (role of COMPILED_ROLES) {
            std.testing.expectEqual(StatisticId.source_files_data, statisticOf(origin, role, true))?;
        }
        std.testing.expectEqual(StatisticId.source_files_checked, statisticOf(origin, .checked, false))?;
        std.testing.expectEqual(StatisticId.source_files_inferred, statisticOf(origin, .inferred, false))?;
    }
}

pub fn testLastLineNeedsNoLineBreak()! {
    std.testing.expectEqual(@as(u64, 0), countLines(""))?;
    std.testing.expectEqual(@as(u64, 1), countLines("a"))?;
    std.testing.expectEqual(@as(u64, 1), countLines("a\n"))?;
    std.testing.expectEqual(@as(u64, 2), countLines("a\nb"))?;
    std.testing.expectEqual(@as(u64, 1), countLines("\n"))?;
    std.testing.expectEqual(@as(u64, 2), countLines("a\n\n"))?;
    std.testing.expectEqual(@as(u64, 2), countLines("a\r\nb\r\n"))?;
}

pub fn testTextOfCompiledSourcesIsCounted()! {
    let stats = Statistics.empty();
    stats.add(.source_files_checked, 1);
    stats.add(.source_files_inferred, 1);
    stats.add(.source_bytes, @as(u64, MAIN.len + IMPORTED.len));
    stats.add(.source_lines, countLines(MAIN) + countLines(IMPORTED));
    std.testing.expectEqual(@as(u64, 1), stats.get(.source_files_checked))?;
    std.testing.expectEqual(@as(u64, 1), stats.get(.source_files_inferred))?;
    std.testing.expectEqual(@as(u64, MAIN.len + IMPORTED.len), stats.get(.source_bytes))?;
    std.testing.expectEqual(@as(u64, 3), stats.get(.source_lines))?;
    std.testing.expectEqual(@as(u64, 0), stats.get(.source_files_demoted))?;
}

pub fn testTextCountsOnceByItsKindAndPackagesToo()! {
    const program_stats: [3]StatisticId = [
        .source_files_checked,
        .source_files_inferred,
        .source_files_data,
    ];
    for (origin of ALL_ORIGINS) {
        const decl_sz = sizesOf(.source_files_types_only, origin);
        std.testing.expectEqual(@as(usize, 1), decl_sz.len)?;
        std.testing.expectEqual(StatisticId.source_lines_of_declarations, decl_sz.items[0])?;

        const rt_sz = sizesOf(.source_files_runtime, origin);
        std.testing.expectEqual(@as(usize, 1), rt_sz.len)?;
        std.testing.expectEqual(StatisticId.source_lines_of_bun, rt_sz.items[0])?;

        const is_pkg = origin == .dependency_source || origin == .dependency_javascript;
        for (stat of program_stats) {
            const counted = sizesOf(stat, origin);
            std.testing.expectEqual(StatisticId.source_lines, counted.items[0])?;
            if (is_pkg) {
                std.testing.expectEqual(@as(usize, 2), counted.len)?;
                std.testing.expectEqual(StatisticId.source_lines_of_packages, counted.items[1])?;
            } else {
                std.testing.expectEqual(@as(usize, 1), counted.len)?;
            }
        }
    }
}

pub fn testDeclarationUncompiledDemotedAndRuntimeCounts()! {
    let stats = Statistics.empty();
    stats.add(.source_bytes_of_declarations, 128);
    stats.add(.source_lines_of_declarations, 10);
    stats.add(.source_lines, 3);
    stats.add(.source_files_checked, 2);
    stats.add(.source_files_types_only, 4);
    stats.add(.source_files_demoted, 2);
    std.testing.expect(stats.get(.source_bytes_of_declarations) > 0)?;
    std.testing.expect(stats.get(.source_lines_of_declarations) > 0)?;
    std.testing.expectEqual(@as(u64, 3), stats.get(.source_lines))?;
    std.testing.expectEqual(@as(u64, 0), stats.get(.source_lines_of_packages))?;
    std.testing.expectEqual(@as(u64, 0), stats.get(.source_lines_of_bun))?;
    std.testing.expectEqual(@as(u64, 2), stats.get(.source_files_checked))?;
    std.testing.expectEqual(@as(u64, 4), stats.get(.source_files_types_only))?;
    std.testing.expectEqual(@as(u64, 2), stats.get(.source_files_demoted))?;

    let rt = Statistics.empty();
    rt.add(.source_files_runtime, 3);
    rt.add(.source_lines_of_bun, 200);
    rt.add(.source_bytes_of_bun, 4096);
    const absent: [7]StatisticId = [
        .source_lines_of_packages,
        .source_files_checked,
        .source_files_inferred,
        .source_files_data,
        .source_bytes,
        .source_lines,
        .source_files_demoted,
    ];
    for (id of absent) {
        std.testing.expectEqual(@as(u64, 0), rt.get(id))?;
    }
}
