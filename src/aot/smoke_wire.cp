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
const PRIMITIVE_UNDEFINED: u32 = 1 << 0;
const PRIMITIVE_NULL: u32 = 1 << 1;
const PRIMITIVE_BOOLEAN: u32 = (1 << 2) | (1 << 3);
const PRIMITIVE_NULLISH: u32 = PRIMITIVE_UNDEFINED | PRIMITIVE_NULL;
const PRIMITIVE_NUMBER: u32 = 1 << 4;
const PRIMITIVE_STRING: u32 = 1 << 5;
const PRIMITIVE_SYMBOL: u32 = 1 << 6;
const PRIMITIVE_BIG_INT: u32 = 1 << 7;
const PRIMITIVE_ABSENT: u32 = 1 << 8;
const PRIMITIVE_OBSERVABLE: u32 = 0xFF;
const PRIMITIVE_ALL: u32 = 0x1FF;

const TYPE_FLAG_HAS_INTEGERS: u32 = 1 << 0;
const TYPE_FLAG_ANY_OBJECT: u32 = 1 << 1;
const TYPE_FLAG_ANY_FUNCTION: u32 = 1 << 2;
const TYPE_FLAG_ANY_OBJ_OR_FN: u32 = TYPE_FLAG_ANY_OBJECT | TYPE_FLAG_ANY_FUNCTION;

const BUILTIN_CLASS_ARRAY: u32 = 8;

const WELL_KNOWN_TYPE_COUNT: usize = 17;
const TYPE_UNDEFINED: u32 = 1;
const TYPE_ANYTHING: u32 = 13;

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

fn writeType(buf: []u8, base: usize, index: usize, primitives: u32, flags: u32, min_u64: u64, max_u64: u64, classes_first: u32, classes_count: u32) {
    const off = base + index * 72;
    writeU32(buf, off + 0, primitives);
    writeU32(buf, off + 4, flags);
    writeU32(buf, off + 8, NONE);
    writeU32(buf, off + 12, NONE);
    writeU64(buf, off + 16, min_u64);
    writeU64(buf, off + 24, max_u64);
    writeU32(buf, off + 48, classes_first);
    writeU32(buf, off + 52, classes_count);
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
    totals[@intFromEnum(layout.ProgramList.Words)] = 2;
    totals[@intFromEnum(layout.ProgramList.Strings)] = 1;
    totals[@intFromEnum(layout.ProgramList.Types)] = @as(u64, WELL_KNOWN_TYPE_COUNT);
    totals[@intFromEnum(layout.ProgramList.ClassParts)] = 1;
    totals[@intFromEnum(layout.ProgramList.DeclaredTypes)] = 1;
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

    // Words[0]: line_starts[0] = 0; Words[1]: ClassParts[0].contents[0] = TYPE_ANYTHING (13)
    const words_off = secOffset(plan, .Words);
    writeU32(buf, words_off + 0, 0);
    writeU32(buf, words_off + 4, TYPE_ANYTHING);

    // Strings[0] (16B): offset=0, length=7, nameClass=Ordinary(0), builtinName=NONE
    const str_off = secOffset(plan, .Strings);
    writeU32(buf, str_off + 0, 0);
    writeU32(buf, str_off + 4, @as(u32, MODULE_PATH.len));
    writeU32(buf, str_off + 8, 0);
    writeU32(buf, str_off + 12, NONE);

    // Types[0..17] (72B each): JSC TypeTable well-known types (13 = Anything, 15 = Array)
    const type_off = secOffset(plan, .Types);
    writeType(buf, type_off, 0, 0, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 1, PRIMITIVE_UNDEFINED, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 2, PRIMITIVE_NULL, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 3, PRIMITIVE_NULLISH, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 4, PRIMITIVE_BOOLEAN, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 5, PRIMITIVE_NUMBER, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 6, 0, TYPE_FLAG_HAS_INTEGERS, (@as(u64, 0xFFFF_FFFF) << 32) | 0x8000_0000, 0x7FFF_FFFF, 0, 0);
    writeType(buf, type_off, 7, 0, TYPE_FLAG_HAS_INTEGERS, 0, 0xFFFF_FFFF, 0, 0);
    writeType(buf, type_off, 8, PRIMITIVE_STRING, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 9, PRIMITIVE_SYMBOL, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 10, PRIMITIVE_BIG_INT, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 11, 0, TYPE_FLAG_ANY_OBJECT, 0, 0, 0, 0);
    writeType(buf, type_off, 12, 0, TYPE_FLAG_ANY_FUNCTION, 0, 0, 0, 0);
    writeType(buf, type_off, 13, PRIMITIVE_OBSERVABLE, TYPE_FLAG_ANY_OBJ_OR_FN, 0, 0, 0, 0);
    writeType(buf, type_off, 14, PRIMITIVE_ABSENT, 0, 0, 0, 0, 0);
    writeType(buf, type_off, 15, 0, 0, 0, 0, 0, 1);
    writeType(buf, type_off, 16, PRIMITIVE_ALL, TYPE_FLAG_ANY_OBJ_OR_FN, 0, 0, 0, 0);

    // ClassParts[0] (12B): BuiltinClass::Array, contents=Words[1..2] ([TYPE_ANYTHING])
    const cp_off = secOffset(plan, .ClassParts);
    writeU32(buf, cp_off + 0, BUILTIN_CLASS_ARRAY);
    writeU32(buf, cp_off + 4, 1);
    writeU32(buf, cp_off + 8, 1);

    // DeclaredTypes[0] (12B): ty=13 (Anything), site=NONE, flags=0
    const dt_off = secOffset(plan, .DeclaredTypes);
    writeU32(buf, dt_off + 0, TYPE_ANYTHING);
    writeU32(buf, dt_off + 4, NONE);
    writeU32(buf, dt_off + 8, 0);

    // Modules[0] (148B): path=0, displayPath=0, kind=SourceText(0), body=0, line_starts=Words[0..1]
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
    writeU32(buf, mod_off + 108, 0);   // positions.line_starts.first
    writeU32(buf, mod_off + 112, 1);   // positions.line_starts.count

    // Functions[0] (120B): module=0, kind=Module(8), role=Source(0), 1 result (Anything) / 1 block / 1 value
    const fn_off = secOffset(plan, .Functions);
    writeU32(buf, fn_off + 0, NONE);                 // name
    writeU32(buf, fn_off + 4, 0);                    // module
    writeU32(buf, fn_off + 8, 0);                    // position
    writeU32(buf, fn_off + 12, 0);                   // sourceRange.start
    writeU32(buf, fn_off + 16, 0);                   // sourceRange.end
    writeU32(buf, fn_off + 20, FUNCTION_KIND_MODULE);
    writeU32(buf, fn_off + 24, FUNCTION_ROLE_SOURCE);
    writeU32(buf, fn_off + 40, NONE);                // enclosingRuntimeFunction
    writeU32(buf, fn_off + 52, TYPE_ANYTHING);       // thisType.type = Anything (DeclaredType::untyped())
    writeU32(buf, fn_off + 56, NONE);                // thisType.site
    writeU32(buf, fn_off + 60, 0);                   // thisType.flags
    writeU32(buf, fn_off + 72, 0);                   // results.first = DeclaredTypes[0]
    writeU32(buf, fn_off + 76, 1);                   // results.count = 1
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
