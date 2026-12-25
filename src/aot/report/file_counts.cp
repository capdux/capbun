// Source: bun-v1.5.0 src/aot/report/file_counts.rs | Eco: decouple

import sink from "../diagnostics/sink.cp";

pub const FileOrigin = sink.FileOrigin;

pub enum FileRole: u8 { TypesOnly, Checked, Inferred }

pub enum FileCountStat: u8 {
    SourceFilesTypesOnly,
    SourceFilesRuntime,
    SourceFilesData,
    SourceFilesChecked,
    SourceFilesInferred,
    SourceFilesDemoted,
    SourceBytes,
    SourceLines,
    SourceBytesOfPackages,
    SourceLinesOfPackages,
    SourceBytesOfDeclarations,
    SourceLinesOfDeclarations,
    SourceBytesOfBun,
    SourceLinesOfBun,
    const COUNT: usize = 14;
}

pub struct SizePair { bytes_stat: FileCountStat, lines_stat: FileCountStat }

pub struct SizePairs {
    items: [2]SizePair,
    len: usize,
    fn slice(): []const SizePair { return _.items[0.._.len]; }
}

pub struct FileCountsAccumulator {
    counts: [FileCountStat.COUNT]u64,

    static fn init(): FileCountsAccumulator {
        let arr: [FileCountStat.COUNT]u64 = undefined;
        let i: usize = 0;
        while (i < FileCountStat.COUNT) : (i += 1) { arr[i] = 0; }
        return FileCountsAccumulator{ counts: arr };
    }
    fn count(*_, stat: FileCountStat, delta: u64) { _.counts[@intFromEnum(stat)] += delta; }
    fn get(stat: FileCountStat): u64 { return _.counts[@intFromEnum(stat)]; }
}

pub struct FileEntryInfo {
    is_compiled: bool,
    role: FileRole,
    origin: FileOrigin,
    is_data: bool,
    text: []const u8,
}

pub fn statisticOf(origin: FileOrigin, role: FileRole, is_data: bool): FileCountStat {
    if (role == .TypesOnly) return .SourceFilesTypesOnly;
    if (origin == .Runtime) return .SourceFilesRuntime;
    if (is_data) return .SourceFilesData;
    if (role == .Checked) return .SourceFilesChecked;
    return .SourceFilesInferred;
}

pub fn countLines(text: []const u8): u64 {
    let line_breaks: u64 = 0;
    for (b of text) { if (b == '\n') line_breaks += 1; }
    if (text.len == 0 || text[text.len - 1] == '\n') return line_breaks;
    return line_breaks + 1;
}

pub fn sizesOf(statistic: FileCountStat, origin: FileOrigin): SizePairs {
    const program = SizePair{ bytes_stat: .SourceBytes, lines_stat: .SourceLines };
    const packages = SizePair{ bytes_stat: .SourceBytesOfPackages, lines_stat: .SourceLinesOfPackages };
    const decls = SizePair{ bytes_stat: .SourceBytesOfDeclarations, lines_stat: .SourceLinesOfDeclarations };
    const bun_rt = SizePair{ bytes_stat: .SourceBytesOfBun, lines_stat: .SourceLinesOfBun };
    if (statistic == .SourceFilesTypesOnly) return SizePairs{ items: [decls, decls], len: 1 };
    if (statistic == .SourceFilesRuntime) return SizePairs{ items: [bun_rt, bun_rt], len: 1 };
    if (origin == .DependencySource || origin == .DependencyJavaScript) {
        return SizePairs{ items: [program, packages], len: 2 };
    }
    return SizePairs{ items: [program, program], len: 1 };
}

pub fn countFiles(acc: *FileCountsAccumulator, entries: []const FileEntryInfo, demoted_origins: []const FileOrigin) {
    for (entry of entries) {
        const role: FileRole = if (entry.is_compiled) entry.role else .TypesOnly;
        const stat = statisticOf(entry.origin, role, entry.is_data);
        acc.count(stat, 1);
        const lines = countLines(entry.text);
        const pairs = sizesOf(stat, entry.origin);
        let i: usize = 0;
        while (i < pairs.len) : (i += 1) {
            acc.count(pairs.items[i].bytes_stat, @as(u64, @intCast(entry.text.len)));
            acc.count(pairs.items[i].lines_stat, lines);
        }
    }
    let demoted_count: u64 = 0;
    for (origin of demoted_origins) {
        if (origin != .Runtime && origin != .EvaluatedText) demoted_count += 1;
    }
    acc.count(.SourceFilesDemoted, demoted_count);
}
