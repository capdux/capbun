// Source: bun-v1.5.0 src/aot/emit/tables.rs | Eco: decouple

import layout from "./layout.cp";

pub const RECORDS_PER_TASK: usize = 4096;
pub const STRINGS_PER_TASK: usize = 16384;
pub const PROGRAM_LIST_COUNT: usize = 41;

pub enum ProgramList: u8 {
    Bytes = 0, Words = 1, Strings = 2, PropertyKeys = 3, Types = 4,
    ClassParts = 5, TypeSites = 6, DeclaredTypes = 7, ExpectedResults = 8, Layouts = 9,
    Fields = 10, StaticFields = 11, Variables = 12, Modules = 13, ModuleRequests = 14,
    ModuleExports = 15, SyntheticExports = 16, RequiredNames = 17, ColumnAdjustments = 18, QuotedSources = 19,
    ModuleFailures = 20, AmbiguousExports = 21, SourceStamps = 22, DeclaredRecords = 23, ModuleInstances = 24,
    ModuleLinks = 25, EvalScopes = 26, EvalBindings = 27, DeclaredCaptures = 28, Functions = 29,
    Code = 30, DataNodes = 31, DataMembers = 32, Data = 33, Entries = 34,
    HostReads = 35, RuntimeFunctions = 36, WebAssemblyModules = 37, ReplaceableBuiltins = 38, OpenedNames = 39,
    BuiltinsUsedAtStart = 40,

    fn elementSize(): usize {
        return switch (_) {
            .Bytes => 1,
            .Words, .Code, .BuiltinsUsedAtStart => 4,
            .StaticFields, .AmbiguousExports, .ReplaceableBuiltins, .OpenedNames => 8,
            .ClassParts, .DeclaredTypes, .ColumnAdjustments, .QuotedSources, .SourceStamps, .Entries, .RuntimeFunctions, .WebAssemblyModules => 12,
            .Strings, .TypeSites, .ExpectedResults, .SyntheticExports, .ModuleInstances, .DeclaredCaptures, .DataNodes => 16,
            .ModuleFailures, .DeclaredRecords, .EvalScopes, .DataMembers, .Data, .HostReads => 20,
            .PropertyKeys => 24,
            .ModuleRequests, .RequiredNames, .ModuleLinks => 28,
            .EvalBindings => 36,
            .Fields, .Variables => 40,
            .ModuleExports => 56,
            .Layouts => 68,
            .Types => 72,
            .Functions => 120,
            .Modules => 148,
        };
    }

    fn name(): []const u8 {
        return @tagName(_);
    }
}

pub const ALL_PROGRAM_LISTS: [PROGRAM_LIST_COUNT]ProgramList = [
    .Bytes, .Words, .Strings, .PropertyKeys, .Types,
    .ClassParts, .TypeSites, .DeclaredTypes, .ExpectedResults, .Layouts,
    .Fields, .StaticFields, .Variables, .Modules, .ModuleRequests,
    .ModuleExports, .SyntheticExports, .RequiredNames, .ColumnAdjustments, .QuotedSources,
    .ModuleFailures, .AmbiguousExports, .SourceStamps, .DeclaredRecords, .ModuleInstances,
    .ModuleLinks, .EvalScopes, .EvalBindings, .DeclaredCaptures, .Functions,
    .Code, .DataNodes, .DataMembers, .Data, .Entries,
    .HostReads, .RuntimeFunctions, .WebAssemblyModules, .ReplaceableBuiltins, .OpenedNames,
    .BuiltinsUsedAtStart,
];

pub type ListCounts = [PROGRAM_LIST_COUNT]u64;

pub struct SpanRange {
    first: u32,
    count: u32,
}

pub struct StringTable {
    offsets: std.array_list.Managed(u32),
    lengths: std.array_list.Managed(u32),
    name_classes: std.array_list.Managed(u8),
    builtin_names: std.array_list.Managed(u32),
    data: std.array_list.Managed(u8),

    ~init() {
        _.offsets.deinit();
        _.lengths.deinit();
        _.name_classes.deinit();
        _.builtin_names.deinit();
        _.data.deinit();
    }

    fn len(): usize { return _.offsets.items.len; }

    fn get(index: usize): []const u8 {
        const off = @as(usize, _.offsets.items[index]);
        const length = @as(usize, _.lengths.items[index]);
        return _.data.items[off .. off + length];
    }

    fn bytesOf(start: usize, end: usize): []const u8 {
        if (start >= end || start >= _.offsets.items.len) return "";
        const first_off = @as(usize, _.offsets.items[start]);
        const last_idx = end - 1;
        const last_end = @as(usize, _.offsets.items[last_idx]) + @as(usize, _.lengths.items[last_idx]);
        return _.data.items[first_off..last_end];
    }

