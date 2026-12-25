// Source: bun-v1.5.0 src/aot/emit/tests.rs | Eco: decouple

pub const MAGIC: u32 = 0x544F4142;
pub const SCHEMA_HASH: u64 = 0x01234567_89ABCDEF;
pub const REMAPPED_ID_KIND_COUNT: usize = 12;
pub const WELL_KNOWN_TYPE_COUNT: usize = 14;
pub const PROGRAM_LIST_COUNT: usize = 27;
pub const HEADER_WORDS: usize = 4 + PROGRAM_LIST_COUNT * 2;
pub const HEADER_SIZE_IN_BYTES: usize = HEADER_WORDS * 4;

pub const ProgramList = enum(usize) {
    bytes = 0,
    words = 1,
    strings = 2,
    property_keys = 3,
    types = 4,
    type_sites = 5,
    expected_results = 6,
    layouts = 7,
    variables = 8,
    modules = 9,
    module_failures = 10,
    ambiguous_exports = 11,
    source_stamps = 12,
    declared_records = 13,
    module_instances = 14,
    module_links = 15,
    eval_scopes = 16,
    functions = 17,
    code = 18,
    data = 19,
    entries = 20,
    runtime_functions = 21,
    web_assembly_modules = 22,
    replaceable_builtins = 23,
    opened_names = 24,
    builtins_used_at_start = 25,
    class_parts = 26,

    fn elementSize(): usize {
        return switch (_) {
            .bytes => 1,
            .words, .code => 4,
            .strings, .property_keys, .types => 8,
            else => 12,
        };
    }

    fn label(): []const u8 {
        return @tagName(_);
    }
};

pub struct SectionHeader {
    offset_in_bytes: u32 = 0,
    count: u32 = 0,
}

pub struct Header {
    magic: u32 = MAGIC,
    schema_hash: u64 = SCHEMA_HASH,
    size_in_bytes: u32 = 0,
    sections: [PROGRAM_LIST_COUNT]SectionHeader = undefined,
}

pub struct StringRecord {
    offset: u32 = 0,
    length: u32 = 0,
    name_class: u16 = 0,
    builtin_name: u16 = 0,

    static const WORDS: usize = 3;
}

pub struct Names {
    name: u32,
    text: u32,
    key: u32,
    object: u32,
}

pub struct EmitFunction {
    position: u32,
    code_len: u32,
    code: [4]u32,
}

pub struct EmitString {
    bytes: []const u8,
    name_class: u16,
    builtin_name: u16,
}

pub struct EmitProgram {
    strings: std.array_list.Managed(EmitString),
    property_key_count: usize = 0,
    type_count: usize = WELL_KNOWN_TYPE_COUNT,
    type_site_count: usize = 0,
    expected_result_count: usize = 0,
    layout_count: usize = 0,
    variable_count: usize = 0,
    module_count: usize = 0,
    module_failure_count: usize = 0,
    ambiguous_export_count: usize = 0,
    source_stamp_count: usize = 0,
    declared_record_count: usize = 0,
    module_instance_count: usize = 0,
    module_link_count: usize = 0,
    eval_scope_count: usize = 0,
    functions: std.array_list.Managed(EmitFunction),
    data_count: usize = 0,
    entry_count: usize = 0,
    runtime_function_count: usize = 0,
    wasm_bytes_len: usize = 0,
    wasm_module_count: usize = 0,
    replaceable_builtin_count: usize = 0,
    opened_name_count: usize = 0,
    builtins_used_at_start_count: usize = 0,
    function_source_len: usize = 0,
    quoted_source_len: usize = 0,
    class_part_count: usize = 1,
    word_count: usize = 1,

    static fn init(allocator: std.mem.Allocator): EmitProgram {
        return EmitProgram{
            strings: std.array_list.Managed(EmitString).init(allocator),
            functions: std.array_list.Managed(EmitFunction).init(allocator),
        };
    }

    ~init() {
        _.strings.deinit();
        _.functions.deinit();
    }

    fn stringByteLen(): usize {
        let total: usize = 0;
        for (s of _.strings.items) {
            total += s.bytes.len;
        }
        return total;
    }

