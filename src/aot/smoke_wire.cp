// Minimal valid 1-module / 1-function / 1-entry AOT wire program builder
// Reuses layout constants and section planning from src/aot/emit/layout.cp.

import layout from "./emit/layout.cp";

pub const MAGIC: u32 = layout.MAGIC;
pub const SCHEMA_HASH: u64 = layout.SCHEMA_HASH;
pub const HEADER_SIZE_IN_BYTES: usize = layout.HEADER_SIZE_IN_BYTES;
pub const PROGRAM_LIST_COUNT: usize = layout.PROGRAM_LIST_COUNT;
pub const NONE: u32 = 0xFFFF_FFFF;

const MODULE_PATH: []const u8 = "main.js";

// Wire enum values from JSC AOTSchemaDeclaredEnums.h / AOTSchemaEntryEnums.h
const MODULE_KIND_SOURCE_TEXT: u32 = 0;
const FUNCTION_KIND_MODULE: u32 = 8;
const FUNCTION_ROLE_SOURCE: u32 = 0;
const PRIMITIVE_UNDEFINED: u32 = 1;
const BLOCK_ROLE_ORDINARY: u32 = 0;
const BLOCK_FREQUENCY_NORMAL: u32 = 0;
const OPCODE_UNDEFINED: u32 = 0;
const TERMINATOR_RETURN: u32 = 4;

fn writeU32(buf: []u8, offset: usize, value: u32) {
    buf[offset] = @as(u8, @truncate(value));
    buf[offset + 1] = @as(u8, @truncate(value >> 8));
    buf[offset + 2] = @as(u8, @truncate(value >> 16));
    buf[offset + 3] = @as(u8, @truncate(value >> 24));
}

fn writeU64(buf: []u8, offset: usize, value: u64) {
    writeU32(buf, offset, @as(u32, @truncate(value)));
    writeU32(buf, offset + 4, @as(u32, @truncate(value >> 32)));
}

fn secOffset(plan: layout.SectionPlan, list: layout.ProgramList): usize {
    return @as(usize, plan.sections[@intFromEnum(list)].offset_in_bytes);
}