    fn nameClass(index: usize): u8 { return _.name_classes.items[index]; }
    fn builtinName(index: usize): u32 { return _.builtin_names.items[index]; }
}

pub struct StringsOfTask {
    table: *const StringTable!,
    start: usize,
    end: usize,

    fn len(): usize { return _.end - _.start; }
    fn bytes(): []const u8 { return unsafe { _.table.bytesOf(_.start, _.end) }; }
    fn byteLen(): usize { return _.bytes().len; }
}

pub struct FunctionRecord {
    words: [30]u32,
    body_code: std.array_list.Managed(u32),

    ~init() { _.body_code.deinit(); }

    fn bodyWordCount(): usize { return _.body_code.items.len; }

    fn unpackBodyInto(dest: []u32) {
        @memcpy(dest[0.._.body_code.items.len], _.body_code.items);
    }

    fn clearBodyCode(*_) { _.body_code.clearRetainingCapacity(); }

    fn countRecords(counts: *ListCounts) {
        counts[@intFromEnum(ProgramList.Code)] += @as(u64, @intCast(_.body_code.items.len));
    }

    fn writeRecord(sections: *SectionWriter, out_words: *std.array_list.Managed(u32))! {
        if (_.body_code.items.len > 0) {
            sections.pushRecords(.Code, _.body_code.items, _.body_code.items.len)?;
        }
        out_words.appendSlice(&_.words)?;
    }
}

pub struct FunctionsOfUnit {
    tables: u32,
    functions: std.array_list.Managed(FunctionRecord),

    ~init() {
        for (*f of _.functions.items) f.~init();
        _.functions.deinit();
    }
}

pub struct TableIds {
    strings: std.array_list.Managed(u32),
    property_keys: std.array_list.Managed(u32),
    types: std.array_list.Managed(u32),
    type_sites: std.array_list.Managed(u32),
    expected_results: std.array_list.Managed(u32),
    layouts: std.array_list.Managed(u32),
    variables: std.array_list.Managed(u32),
    modules: std.array_list.Managed(u32),
    module_failures: std.array_list.Managed(u32),
    eval_scopes: std.array_list.Managed(u32),
    functions: std.array_list.Managed(u32),
    data: std.array_list.Managed(u32),

    ~init() {
        _.strings.deinit(); _.property_keys.deinit(); _.types.deinit(); _.type_sites.deinit();
        _.expected_results.deinit(); _.layouts.deinit(); _.variables.deinit(); _.modules.deinit();
        _.module_failures.deinit(); _.eval_scopes.deinit(); _.functions.deinit(); _.data.deinit();
    }
}

pub struct LinkedFunctions {
    lists: std.array_list.Managed(FunctionsOfUnit),
    tables: std.array_list.Managed(TableIds),

    ~init() {
        for (*l of _.lists.items) l.~init();
        _.lists.deinit();
        for (*t of _.tables.items) t.~init();
        _.tables.deinit();
    }

    fn functionCount(): usize {
        let total: usize = 0;
        for (l of _.lists.items) total += l.functions.items.len;
        return total;
    }
}

pub struct GenericRecord {
    words: [4]u32,
    word_count: u8,
}

pub struct TableSlice {
    list: ProgramList,
    records: []const GenericRecord,

    fn measure(counts: *ListCounts) {
        counts[@intFromEnum(_.list)] += @as(u64, @intCast(_.records.len));
    }

    fn write(allocator: std.mem.Allocator, sections: *SectionWriter)! {
        let words = std.array_list.Managed(u32).init(allocator);
        defer words.deinit();
        const per = _.list.elementSize() / 4;
        words.ensureTotalCapacity(_.records.len * per)?;
        for (rec of _.records) {
            const wc = @min(@as(usize, rec.word_count), 4);
            words.appendSlice(rec.words[0..wc])?;
        }
        sections.pushRecords(_.list, words.items, _.records.len)?;
    }
}

pub struct SectionWriter {
    next_indices: ListCounts,
    counts: ListCounts,
    word_buffers: [PROGRAM_LIST_COUNT]std.array_list.Managed(u32),
    blobs: std.array_list.Managed([]const u8),

    static fn init(allocator: std.mem.Allocator, first_indices: ListCounts): SectionWriter {
        let bufs: [PROGRAM_LIST_COUNT]std.array_list.Managed(u32) = undefined;
        for (i of 0..PROGRAM_LIST_COUNT) {
            bufs[i] = std.array_list.Managed(u32).init(allocator);
        }
        return SectionWriter{
            next_indices: first_indices,
            counts: @splat(@as(u64, 0)),
            word_buffers: bufs,
            blobs: std.array_list.Managed([]const u8).init(allocator),
        };
    }