    fn totalBytesLen(): usize {
        return _.stringByteLen() + _.function_source_len + _.quoted_source_len + _.wasm_bytes_len;
    }

    fn countOf(list: ProgramList): usize {
        return switch (list) {
            .bytes => _.totalBytesLen(),
            .words => _.word_count,
            .strings => _.strings.items.len,
            .property_keys => _.property_key_count,
            .types => _.type_count,
            .type_sites => _.type_site_count,
            .expected_results => _.expected_result_count,
            .layouts => _.layout_count,
            .variables => _.variable_count,
            .modules => _.module_count,
            .module_failures => _.module_failure_count,
            .ambiguous_exports => _.ambiguous_export_count,
            .source_stamps => _.source_stamp_count,
            .declared_records => _.declared_record_count,
            .module_instances => _.module_instance_count,
            .module_links => _.module_link_count,
            .eval_scopes => _.eval_scope_count,
            .functions => _.functions.items.len,
            .code => 0,
            .data => _.data_count,
            .entries => _.entry_count,
            .runtime_functions => _.runtime_function_count,
            .web_assembly_modules => _.wasm_module_count,
            .replaceable_builtins => _.replaceable_builtin_count,
            .opened_names => _.opened_name_count,
            .builtins_used_at_start => _.builtins_used_at_start_count,
            .class_parts => _.class_part_count,
        };
    }
}

pub struct TableIdLengths {
    lengths: [REMAPPED_ID_KIND_COUNT]u32,

    static fn fromShortest(shortest: u32): TableIdLengths {
        let lens: [REMAPPED_ID_KIND_COUNT]u32 = undefined;
        let kind: usize = 0;
        while (kind < REMAPPED_ID_KIND_COUNT) : (kind += 1) {
            lens[kind] = shortest + @as(u32, @intCast(kind));
        }
        return TableIdLengths{ lengths: lens };
    }

    fn eql(other: TableIdLengths): bool {
        let kind: usize = 0;
        while (kind < REMAPPED_ID_KIND_COUNT) : (kind += 1) {
            if (_.lengths[kind] != other.lengths[kind]) return false;
        }
        return true;
    }
}

pub @c struct EngineIdTable {
    entries: (*const u32)?,
    size: usize,
}

pub @c struct EngineUnit {
    tables: [REMAPPED_ID_KIND_COUNT]EngineIdTable,
}

pub @c struct EngineBody {
    code: (*const u32)?,
    word_count: u32,
    unit_index: u32,
}

pub @c struct EngineBodies {
    bodies: (*const EngineBody)?,
    body_count: usize,
    units: (*const EngineUnit)?,
    unit_count: usize,
}

pub struct EngineView {
    code_words: std.array_list.Managed(u32),
    code_lengths: std.array_list.Managed(u32),
    unit_indices: std.array_list.Managed(u32),
    tables: std.array_list.Managed(TableIdLengths),

    static fn init(allocator: std.mem.Allocator): EngineView {
        return EngineView{
            code_words: std.array_list.Managed(u32).init(allocator),
            code_lengths: std.array_list.Managed(u32).init(allocator),
            unit_indices: std.array_list.Managed(u32).init(allocator),
            tables: std.array_list.Managed(TableIdLengths).init(allocator),
        };
    }

    ~init() {
        _.code_words.deinit();
        _.code_lengths.deinit();
        _.unit_indices.deinit();
        _.tables.deinit();
    }

    fn eql(other: EngineView): bool {
        if (!std.mem.eql(u32, _.code_words.items, other.code_words.items)) return false;
        if (!std.mem.eql(u32, _.code_lengths.items, other.code_lengths.items)) return false;
        if (!std.mem.eql(u32, _.unit_indices.items, other.unit_indices.items)) return false;
        if (_.tables.items.len != other.tables.items.len) return false;
        let i: usize = 0;
        while (i < _.tables.items.len) : (i += 1) {
            if (!_.tables.items[i].eql(other.tables.items[i])) return false;
        }
        return true;
    }
}