/// Builds a minimal 1-module / 1-function / 1-entry wire program in `allocator`.
/// Caller owns the returned slice and must free it with `allocator.free(...)`.
pub fn buildMinimalProgram(allocator: std.mem.Allocator): ([]u8)! {
    const code_word_count: u64 = 12;

    let totals: layout.ListCounts = @splat(@as(u64, 0));
    totals[@intFromEnum(layout.ProgramList.Bytes)] = @as(u64, MODULE_PATH.len);
    totals[@intFromEnum(layout.ProgramList.Strings)] = 1;
    totals[@intFromEnum(layout.ProgramList.Types)] = 1;
    totals[@intFromEnum(layout.ProgramList.Modules)] = 1;
    totals[@intFromEnum(layout.ProgramList.Functions)] = 1;
    totals[@intFromEnum(layout.ProgramList.Code)] = code_word_count;
    totals[@intFromEnum(layout.ProgramList.Entries)] = 1;

    const plan = layout.planSections(totals)?;
    const total_size = @as(usize, plan.size_in_bytes);
    let buf = allocator.alloc(u8, total_size)?;
    @memset(buf, 0);

    // Header (344 bytes)
    writeU32(buf, 0, MAGIC);
    writeU64(buf, 4, SCHEMA_HASH);
    writeU32(buf, 12, plan.size_in_bytes);
    for (i of 0..PROGRAM_LIST_COUNT) {
        const sec = plan.sections[i];
        writeU32(buf, 16 + i * 8, sec.offset_in_bytes);
        writeU32(buf, 20 + i * 8, sec.count);
    }

    // Bytes[0..7]: "main.js"
    const bytes_off = secOffset(plan, .Bytes);
    @memcpy(buf[bytes_off .. bytes_off + MODULE_PATH.len], MODULE_PATH);

    // Strings[0] (16B): offset=0, length=7, nameClass=Ordinary(0), builtinName=NONE
    const str_off = secOffset(plan, .Strings);
    writeU32(buf, str_off + 0, 0);
    writeU32(buf, str_off + 4, @as(u32, MODULE_PATH.len));
    writeU32(buf, str_off + 8, 0);
    writeU32(buf, str_off + 12, NONE);

    // Types[0] (72B): primitives=Undefined(1), opaque=NONE, environment=NONE
    const type_off = secOffset(plan, .Types);
    writeU32(buf, type_off + 0, PRIMITIVE_UNDEFINED);
    writeU32(buf, type_off + 4, 0);
    writeU32(buf, type_off + 8, NONE);
    writeU32(buf, type_off + 12, NONE);

    // Modules[0] (148B): path=0, displayPath=0, kind=SourceText(0), body=0
    const mod_off = secOffset(plan, .Modules);
    writeU32(buf, mod_off + 0, 0);
    writeU32(buf, mod_off + 4, 0);
    writeU32(buf, mod_off + 8, MODULE_KIND_SOURCE_TEXT);
    writeU32(buf, mod_off + 28, NONE); // typeAttribute
    writeU32(buf, mod_off + 32, NONE); // runtimeModule
    writeU32(buf, mod_off + 36, NONE); // referrer
    writeU32(buf, mod_off + 40, 0);    // body = Function 0
    writeU32(buf, mod_off + 44, NONE); // exportsVariable
    writeU32(buf, mod_off + 48, NONE); // data

    // Functions[0] (120B): module=0, kind=Module(8), role=Source(0), 1 block / 1 value
    const fn_off = secOffset(plan, .Functions);
    writeU32(buf, fn_off + 0, NONE);                 // name
    writeU32(buf, fn_off + 4, 0);                    // module
    writeU32(buf, fn_off + 8, 0);                    // position
    writeU32(buf, fn_off + 12, 0);                   // sourceRange.start
    writeU32(buf, fn_off + 16, 0);                   // sourceRange.end
    writeU32(buf, fn_off + 20, FUNCTION_KIND_MODULE);
    writeU32(buf, fn_off + 24, FUNCTION_ROLE_SOURCE);
    writeU32(buf, fn_off + 40, NONE);                // enclosingRuntimeFunction
    writeU32(buf, fn_off + 52, 0);                   // thisType.type = Type 0
    writeU32(buf, fn_off + 56, NONE);                // thisType.site
    writeU32(buf, fn_off + 60, 0);                   // thisType.flags
    writeU32(buf, fn_off + 80, 0);                   // body.code.start
    writeU32(buf, fn_off + 84, @as(u32, code_word_count)); // body.code.count
    writeU32(buf, fn_off + 88, 1);                   // body.blockCount
    writeU32(buf, fn_off + 92, 1);                   // body.valueCount

    // Code[0..12] (48B):
    //   BlockHead (6w): paramCount=0, valueCount=1, role=Ordinary, subject=NONE, hasHandler=0, freq=Normal
    //   ValueHead (2w): opcode=Undefined(0), position=NONE
    //   TerminatorHead (3w): kind=Return(4), position=NONE, targetCount=0
    //   Return operand (1w): value 0
    const code_off = secOffset(plan, .Code);
    writeU32(buf, code_off + 0, 0);
    writeU32(buf, code_off + 4, 1);
    writeU32(buf, code_off + 8, BLOCK_ROLE_ORDINARY);
    writeU32(buf, code_off + 12, NONE);
    writeU32(buf, code_off + 16, 0);
    writeU32(buf, code_off + 20, BLOCK_FREQUENCY_NORMAL);
    writeU32(buf, code_off + 24, OPCODE_UNDEFINED);
    writeU32(buf, code_off + 28, NONE);
    writeU32(buf, code_off + 32, TERMINATOR_RETURN);
    writeU32(buf, code_off + 36, NONE);
    writeU32(buf, code_off + 40, 0);
    writeU32(buf, code_off + 44, 0);

    // Entries[0] (12B): module=0, hostReads={0, 0}
    const entry_off = secOffset(plan, .Entries);
    writeU32(buf, entry_off + 0, 0);
    writeU32(buf, entry_off + 4, 0);
    writeU32(buf, entry_off + 8, 0);

    return buf;
}