    ~init() {
        for (i of 0..PROGRAM_LIST_COUNT) _.word_buffers[i].deinit();
        _.blobs.deinit();
    }

    fn reserve(*_, list: ProgramList, word_count: usize)! {
        _.word_buffers[@intFromEnum(list)].ensureTotalCapacity(word_count)?;
    }

    fn pushBytes(*_, data: []const u8): SpanRange! {
        const idx = @intFromEnum(ProgramList.Bytes);
        const first = @as(u32, @intCast(_.next_indices[idx]));
        _.blobs.append(data)?;
        _.counts[idx] += @as(u64, @intCast(data.len));
        _.next_indices[idx] += @as(u64, @intCast(data.len));
        return SpanRange{ first: first, count: @as(u32, @intCast(data.len)) };
    }

    fn pushRecords(*_, list: ProgramList, words: []const u32, count: usize)! {
        const idx = @intFromEnum(list);
        _.word_buffers[idx].appendSlice(words)?;
        _.counts[idx] += @as(u64, @intCast(count));
        _.next_indices[idx] += @as(u64, @intCast(count));
    }

    fn countOf(list: ProgramList): u64 { return _.counts[@intFromEnum(list)]; }
    fn nextIndex(list: ProgramList): u64 { return _.next_indices[@intFromEnum(list)]; }
    fn wordsOf(list: ProgramList): []const u32 { return _.word_buffers[@intFromEnum(list)].items; }
}

pub struct ProgramTables {
    strings: StringTable,
    tables: [PROGRAM_LIST_COUNT]std.array_list.Managed(GenericRecord),
    functions_empty: bool,
}

pub fn createTableTasks(allocator: std.mem.Allocator, program: *const ProgramTables!): std.array_list.Managed(layout.EmitTask)! {
    let tasks = std.array_list.Managed(layout.EmitTask).init(allocator);
    for (list of ALL_PROGRAM_LISTS) {
        if (list == .Strings) {
            const tbl: *const StringTable! = unsafe { &program.strings };
            addStrings(allocator, *tasks, tbl)?;
        } else if (@intFromEnum(list) <= @intFromEnum(ProgramList.BuiltinsUsedAtStart)) {
            const recs = unsafe { program.tables[@intFromEnum(list)].items };
            addTable(allocator, *tasks, list, recs)?;
        }
    }
    return move tasks;
}

fn addStrings(allocator: std.mem.Allocator, tasks: *std.array_list.Managed(layout.EmitTask), table: *const StringTable!)! {
    const total = unsafe { table.len() };
    const limit = @max(total, 1);
    let start: usize = 0;
    while (start < limit) : (start += STRINGS_PER_TASK) {
        const end = @min(total, start + STRINGS_PER_TASK);
        tasks.append(createTask(allocator, layout.Source{ Strings: StringsOfTask{ table: table, start: start, end: end } }))?;
    }
}

fn addTable(allocator: std.mem.Allocator, tasks: *std.array_list.Managed(layout.EmitTask), list: ProgramList, records: []const GenericRecord)! {
    let offset: usize = 0;
    while (offset < records.len) : (offset += RECORDS_PER_TASK) {
        const end = @min(records.len, offset + RECORDS_PER_TASK);
        tasks.append(createTask(allocator, layout.Source{ Table: TableSlice{ list: list, records: records[offset..end] } }))?;
    }
}

pub fn createTask(allocator: std.mem.Allocator, move source: layout.Source): layout.EmitTask {
    return layout.EmitTask{
        source: move source,
        counts: @splat(@as(u64, 0)),
        first_indices: @splat(@as(u64, 0)),
        outputs: std.array_list.Managed(layout.OutputSlice).init(allocator),
    };
}

pub fn writeStrings(allocator: std.mem.Allocator, strings: StringsOfTask, sections: *SectionWriter)! {
    const span = sections.pushBytes(strings.bytes())?;
    let offset = span.first;
    let words = std.array_list.Managed(u32).init(allocator);
    defer words.deinit();
    words.ensureTotalCapacity(strings.len() * 4)?;
    for (id of strings.start..strings.end) {
        const length = @as(u32, @intCast(unsafe { strings.table.get(id).len }));
        const name_class = @as(u32, unsafe { strings.table.nameClass(id) });
        const builtin_name = unsafe { strings.table.builtinName(id) };
        words.appendAssumeCapacity(offset);
        words.appendAssumeCapacity(length);
        words.appendAssumeCapacity(name_class);
        words.appendAssumeCapacity(builtin_name);
        offset += length;
    }
    std.debug.assert(@as(u64, offset) == sections.nextIndex(.Bytes));
    sections.pushRecords(.Strings, words.items, strings.len())?;
}