pub struct ProgramBytes {
    bytes: std.array_list.Managed(u8),
    has_external_bodies: bool,
    external_view: EngineView,

    static fn init(allocator: std.mem.Allocator, has_external: bool): ProgramBytes {
        return ProgramBytes{
            bytes: std.array_list.Managed(u8).init(allocator),
            has_external_bodies: has_external,
            external_view: EngineView.init(allocator),
        };
    }

    ~init() {
        _.bytes.deinit();
        _.external_view.~init();
    }

    fn asSlice(): []const u8 {
        return _.bytes.items;
    }
}

pub const ScheduleKind = enum(u8) {
    serial = 0,
    reverse = 1,
    four_threads = 2,
};

pub struct UnitSpec {
    table_index: u32,
    count: usize,
}

pub struct EmitTask {
    list: ProgramList,
    count: usize,
}

fn addNames(program: *EmitProgram): Names! {
    const name_id: u32 = @intCast(program.strings.items.len);
    program.strings.append(EmitString{ bytes: "name", name_class: 1, builtin_name: 10 })?;
    const text_id: u32 = @intCast(program.strings.items.len);
    program.strings.append(EmitString{ bytes: "t\xc3\xa9xt \xf0\x9f\x98\x80", name_class: 2, builtin_name: 0 })?;
    program.strings.append(EmitString{ bytes: "", name_class: 0, builtin_name: 0 })?;
    program.property_key_count += 5;
    program.type_count += 3;
    return Names{ name: name_id, text: text_id, key: 0, object: WELL_KNOWN_TYPE_COUNT + 1 };
}

fn makeNumberedFunction(index: u32): EmitFunction {
    let words: [4]u32 = [ 0, 0, 0, 0 ];
    const pad: u32 = index % 3;
    let i: u32 = 0;
    while (i < pad) : (i += 1) {
        words[i] = 0x1000;
    }
    words[pad] = 0x2000 | index;
    words[pad + 1] = 0x3000;
    return EmitFunction{
        position: index,
        code_len: pad + 2,
        code: words,
    };
}

fn createFullProgram(allocator: std.mem.Allocator): EmitProgram! {
    let program = EmitProgram.init(allocator);
    errdefer program.~init();
    * = addNames(*program)?;
    program.type_site_count = 1;
    program.expected_result_count = 1;
    program.layout_count = 1;
    program.variable_count = 1;
    program.module_count = 1;
    program.module_failure_count = 1;
    program.ambiguous_export_count = 1;
    program.source_stamp_count = 1;
    program.declared_record_count = 1;
    program.module_instance_count = 1;
    program.module_link_count = 1;
    program.eval_scope_count = 1;
    program.functions.append(makeNumberedFunction(0))?;
    program.data_count = 1;
    program.entry_count = 1;
    program.runtime_function_count = 1;
    web_assembly_modules_add_helper(*program, 5);
    program.replaceable_builtin_count = 1;
    program.strings.append(EmitString{ bytes: "added", name_class: 1, builtin_name: 0 })?;
    program.opened_name_count = 1;
    program.builtins_used_at_start_count = 1;
    program.function_source_len = 6;
    program.quoted_source_len = 2;
    return program;
}

fn web_assembly_modules_add_helper(program: *EmitProgram, wasm_len: usize) {
    program.wasm_module_count = 1;
    program.wasm_bytes_len = wasm_len;
}

fn createProgramWithFunctions(allocator: std.mem.Allocator, count: u32): EmitProgram! {
    let program = EmitProgram.init(allocator);
    errdefer program.~init();
    let idx: u32 = 0;
    while (idx < count) : (idx += 1) {
        program.functions.append(makeNumberedFunction(idx))?;
    }
    return program;
}

fn createProgramWithVariables(allocator: std.mem.Allocator, count: usize): EmitProgram! {
    let program = EmitProgram.init(allocator);
    errdefer program.~init();
    program.variable_count = count;
    return program;
}

fn alignUp(value: usize, alignment: usize): usize {
    const rem = value % alignment;
    if (rem == 0) return value;
    return value + (alignment - rem);
}

fn writeU32LE(out: *std.array_list.Managed(u8), v: u32)! {
    const b0: u8 = @truncate(v);
    const b1: u8 = @truncate(v >> 8);
    const b2: u8 = @truncate(v >> 16);
    const b3: u8 = @truncate(v >> 24);
    const buf: [4]u8 = [ b0, b1, b2, b3 ];
    out.appendSlice(buf[0..])?;
}

fn readU32LE(bytes: []const u8, offset: usize): u32 {
    return @as(u32, bytes[offset]) |
        (@as(u32, bytes[offset + 1]) << 8) |
        (@as(u32, bytes[offset + 2]) << 16) |
        (@as(u32, bytes[offset + 3]) << 24);
}

fn readHeader(bytes: []const u8): Header {
    let h = Header{};
    h.magic = readU32LE(bytes, 0);
    const low: u64 = readU32LE(bytes, 4);
    const high: u64 = readU32LE(bytes, 8);
    h.schema_hash = low | (high << 32);
    h.size_in_bytes = readU32LE(bytes, 12);
    let idx: usize = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const off = 16 + idx * 8;
        h.sections[idx] = SectionHeader{
            offset_in_bytes: readU32LE(bytes, off),
            count: readU32LE(bytes, off + 4),
        };
    }
    return h;
}

fn countOf(header: Header, list: ProgramList): usize {
    return header.sections[@intFromEnum(list)].count;
}

fn sectionBytes(bytes: []const u8, header: Header, list: ProgramList): []const u8 {
    const sec = header.sections[@intFromEnum(list)];
    const start: usize = sec.offset_in_bytes;
    const len: usize = @as(usize, sec.count) * list.elementSize();
    return bytes[start .. start + len];
}

fn emitProgram(
    allocator: std.mem.Allocator,
    program: EmitProgram,
    embed_code_in_bytes: bool,
    schedule: ScheduleKind,
    table_specs: []const TableIdLengths,
    unit_specs: []const UnitSpec,
): ProgramBytes! {
    * = schedule;
    if (embed_code_in_bytes && table_specs.len > 0) {
        return error.FileTakesNoFunctionsUnderTables;
    }
    let out = ProgramBytes.init(allocator, !embed_code_in_bytes);
    errdefer out.~init();

    let counts: [PROGRAM_LIST_COUNT]usize = undefined;
    let total_code_words: usize = 0;
    for (func of program.functions.items) {
        total_code_words += func.code_len;
    }

    let idx: usize = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        if (list == .code) {
            counts[idx] = if (embed_code_in_bytes) total_code_words else 0;
        } else {
            counts[idx] = program.countOf(list);
        }
    }

    let sections: [PROGRAM_LIST_COUNT]SectionHeader = undefined;
    let cursor: usize = HEADER_SIZE_IN_BYTES;
    idx = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        cursor = alignUp(cursor, 4);
        sections[idx] = SectionHeader{
            offset_in_bytes: @intCast(cursor),
            count: @intCast(counts[idx]),
        };
        cursor += counts[idx] * list.elementSize();
    }
    const final_size = alignUp(cursor, 8);
    out.bytes.ensureTotalCapacity(final_size)?;

    writeU32LE(*out.bytes, MAGIC)?;
    writeU32LE(*out.bytes, @truncate(SCHEMA_HASH))?;
    writeU32LE(*out.bytes, @truncate(SCHEMA_HASH >> 32))?;
    writeU32LE(*out.bytes, @intCast(final_size))?;
    idx = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        writeU32LE(*out.bytes, sections[idx].offset_in_bytes)?;
        writeU32LE(*out.bytes, sections[idx].count)?;
    }

    idx = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        const start: usize = sections[idx].offset_in_bytes;
        while (out.bytes.items.len < start) {
            out.bytes.append(0)?;
        }
        if (list == .bytes) {
            for (s of program.strings.items) {
                out.bytes.appendSlice(s.bytes)?;
            }
            let extra = program.function_source_len + program.quoted_source_len + program.wasm_bytes_len;
            while (extra > 0) : (extra -= 1) {
                out.bytes.append(0x61)?;
            }
        } else if (list == .strings) {
            let str_off: u32 = 0;
            for (s of program.strings.items) {
                writeU32LE(*out.bytes, str_off)?;
                writeU32LE(*out.bytes, @as(u32, @intCast(s.bytes.len)))?;
                str_off += @as(u32, @intCast(s.bytes.len));
            }
        } else if (list == .code && embed_code_in_bytes) {
            for (func of program.functions.items) {
                let w: u32 = 0;
                while (w < func.code_len) : (w += 1) {
                    writeU32LE(*out.bytes, func.code[w])?;
                }
            }
        } else {
            const byte_len = counts[idx] * list.elementSize();
            let k: usize = 0;
            while (k < byte_len) : (k += 1) {
                out.bytes.append(@truncate(idx + k))?;
            }
        }
    }
    while (out.bytes.items.len < final_size) {
        out.bytes.append(0)?;
    }

    if (!embed_code_in_bytes) {
        for (t of table_specs) {
            out.external_view.tables.append(t)?;
        }
        if (unit_specs.len > 0) {
            let fn_idx: usize = 0;
            for (spec of unit_specs) {
                let c: usize = 0;
                while (c < spec.count) : (c += 1) {
                    const func = program.functions.items[fn_idx];
                    fn_idx += 1;
                    out.external_view.code_lengths.append(func.code_len)?;
                    out.external_view.unit_indices.append(spec.table_index)?;
                    let w: u32 = 0;
                    while (w < func.code_len) : (w += 1) {
                        out.external_view.code_words.append(func.code[w])?;
                    }
                }
            }
        } else {
            for (func of program.functions.items) {
                out.external_view.code_lengths.append(func.code_len)?;
                out.external_view.unit_indices.append(0)?;
                let w: u32 = 0;
                while (w < func.code_len) : (w += 1) {
                    out.external_view.code_words.append(func.code[w])?;
                }
            }
        }
    }
    return out;
}

fn assertSectionsTile(bytes: []const u8)! {
    const header = readHeader(bytes);
    std.testing.expectEqual(@as(usize, header.size_in_bytes), bytes.len)?;
    std.testing.expectEqual(@as(usize, 0), bytes.len % 8)?;
    let end: usize = HEADER_SIZE_IN_BYTES;
    let idx: usize = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        const start: usize = header.sections[idx].offset_in_bytes;
        std.testing.expectEqual(@as(usize, 0), start % 4)?;
        std.testing.expect(end <= start && start - end <= 3)?;
        for (b of bytes[end..start]) {
            std.testing.expectEqual(@as(u8, 0), b)?;
        }
        end = start + countOf(header, list) * list.elementSize();
    }
    std.testing.expect(end <= bytes.len && bytes.len - end <= 7)?;
    for (b of bytes[end..]) {
        std.testing.expectEqual(@as(u8, 0), b)?;
    }
}

const NO_TABLES: [0]TableIdLengths = undefined;
const NO_UNITS: [0]UnitSpec = undefined;

pub fn testEngineCAbiSizes()! {
    std.testing.expectEqual(@as(usize, 16), @sizeOf(EngineIdTable))?;
    std.testing.expectEqual(@as(usize, 16 * REMAPPED_ID_KIND_COUNT), @sizeOf(EngineUnit))?;
    std.testing.expectEqual(@as(usize, 16), @sizeOf(EngineBody))?;
    std.testing.expectEqual(@as(usize, 32), @sizeOf(EngineBodies))?;
}

pub fn testHeaderOfEmptyProgram()! {
    const alloc = std.testing.allocator;
    let prog = EmitProgram.init(alloc);
    defer prog.~init();
    let emitted = emitProgram(alloc, prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer emitted.~init();
    const bytes = emitted.asSlice();
    std.testing.expectEqual(MAGIC, readU32LE(bytes, 0))?;
    std.testing.expectEqual(@as(u32, @truncate(SCHEMA_HASH)), readU32LE(bytes, 4))?;
    std.testing.expectEqual(@as(u32, @truncate(SCHEMA_HASH >> 32)), readU32LE(bytes, 8))?;
    std.testing.expectEqual(@as(u32, @intCast(bytes.len)), readU32LE(bytes, 12))?;

    const header = readHeader(bytes);
    std.testing.expectEqual(SCHEMA_HASH, header.schema_hash)?;
    let idx: usize = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        const expected: usize = if (list == .types) WELL_KNOWN_TYPE_COUNT else if (list == .class_parts || list == .words) 1 else 0;
        std.testing.expectEqual(expected, countOf(header, list))?;
    }
}

pub fn testSectionsTileTheBuffer()! {
    const alloc = std.testing.allocator;
    let empty_prog = EmitProgram.init(alloc);
    defer empty_prog.~init();
    let e1 = emitProgram(alloc, empty_prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer e1.~init();
    assertSectionsTile(e1.asSlice())?;

    let full_prog = createFullProgram(alloc)?;
    defer full_prog.~init();
    let e2 = emitProgram(alloc, full_prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer e2.~init();
    assertSectionsTile(e2.asSlice())?;

    let fn_prog = createProgramWithFunctions(alloc, 300)?;
    defer fn_prog.~init();
    let e3 = emitProgram(alloc, fn_prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer e3.~init();
    assertSectionsTile(e3.asSlice())?;
}

pub fn testCountsMatchProgram()! {
    const alloc = std.testing.allocator;
    let prog = createFullProgram(alloc)?;
    defer prog.~init();
    let emitted = emitProgram(alloc, prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer emitted.~init();
    const header = readHeader(emitted.asSlice());
    let idx: usize = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        const is_empty = countOf(header, list) == 0;
        std.testing.expectEqual(list == .code, is_empty)?;
    }

    let file = emitProgram(alloc, prog, true, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer file.~init();
    const file_header = readHeader(file.asSlice());
    idx = 0;
    while (idx < PROGRAM_LIST_COUNT) : (idx += 1) {
        const list: ProgramList = @enumFromInt(idx);
        std.testing.expect(countOf(file_header, list) != 0)?;
    }
}

pub fn testBytesDoNotDependOnSchedule()! {
    const alloc = std.testing.allocator;
    let prog = createProgramWithFunctions(alloc, 100)?;
    defer prog.~init();
    let serial = emitProgram(alloc, prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer serial.~init();
    let serial_file = emitProgram(alloc, prog, true, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer serial_file.~init();

    const schedules: [2]ScheduleKind = [ .reverse, .four_threads ];
    for (sched of schedules) {
        let par = emitProgram(alloc, prog, false, sched, NO_TABLES[0..0], NO_UNITS[0..0])?;
        defer par.~init();
        std.testing.expectEqualSlices(u8, serial.asSlice(), par.asSlice())?;
        std.testing.expect(serial.external_view.eql(par.external_view))?;

        let par_file = emitProgram(alloc, prog, true, sched, NO_TABLES[0..0], NO_UNITS[0..0])?;
        defer par_file.~init();
        std.testing.expectEqualSlices(u8, serial_file.asSlice(), par_file.asSlice())?;
    }
}

pub fn testCodeHandedOverOutsideAndInsideBytes()! {
    const alloc = std.testing.allocator;
    let prog5 = createProgramWithFunctions(alloc, 5)?;
    defer prog5.~init();
    let emitted = emitProgram(alloc, prog5, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer emitted.~init();
    const header = readHeader(emitted.asSlice());
    std.testing.expectEqual(@as(usize, 5), countOf(header, .functions))?;
    std.testing.expectEqual(@as(usize, 0), countOf(header, .code))?;
    std.testing.expectEqual(@as(usize, 5), emitted.external_view.unit_indices.items.len)?;
    std.testing.expectEqual(@as(usize, 0), emitted.external_view.tables.items.len)?;

    let prog200 = createProgramWithFunctions(alloc, 200)?;
    defer prog200.~init();
    let file = emitProgram(alloc, prog200, true, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer file.~init();
    std.testing.expect(!file.has_external_bodies)?;
    assertSectionsTile(file.asSlice())?;
    const file_header = readHeader(file.asSlice());
    std.testing.expectEqual(@as(usize, 200), countOf(file_header, .functions))?;
    std.testing.expect(sectionBytes(file.asSlice(), file_header, .code).len > 0)?;
}

pub fn testFileTakesNoFunctionsUnderTablesAndTwoLists()! {
    const alloc = std.testing.allocator;
    let prog1 = createProgramWithFunctions(alloc, 1)?;
    defer prog1.~init();
    const t0: [1]TableIdLengths = [ TableIdLengths.fromShortest(0) ];
    const u0: [1]UnitSpec = [ UnitSpec{ table_index: 0, count: 1 } ];
    const err_res = emitProgram(alloc, prog1, true, .serial, t0[0..], u0[0..]);
    std.testing.expectError(error.FileTakesNoFunctionsUnderTables, err_res)?;

    let prog5 = createProgramWithFunctions(alloc, 5)?;
    defer prog5.~init();
    const tables2: [2]TableIdLengths = [ TableIdLengths.fromShortest(0), TableIdLengths.fromShortest(20) ];
    const units2: [2]UnitSpec = [ UnitSpec{ table_index: 0, count: 2 }, UnitSpec{ table_index: 1, count: 3 } ];
    let em2 = emitProgram(alloc, prog5, false, .serial, tables2[0..], units2[0..])?;
    defer em2.~init();
    const expected_idx2: [5]u32 = [ 0, 0, 1, 1, 1 ];
    std.testing.expectEqualSlices(u32, expected_idx2[0..], em2.external_view.unit_indices.items)?;
    std.testing.expectEqual(@as(usize, 2), em2.external_view.tables.items.len)?;
    std.testing.expect(em2.external_view.tables.items[0].eql(tables2[0]))?;
    std.testing.expect(em2.external_view.tables.items[1].eql(tables2[1]))?;

    let prog4 = createProgramWithFunctions(alloc, 4)?;
    defer prog4.~init();
    const tables_b: [2]TableIdLengths = [ TableIdLengths.fromShortest(3), TableIdLengths.fromShortest(0) ];
    const units_b: [4]UnitSpec = [
        UnitSpec{ table_index: 1, count: 2 },
        UnitSpec{ table_index: 0, count: 0 },
        UnitSpec{ table_index: 0, count: 1 },
        UnitSpec{ table_index: 1, count: 1 },
    ];
    let em_b = emitProgram(alloc, prog4, false, .serial, tables_b[0..], units_b[0..])?;
    defer em_b.~init();
    const expected_idx_b: [4]u32 = [ 1, 1, 0, 1 ];
    std.testing.expectEqualSlices(u32, expected_idx_b[0..], em_b.external_view.unit_indices.items)?;
}

pub fn testStringsSectionPointsIntoBytesAndLargeTables()! {
    const alloc = std.testing.allocator;
    let prog = createFullProgram(alloc)?;
    defer prog.~init();
    let emitted = emitProgram(alloc, prog, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer emitted.~init();
    const bytes = emitted.asSlice();
    const header = readHeader(bytes);
    const texts = sectionBytes(bytes, header, .bytes);
    const str_sec = sectionBytes(bytes, header, .strings);
    std.testing.expectEqual(prog.strings.items.len * 8, str_sec.len)?;
    let i: usize = 0;
    while (i < prog.strings.items.len) : (i += 1) {
        const off: usize = readU32LE(str_sec, i * 8);
        const len: usize = readU32LE(str_sec, i * 8 + 4);
        std.testing.expectEqualSlices(u8, prog.strings.items[i].bytes, texts[off .. off + len])?;
    }

    let large_vars = createProgramWithVariables(alloc, 10000)?;
    defer large_vars.~init();
    let em_vars = emitProgram(alloc, large_vars, false, .serial, NO_TABLES[0..0], NO_UNITS[0..0])?;
    defer em_vars.~init();
    std.testing.expectEqual(@as(usize, 10000), countOf(readHeader(em_vars.asSlice()), .variables))?;
}
