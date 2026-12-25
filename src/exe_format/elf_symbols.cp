// Source: bun-v1.5.0 src/exe_format/elf_symbols.rs | Eco: standalone
//! ELF64 symbol table, string table, `.debug_frame` CIE/FDE, and `.bun.pointer`
//! tail synthesis for standalone executables with JIT/AOT compiled code.

import bun from "bun";
import elf from "./elf.cp";
import elf_ranges from "./elf_ranges.cp";
import elf_program_headers from "./elf_program_headers.cp";
import section from "./section.cp";

const Elf64_Ehdr = elf.Elf64_Ehdr;
const Elf64_Shdr = elf.Elf64_Shdr;
const Architecture = elf_ranges.Architecture;
const KnownSection = section.KnownSection;

const TABLE_HEADER_SIZE: usize = 16;
const TABLE_ENTRY_SIZE: usize = 12;
const PAYLOAD_LENGTH_PREFIX_SIZE: u64 = u64(@sizeOf(u64));

const E_SHOFF_OFFSET: u64 = u64(@offsetOf(Elf64_Ehdr, "e_shoff"));
const E_SHNUM_OFFSET: u64 = u64(@offsetOf(Elf64_Ehdr, "e_shnum"));

const NEW_SECTION_NAMES = ".symtab\x00.strtab\x00.debug_frame\x00.bun.pointer\x00";
const STRTAB_NAME: u32 = 8;
const DEBUG_FRAME_NAME: u32 = 16;
const POINTER_NAME: u32 = 29;

const MAX_NEW_SECTIONS: usize = 4;
const MAX_OLD_SECTION_NAMES_SIZE: u64 = u64(std.math.maxInt(u32)) - u64(NEW_SECTION_NAMES.len);
const SECTION_HEADER_SIZE: usize = @sizeOf(Elf64_Shdr);
const SYMBOL_ENTRY_SIZE: usize = 24;

const DW_CIE_ID: u32 = std.math.maxInt(u32);
const DW_CIE_VERSION: u8 = 1;
const DW_CFA_NOP: u8 = 0;
const DW_CFA_DEF_CFA: u8 = 0x0c;
const DW_CFA_OFFSET: u8 = 0x80;
const EMPTY_AUGMENTATION: u8 = 0;
const CODE_ALIGNMENT_FACTOR: u8 = 1;
const DATA_ALIGNMENT_FACTOR: u8 = 0x78; // -8 as SLEB128
const CIE_OFFSET: u32 = 0;
const FRAME_ENTRY_LENGTH: u32 = 20;
const DEBUG_FRAME_SIZE: u64 = 2 * (u64(@sizeOf(u32)) + u64(FRAME_ENTRY_LENGTH));

pub type ReadAtFn = *const fn (*!?, u64, []u8) bool;
pub type WriteAtFn = *const fn (*!?, u64, []const u8) bool;

/// Owned RAII growable buffer isolating allocator operations in `unsafe {}` and `~init()`.
pub struct SymList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): SymList<T> {
        return SymList<T>{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): SymList<T> {
        let list = SymList<T>.init();
        if (cap > 0) list.reserve(cap);
        return list;
    }

    static fn initZeroed(count: usize): SymList<T> {
        let list = SymList<T>.initCapacity(count);
        list.resize(count, std.mem.zeroes(T));
        return list;
    }

    static fn fromSlice(items: []const T): SymList<T> {
        let list = SymList<T>.initCapacity(items.len);
        list.appendSlice(items);
        return list;
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const T {
        if (_.len_val == 0) {
            let empty: [0]T = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []T {
        if (_.len_val == 0) {
            let empty: [0]T = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const mem = if (_.cap_val == 0)
                bun.handleOom(bun.default_allocator.alloc(T, new_cap))
            else
                bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, item: T) {
        _.reserve(_.len_val + 1);
        unsafe {
            _.ptr[_.len_val] = item;
        }
        _.len_val += 1;
    }

    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(_.len_val + items.len);
        unsafe {
            @memcpy(_.ptr[_.len_val.._.len_val + items.len], items);
        }
        _.len_val += items.len;
    }

    fn resize(*_, new_len: usize, fill: T) {
        if (new_len <= _.len_val) {
            _.len_val = new_len;
            return;
        }
        _.reserve(new_len);
        let i: usize = _.len_val;
        while (i < new_len) : (i += 1) {
            unsafe {
                _.ptr[i] = fill;
            }
        }
        _.len_val = new_len;
    }

    fn clone(): SymList<T> {
        return SymList<T>.fromSlice(_.slice());
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                bun.default_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct Symbol {
    offset: u32,
    size: u32,
    name_offset: u32,
}

pub struct SymbolIter {
    entries: []const u8,
    pos: usize = 0,

    fn next(*_): Symbol? {
        if (_.pos + TABLE_ENTRY_SIZE > _.entries.len) return null;
        const entry = _.entries[_.pos.._.pos + TABLE_ENTRY_SIZE];
        _.pos += TABLE_ENTRY_SIZE;
        return Symbol{
            offset: decodeU32Le(entry, 0),
            size: decodeU32Le(entry, 4),
            name_offset: decodeU32Le(entry, 8),
        };
    }
}

pub struct SymbolTable {
    code_offset: u32,
    code_size: u32,
    names: []const u8,
    entries: []const u8,

    static fn parse(table: []const u8): SymbolTable? {
        if (table.len < TABLE_HEADER_SIZE) return null;
        const count = decodeU32Le(table, 0);
        const names_size = decodeU32Le(table, 4);
        const code_offset = decodeU32Le(table, 8);
        const code_size = decodeU32Le(table, 12);
        const body = table[TABLE_HEADER_SIZE..];
        const entries_size = std.math.mul(usize, usize(count), TABLE_ENTRY_SIZE) catch return null;
        if (entries_size > body.len) return null;
        const entries = body[0..entries_size];
        const names_and_rest = body[entries_size..];
        if (usize(names_size) > names_and_rest.len) return null;
        const names = names_and_rest[0..usize(names_size)];
        if (names.len > 0 && names[names.len - 1] != 0) {
            return null;
        }
        const symbols = SymbolTable{
            code_offset: code_offset,
            code_size: code_size,
            names: names,
            entries: entries,
        };
        let it = symbols.iter();
        while (sym := it.next()) {
            const end_off = u64(sym.offset) + u64(sym.size);
            if (usize(sym.name_offset) >= names.len || end_off > u64(code_size)) {
                return null;
            }
        }
        return symbols;
    }

    fn len(): usize {
        return _.entries.len / TABLE_ENTRY_SIZE;
    }

    fn codeAddress(payload_address: u64, image_offset: u64): u64? {
        const a = std.math.add(u64, payload_address, PAYLOAD_LENGTH_PREFIX_SIZE) catch return null;
        const b = std.math.add(u64, a, image_offset) catch return null;
        return std.math.add(u64, b, u64(_.code_offset)) catch null;
    }

    fn iter(): SymbolIter {
        return SymbolIter{ entries: _.entries, pos: 0 };
    }
}

fn decodeU32Le(bytes: []const u8, offset: usize): u32 {
    return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little);
}

fn appendU16Le(buf: *SymList<u8>, value: u16) {
    let raw: [2]u8 = [0, 0];
    std.mem.writeInt(u16, raw[0..2], value, .little);
    buf.appendSlice(raw[0..2]);
}

fn appendU32Le(buf: *SymList<u8>, value: u32) {
    let raw: [4]u8 = [0, 0, 0, 0];
    std.mem.writeInt(u32, raw[0..4], value, .little);
    buf.appendSlice(raw[0..4]);
}

fn appendU64Le(buf: *SymList<u8>, value: u64) {
    let raw: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    std.mem.writeInt(u64, raw[0..8], value, .little);
    buf.appendSlice(raw[0..8]);
}

pub struct SymbolsTail {
    bytes: SymList<u8>,
    offset: u64,
    section_headers_offset: u64,
    number_of_sections: u16,

    fn write(ctx: *!?, write_at: WriteAtFn): bool {
        if (!write_at(ctx, _.offset, _.bytes.slice())) return false;
        let shoff_bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, shoff_bytes[0..8], _.section_headers_offset, .little);
        if (!write_at(ctx, E_SHOFF_OFFSET, shoff_bytes[0..8])) return false;
        let shnum_bytes: [2]u8 = [0, 0];
        std.mem.writeInt(u16, shnum_bytes[0..2], _.number_of_sections, .little);
        return write_at(ctx, E_SHNUM_OFFSET, shnum_bytes[0..2]);
    }
}

struct FrameRegisters {
    frame_pointer: u8,
    return_address: u8,
}

struct SectionTable {
    headers: SymList<u8>,
    names: SymList<u8>,
    names_index: usize,
    bun_index: u16,
    bun_address: u64,
    symbols_index: usize?,
}

/// The symbol table that the file has already. A file has at most one, so the new symbols go into it.
struct OwnSymbols {
    index: usize,
    strings_index: usize,
    entries: SymList<u8>,
    strings: SymList<u8>,
    first_global: usize,
}

struct TailBuilder {
    offset: u64,
    bytes: SymList<u8>,

    fn nextAlignedOffset(*_): u64 {
        const aligned = usize(elf.alignUp(u64(_.bytes.len()), 8));
        _.bytes.resize(aligned, 0);
        return _.offset + u64(_.bytes.len());
    }
}

fn readSectionHeader(headers: []const u8, index: usize): Elf64_Shdr {
    const start = index * SECTION_HEADER_SIZE;
    return elf.readStruct(Elf64_Shdr, headers[start..start + SECTION_HEADER_SIZE]);
}

fn writeSectionHeader(headers: []u8, index: usize, shdr: Elf64_Shdr) {
    const start = index * SECTION_HEADER_SIZE;
    elf.writeStruct(Elf64_Shdr, headers[start..start + SECTION_HEADER_SIZE], shdr);
}

fn readSectionTable(
    file_size: u64,
    ctx: *!?,
    read_fn: ReadAtFn,
    ehdr: Elf64_Ehdr,
): SectionTable? {
    const shnum = usize(ehdr.e_shnum);
    const names_index = usize(ehdr.e_shstrndx);
    if (names_index >= shnum || shnum + MAX_NEW_SECTIONS >= elf.SHN_LORESERVE) {
        return null;
    }
    let headers = SymList<u8>.initZeroed(shnum * SECTION_HEADER_SIZE);
    if (!read_fn(ctx, ehdr.e_shoff, headers.sliceMut())) {
        return null;
    }
    const names_section = readSectionHeader(headers.slice(), names_index);
    if (names_section.sh_size > @min(file_size, MAX_OLD_SECTION_NAMES_SIZE)) {
        return null;
    }
    let names = SymList<u8>.initZeroed(usize(names_section.sh_size));
    if (!read_fn(ctx, names_section.sh_offset, names.sliceMut())) {
        return null;
    }
    const bun_name = KnownSection.Payload.names().elf_name;
    let found_bun = false;
    let bun_index: u16 = 0;
    let bun_address: u64 = 0;
    let symbols_index: usize? = null;
    let index: usize = 0;
    while (index < shnum) : (index += 1) {
        const shdr = readSectionHeader(headers.slice(), index);
        if (shdr.sh_type == elf.SHT_SYMTAB) {
            if (symbols_index != null) return null;
            symbols_index = index;
        }
        const name_off = usize(shdr.sh_name);
        if (name_off < names.len()) {
            const name = elf.sliceToNul(names.slice()[name_off..]);
            if (std.mem.eql(u8, name, bun_name)) {
                found_bun = true;
                bun_index = u16(index);
                bun_address = shdr.sh_addr;
            }
        }
    }
    if (!found_bun) return null;
    return SectionTable{
        headers: move headers,
        names: move names,
        names_index: names_index,
        bun_index: bun_index,
        bun_address: bun_address,
        symbols_index: symbols_index,
    };
}

fn readSectionBytes(
    file_size: u64,
    ctx: *!?,
    read_fn: ReadAtFn,
    sec: Elf64_Shdr,
): SymList<u8>? {
    if (sec.sh_size > file_size) return null;
    let bytes = SymList<u8>.initZeroed(usize(sec.sh_size));
    if (!read_fn(ctx, sec.sh_offset, bytes.sliceMut())) return null;
    return move bytes;
}

fn readOwnSymbols(
    file_size: u64,
    ctx: *!?,
    read_fn: ReadAtFn,
    sections: *const SectionTable,
    index: usize,
): OwnSymbols? {
    const headers = sections.headers.slice();
    const count = headers.len / SECTION_HEADER_SIZE;
    const table = readSectionHeader(headers, index);
    const strings_index = usize(table.sh_link);
    // New symbols move the ones behind them, so nothing else may number the symbols of this table.
    let other: usize = 0;
    while (other < count) : (other += 1) {
        if (other != index && usize(readSectionHeader(headers, other).sh_link) == index) {
            return null;
        }
    }
    if (strings_index >= count || strings_index == sections.names_index) {
        return null;
    }
    const strings_section = readSectionHeader(headers, strings_index);
    if (strings_section.sh_type != elf.SHT_STRTAB || table.sh_entsize != u64(SYMBOL_ENTRY_SIZE)) {
        return null;
    }
    let entries = readSectionBytes(file_size, ctx, read_fn, table) ?? return null;
    let strings = readSectionBytes(file_size, ctx, read_fn, strings_section) ?? return null;
    const first_global = usize(table.sh_info);
    const has_whole_entries = (entries.len() % SYMBOL_ENTRY_SIZE) == 0;
    const entry_count = entries.len() / SYMBOL_ENTRY_SIZE;
    const has_null_symbol = first_global >= 1 && first_global <= entry_count;
    const ends_with_nul = strings.len() > 0 && strings.slice()[strings.len() - 1] == 0;
    if (!(has_whole_entries && has_null_symbol && ends_with_nul)) {
        return null;
    }
    return OwnSymbols{
        index: index,
        strings_index: strings_index,
        entries: move entries,
        strings: move strings,
        first_global: first_global,
    };
}

fn findPointerSection(
    ctx: *!?,
    read_fn: ReadAtFn,
    headers: []const u8,
    bun_index: u16,
    bun_address: u64,
    sh_name: u32,
): Elf64_Shdr? {
    if (bun_index == 0) return null;
    const previous_section = readSectionHeader(headers, usize(bun_index) - 1);
    if (previous_section.sh_type == elf.SHT_NOBITS || (previous_section.sh_flags & elf.SHF_ALLOC) == 0) {
        return null;
    }
    const prev_end = std.math.add(u64, previous_section.sh_addr, previous_section.sh_size) catch return null;
    const rem = prev_end % 8;
    const address = if (rem == 0) prev_end else (std.math.add(u64, prev_end, 8 - rem) catch return null);
    const offset = std.math.add(u64, previous_section.sh_offset, address - previous_section.sh_addr) catch return null;
    let stored: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    if (!read_fn(ctx, offset, stored[0..8])) return null;
    if (std.mem.readInt(u64, stored[0..8], .little) != bun_address) return null;
    return Elf64_Shdr{
        sh_name: sh_name,
        sh_type: elf.SHT_PROGBITS,
        sh_flags: elf.SHF_ALLOC | elf.SHF_WRITE,
        sh_addr: address,
        sh_offset: offset,
        sh_size: 8,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 8,
        sh_entsize: 0,
    };
}

fn appendStringTable(tail: *TailBuilder, sh_name: u32, symbol_names: []const u8): Elf64_Shdr {
    const strtab_offset = tail.nextAlignedOffset();
    tail.bytes.push(0);
    tail.bytes.appendSlice(symbol_names);
    return Elf64_Shdr{
        sh_name: sh_name,
        sh_type: elf.SHT_STRTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_offset: strtab_offset,
        sh_size: 1 + u64(symbol_names.len),
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 1,
        sh_entsize: 0,
    };
}

fn appendSymbolEntries(
    bytes: *SymList<u8>,
    symbols: SymbolTable,
    names_offset: u32,
    bun_index: u16,
    code: u64,
): bool {
    let it = symbols.iter();
    while (sym := it.next()) {
        const st_name = std.math.add(u32, sym.name_offset, names_offset) catch return false;
        const st_value = std.math.add(u64, code, u64(sym.offset)) catch return false;
        appendU32Le(bytes, st_name);
        bytes.push(elf.STT_FUNC);
        bytes.push(0);
        appendU16Le(bytes, bun_index);
        appendU64Le(bytes, st_value);
        appendU64Le(bytes, u64(sym.size));
    }
    return true;
}

fn appendSymbolTable(
    tail: *TailBuilder,
    sh_name: u32,
    strtab_index: u32,
    symbols: SymbolTable,
    bun_index: u16,
    code: u64,
): Elf64_Shdr? {
    const symtab_offset = tail.nextAlignedOffset();
    let null_sym: [SYMBOL_ENTRY_SIZE]u8 = undefined;
    @memset(null_sym[0..SYMBOL_ENTRY_SIZE], 0);
    tail.bytes.appendSlice(null_sym[0..SYMBOL_ENTRY_SIZE]);
    if (!appendSymbolEntries(&tail.bytes, symbols, 1, bun_index, code)) return null;
    const entry_count = u64(symbols.len()) + 1;
    if (entry_count > u64(std.math.maxInt(u32))) return null;
    return Elf64_Shdr{
        sh_name: sh_name,
        sh_type: elf.SHT_SYMTAB,
        sh_flags: 0,
        sh_addr: 0,
        sh_offset: symtab_offset,
        sh_size: u64(SYMBOL_ENTRY_SIZE) * entry_count,
        sh_link: strtab_index,
        sh_info: u32(entry_count),
        sh_addralign: 8,
        sh_entsize: u64(SYMBOL_ENTRY_SIZE),
    };
}

/// Local symbols come first in a table, so the new ones go in front of the first global one.
fn mergeSymbolTable(
    tail: *TailBuilder,
    headers: []u8,
    existing: *const OwnSymbols,
    symbols: SymbolTable,
    bun_index: u16,
    code: u64,
): bool {
    let strings_section = readSectionHeader(headers, existing.strings_index);
    strings_section.sh_offset = tail.nextAlignedOffset();
    strings_section.sh_size = u64(existing.strings.len() + symbols.names.len);
    tail.bytes.appendSlice(existing.strings.slice());
    tail.bytes.appendSlice(symbols.names);
    writeSectionHeader(headers, existing.strings_index, strings_section);

    const split_at = existing.first_global * SYMBOL_ENTRY_SIZE;
    const locals = existing.entries.slice()[0..split_at];
    const globals = existing.entries.slice()[split_at..];
    if (existing.strings.len() > usize(std.math.maxInt(u32))) return false;
    const names_offset = u32(existing.strings.len());
    const new_info = existing.first_global + symbols.len();
    if (new_info > usize(std.math.maxInt(u32))) return false;

    let table_section = readSectionHeader(headers, existing.index);
    table_section.sh_offset = tail.nextAlignedOffset();
    table_section.sh_size = u64(existing.entries.len() + symbols.len() * SYMBOL_ENTRY_SIZE);
    table_section.sh_info = u32(new_info);
    tail.bytes.appendSlice(locals);
    if (!appendSymbolEntries(&tail.bytes, symbols, names_offset, bun_index, code)) return false;
    tail.bytes.appendSlice(globals);
    writeSectionHeader(headers, existing.index, table_section);
    return true;
}

fn appendDebugFrame(
    tail: *TailBuilder,
    sh_name: u32,
    registers: FrameRegisters,
    code: u64,
    code_bytes: u64,
): Elf64_Shdr {
    const fp = registers.frame_pointer;
    const ra = registers.return_address;
    const frame_offset = tail.nextAlignedOffset();
    appendU32Le(&tail.bytes, FRAME_ENTRY_LENGTH);
    appendU32Le(&tail.bytes, DW_CIE_ID);
    const cie_body: [16]u8 = [
        DW_CIE_VERSION,
        EMPTY_AUGMENTATION,
        CODE_ALIGNMENT_FACTOR,
        DATA_ALIGNMENT_FACTOR,
        ra,
        DW_CFA_DEF_CFA,
        fp,
        16,
        DW_CFA_OFFSET | ra,
        1,
        DW_CFA_OFFSET | fp,
        2,
        DW_CFA_NOP,
        DW_CFA_NOP,
        DW_CFA_NOP,
        DW_CFA_NOP,
    ];
    tail.bytes.appendSlice(cie_body[0..16]);
    appendU32Le(&tail.bytes, FRAME_ENTRY_LENGTH);
    appendU32Le(&tail.bytes, CIE_OFFSET);
    appendU64Le(&tail.bytes, code);
    appendU64Le(&tail.bytes, code_bytes);
    return Elf64_Shdr{
        sh_name: sh_name,
        sh_type: elf.SHT_PROGBITS,
        sh_flags: 0,
        sh_addr: 0,
        sh_offset: frame_offset,
        sh_size: DEBUG_FRAME_SIZE,
        sh_link: 0,
        sh_info: 0,
        sh_addralign: 8,
        sh_entsize: 0,
    };
}

pub fn symbolsTail(
    file_size: u64,
    ctx: *!?,
    read_fn: ReadAtFn,
    table: []const u8,
    image_offset: u64,
): SymbolsTail? {
    let header: [@sizeOf(Elf64_Ehdr)]u8 = undefined;
    @memset(header[0..@sizeOf(Elf64_Ehdr)], 0);
    if (!read_fn(ctx, 0, header[0..@sizeOf(Elf64_Ehdr)])) return null;
    elf.validateElf64Le(header[0..@sizeOf(Elf64_Ehdr)]) catch return null;
    const ehdr = elf.readEhdr(header[0..@sizeOf(Elf64_Ehdr)]);
    let registers = FrameRegisters{ frame_pointer: 0, return_address: 0 };
    if (ehdr.e_machine == elf.EM_X86_64) {
        registers = FrameRegisters{ frame_pointer: 6, return_address: 16 };
    } else if (ehdr.e_machine == elf.EM_AARCH64) {
        registers = FrameRegisters{ frame_pointer: 29, return_address: 30 };
    } else {
        return null;
    }

    let sections = readSectionTable(file_size, ctx, read_fn, ehdr) ?? return null;
    let own_symbols: OwnSymbols? = null;
    if (sym_idx := sections.symbols_index) {
        own_symbols = readOwnSymbols(file_size, ctx, read_fn, &sections, sym_idx) ?? return null;
    }

    const shnum = usize(ehdr.e_shnum);
    const first_new_name = u32(sections.names.len());
    const pointer_name = first_new_name + POINTER_NAME;
    const pointer = findPointerSection(
        ctx,
        read_fn,
        sections.headers.slice(),
        sections.bun_index,
        sections.bun_address,
        pointer_name,
    );

    const symbols = SymbolTable.parse(table) ?? return null;
    const count = symbols.len();
    const symbol_names = symbols.names;
    const code = symbols.codeAddress(sections.bun_address, image_offset) ?? return null;
    const code_bytes = u64(symbols.code_size);

    const symtab_size = SYMBOL_ENTRY_SIZE * (count + 1);
    let own_size: usize = 0;
    if (existing := own_symbols) {
        own_size = existing.entries.len() + existing.strings.len();
    }
    const init_cap = sections.names.len() + symbol_names.len + symtab_size + own_size + sections.headers.len() + 512;
    let tail = TailBuilder{
        offset: elf.alignUp(file_size, 8),
        bytes: SymList<u8>.initCapacity(init_cap),
    };

    sections.names.appendSlice(NEW_SECTION_NAMES);
    let names_section = readSectionHeader(sections.headers.slice(), sections.names_index);
    names_section.sh_offset = tail.nextAlignedOffset();
    names_section.sh_size = u64(sections.names.len());
    tail.bytes.appendSlice(sections.names.slice());
    writeSectionHeader(sections.headers.sliceMut(), sections.names_index, names_section);

    let bun_section = readSectionHeader(sections.headers.slice(), usize(sections.bun_index));
    bun_section.sh_flags |= elf.SHF_EXECINSTR;
    writeSectionHeader(sections.headers.sliceMut(), usize(sections.bun_index), bun_section);

    const strtab_name = first_new_name + STRTAB_NAME;
    const strtab_index = u32(shnum);
    const frame_name = first_new_name + DEBUG_FRAME_NAME;
    let new_sections = SymList<Elf64_Shdr>.initCapacity(MAX_NEW_SECTIONS);
    if (existing := own_symbols) {
        if (!mergeSymbolTable(&tail, sections.headers.sliceMut(), &existing, symbols, sections.bun_index, code)) {
            return null;
        }
    } else {
        new_sections.push(appendStringTable(&tail, strtab_name, symbol_names));
        const sym_shdr = appendSymbolTable(
            &tail,
            first_new_name,
            strtab_index,
            symbols,
            sections.bun_index,
            code,
        ) ?? return null;
        new_sections.push(sym_shdr);
    }
    new_sections.push(appendDebugFrame(&tail, frame_name, registers, code, code_bytes));

    const section_headers_offset = tail.nextAlignedOffset();
    tail.bytes.appendSlice(sections.headers.slice());
    for (shdr of new_sections.slice()) {
        const at = tail.bytes.len();
        tail.bytes.resize(at + SECTION_HEADER_SIZE, 0);
        elf.writeStruct(Elf64_Shdr, tail.bytes.sliceMut()[at..], shdr);
    }
    let extra_pointer: usize = 0;
    if (ptr_shdr := pointer) {
        const at = tail.bytes.len();
        tail.bytes.resize(at + SECTION_HEADER_SIZE, 0);
        elf.writeStruct(Elf64_Shdr, tail.bytes.sliceMut()[at..], ptr_shdr);
        extra_pointer = 1;
    }

    return SymbolsTail{
        bytes: move tail.bytes,
        offset: tail.offset,
        section_headers_offset: section_headers_offset,
        number_of_sections: u16(shnum + new_sections.len() + extra_pointer),
    };
}

// --- Test fixtures & standalone verification (1:1 port of Rust #[cfg(test)] mod tests) ---

const IMAGE_OFFSET: u64 = 120;
pub const CODE_OFFSET: u32 = 0x40;
const CODE_SIZE: u32 = 0x300;
const TEST_NAMES = "main\x00(anonymous)\x00Parser.parse\x00";
const GLOBAL_FUNCTION: u8 = u8(1 << 4) | elf.STT_FUNC;

@c struct Elf64_Sym {
    st_name: u32 = 0,
    st_info: u8 = 0,
    st_other: u8 = 0,
    st_shndx: u16 = 0,
    st_value: u64 = 0,
    st_size: u64 = 0,
}

pub fn makeSymbol(offset: u32, size: u32, name_offset: u32): Symbol {
    return Symbol{ offset: offset, size: size, name_offset: name_offset };
}

pub fn encodeTable(code_size: u32, symbols: []const Symbol, names: []const u8): SymList<u8> {
    let table = SymList<u8>.initCapacity(TABLE_HEADER_SIZE + symbols.len * TABLE_ENTRY_SIZE + names.len);
    appendU32Le(&table, u32(symbols.len));
    appendU32Le(&table, u32(names.len));
    appendU32Le(&table, CODE_OFFSET);
    appendU32Le(&table, code_size);
    for (sym of symbols) {
        appendU32Le(&table, sym.offset);
        appendU32Le(&table, sym.size);
        appendU32Le(&table, sym.name_offset);
    }
    table.appendSlice(names);
    return table;
}

fn toyTable(): SymList<u8> {
    const syms: [3]Symbol = [
        makeSymbol(0, 0x100, 0),
        makeSymbol(0x100, 0x80, 5),
        makeSymbol(0x180, 0x180, 17),
    ];
    return encodeTable(CODE_SIZE, syms[0..3], TEST_NAMES);
}

struct SliceReaderCtx {
    bytes: []const u8,
}

fn readFromSliceCtx(raw_ctx: *!?, offset: u64, out: []u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx = unsafe { @as(*const SliceReaderCtx!, @ptrCast(ctx_ptr)) };
    const off = usize(offset);
    if (off > ctx.bytes.len || out.len > ctx.bytes.len - off) return false;
    @memcpy(out, ctx.bytes[off..off + out.len]);
    return true;
}

struct FailingReaderCtx {
    bytes: []const u8,
    failing_read: usize,
    read_count: usize = 0,
}

fn readFromFailingCtx(raw_ctx: *!?, offset: u64, out: []u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx = unsafe { @as(*FailingReaderCtx!, @ptrCast(ctx_ptr)) };
    const idx = ctx.read_count;
    ctx.read_count += 1;
    if (idx == ctx.failing_read) return false;
    const off = usize(offset);
    if (off > ctx.bytes.len || out.len > ctx.bytes.len - off) return false;
    @memcpy(out, ctx.bytes[off..off + out.len]);
    return true;
}

type ByteSymList = SymList<u8>;

struct ListWriterCtx {
    buf: *ByteSymList!,
}

fn writeToListCtx(raw_ctx: *!?, offset: u64, data: []const u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx = unsafe { @as(*ListWriterCtx!, @ptrCast(ctx_ptr)) };
    const off = usize(offset);
    const needed = off + data.len;
    if (needed > ctx.buf.len()) {
        ctx.buf.resize(needed, 0);
    }
    @memcpy(ctx.buf.sliceMut()[off..off + data.len], data);
    return true;
}

struct WriteStopCtx {
    successful_writes: usize,
    attempted: usize = 0,
}

fn writeStopCallback(raw_ctx: *!?, offset: u64, data: []const u8): bool {
    * = offset;
    * = data;
    const ctx_ptr = raw_ctx ?? return false;
    const ctx = unsafe { @as(*WriteStopCtx!, @ptrCast(ctx_ptr)) };
    ctx.attempted += 1;
    return ctx.attempted <= ctx.successful_writes;
}

fn sectionHeadersOf(elf_bytes: []const u8): SymList<Elf64_Shdr> {
    const ehdr = elf.readEhdr(elf_bytes);
    const count = usize(ehdr.e_shnum);
    const start = usize(ehdr.e_shoff);
    const raw = elf_bytes[start..start + count * SECTION_HEADER_SIZE];
    let out = SymList<Elf64_Shdr>.initCapacity(count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        out.push(readSectionHeader(raw, i));
    }
    return out;
}

fn sectionBytesOf(elf_bytes: []const u8, sec: Elf64_Shdr): []const u8 {
    const off = usize(sec.sh_offset);
    return elf_bytes[off..off + usize(sec.sh_size)];
}

fn sectionNameOf(elf_bytes: []const u8, sec: Elf64_Shdr): []const u8 {
    const hdrs = sectionHeadersOf(elf_bytes);
    const names = hdrs.slice()[usize(elf.readEhdr(elf_bytes).e_shstrndx)];
    const bytes = sectionBytesOf(elf_bytes, names);
    return elf.sliceToNul(bytes[usize(sec.sh_name)..]);
}

fn sectionIndexOf(elf_bytes: []const u8, name: []const u8): usize? {
    const hdrs = sectionHeadersOf(elf_bytes);
    const items = hdrs.slice();
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (std.mem.eql(u8, sectionNameOf(elf_bytes, items[i]), name)) {
            return i;
        }
    }
    return null;
}

fn createTailForBytes(elf_bytes: []const u8, table: []const u8): SymbolsTail? {
    const ctx = SliceReaderCtx{ bytes: elf_bytes };
    const ctx_ptr: *!? = unsafe { @ptrCast(@constCast(&ctx)) };
    return symbolsTail(u64(elf_bytes.len), ctx_ptr, &readFromSliceCtx, table, IMAGE_OFFSET);
}

fn appendSymbolsToBytes(elf_bytes: []const u8, table: []const u8): SymList<u8>? {
    const tail = createTailForBytes(elf_bytes, table) ?? return null;
    let out = SymList<u8>.fromSlice(elf_bytes);
    let wctx = ListWriterCtx{ buf: unsafe { &out } };
    const wptr: *!? = unsafe { @ptrCast(&wctx) };
    if (!tail.write(wptr, &writeToListCtx)) return null;
    return move out;
}

fn executableWithPayload(arch: Architecture): SymList<u8>? {
    const toy = elf_program_headers.toyElf(arch, true);
    let ef = elf.ElfFile.init(toy.slice()) catch return null;
    let payload: [0x1000]u8 = undefined;
    @memset(payload[0..0x1000], 0x90);
    ef.writeBunSection(payload[0..0x1000]) catch return null;
    return SymList<u8>.fromSlice(ef.data.slice());
}

fn verifyParseRoundTripsAndBoundaries(): bool {
    let table = toyTable();
    table.appendSlice("ignored");
    const symbols = SymbolTable.parse(table.slice()) ?? return false;
    if (symbols.len() != 3 || symbols.code_offset != CODE_OFFSET || symbols.code_size != CODE_SIZE) return false;
    if (!std.mem.eql(u8, symbols.names, TEST_NAMES)) return false;

    const empty_syms: [0]Symbol = undefined;
    const empty_tbl = encodeTable(0, empty_syms[0..0], "");
    const empty_parsed = SymbolTable.parse(empty_tbl.slice()) ?? return false;
    if (empty_parsed.len() != 0 || empty_parsed.names.len != 0) return false;

    const last_off = u32(TEST_NAMES.len - 1);
    const single: [1]Symbol = [ makeSymbol(CODE_SIZE, 0, last_off) ];
    const last_tbl = encodeTable(CODE_SIZE, single[0..1], TEST_NAMES);
    if (SymbolTable.parse(last_tbl.slice()) == null) return false;

    if (SymbolTable.parse(table.slice()[0..TABLE_HEADER_SIZE - 1]) != null) return false;
    let bad_count = toyTable();
    std.mem.writeInt(u32, bad_count.sliceMut()[0..4], std.math.maxInt(u32), .little);
    if (SymbolTable.parse(bad_count.slice()) != null) return false;
    return true;
}

fn verifyAppendsSymbolTableAndDebugFrame(): bool {
    const archs: [2]Architecture = [ .X86_64, .Aarch64 ];
    const tbl = toyTable();
    for (arch of archs) {
        const old = executableWithPayload(arch) ?? return false;
        const new_elf = appendSymbolsToBytes(old.slice(), tbl.slice()) ?? return false;
        const bun_idx = sectionIndexOf(new_elf.slice(), ".bun") ?? return false;
        const strtab_idx = sectionIndexOf(new_elf.slice(), ".strtab") ?? return false;
        const symtab_idx = sectionIndexOf(new_elf.slice(), ".symtab") ?? return false;
        const frame_idx = sectionIndexOf(new_elf.slice(), ".debug_frame") ?? return false;
        const hdrs = sectionHeadersOf(new_elf.slice());
        const symtab = hdrs.slice()[symtab_idx];
        const frame = hdrs.slice()[frame_idx];
        if (symtab.sh_type != elf.SHT_SYMTAB || symtab.sh_offset % 8 != 0) return false;
        if (symtab.sh_size != 24 * 4 || symtab.sh_entsize != 24) return false;
        if (usize(symtab.sh_link) != strtab_idx || symtab.sh_info != 4) return false;
        if (frame.sh_type != elf.SHT_PROGBITS || frame.sh_offset % 8 != 0 || frame.sh_size != DEBUG_FRAME_SIZE) return false;
        const bun_shdr = hdrs.slice()[bun_idx];
        if ((bun_shdr.sh_flags & elf.SHF_EXECINSTR) == 0) return false;
    }
    return true;
}

fn verifyMergesIntoExistingSymbolTable(): bool {
    const old = executableWithPayload(.X86_64) ?? return false;
    const tbl = toyTable();
    let with_syms = appendSymbolsToBytes(old.slice(), tbl.slice()) ?? return false;
    const symtab_idx = sectionIndexOf(with_syms.slice(), ".symtab") ?? return false;
    const hdrs = sectionHeadersOf(with_syms.slice());
    let symtab = hdrs.slice()[symtab_idx];
    symtab.sh_info -= 1;
    const shoff = usize(elf.readEhdr(with_syms.slice()).e_shoff);
    writeSectionHeader(with_syms.sliceMut()[shoff..], symtab_idx, symtab);
    const last_entry = usize(symtab.sh_offset + symtab.sh_size) - SYMBOL_ENTRY_SIZE;
    with_syms.sliceMut()[last_entry + @offsetOf(Elf64_Sym, "st_info")] = GLOBAL_FUNCTION;

    const added: [1]Symbol = [ makeSymbol(0x200, 0x10, 0) ];
    const tbl2 = encodeTable(CODE_SIZE, added[0..1], "later\x00");
    const merged = appendSymbolsToBytes(with_syms.slice(), tbl2.slice()) ?? return false;
    const merged_hdrs = sectionHeadersOf(merged.slice());
    let symtab_count: usize = 0;
    for (h of merged_hdrs.slice()) {
        if (h.sh_type == elf.SHT_SYMTAB) symtab_count += 1;
    }
    if (symtab_count != 1) return false;
    const merged_symtab = merged_hdrs.slice()[symtab_idx];
    return merged_symtab.sh_info == 4 && merged_symtab.sh_offset % 8 == 0;
}

fn verifyAlignsTailAndRejectsFailedReads(): bool {
    let old = executableWithPayload(.X86_64) ?? return false;
    const tbl = toyTable();
    old.resize(usize(elf.alignUp(u64(old.len()), 8)) + 3, 0xaa);
    const tail = createTailForBytes(old.slice(), tbl.slice()) ?? return false;
    if (tail.offset != u64(old.len()) + 5 || tail.section_headers_offset % 8 != 0) return false;

    let fail_idx: usize = 0;
    while (fail_idx < 3) : (fail_idx += 1) {
        let fctx = FailingReaderCtx{ bytes: old.slice(), failing_read: fail_idx };
        const fptr: *!? = unsafe { @ptrCast(&fctx) };
        if (symbolsTail(u64(old.len()), fptr, &readFromFailingCtx, tbl.slice(), IMAGE_OFFSET) != null) {
            return false;
        }
    }
    return true;
}

fn verifyWriteStopsAtFirstFailure(): bool {
    const sample: [3]u8 = [ 1, 2, 3 ];
    const tail = SymbolsTail{
        bytes: SymList<u8>.fromSlice(sample[0..3]),
        offset: 0x1000,
        section_headers_offset: 0x1100,
        number_of_sections: 12,
    };
    let ok_writes: usize = 0;
    while (ok_writes <= 3) : (ok_writes += 1) {
        let wctx = WriteStopCtx{ successful_writes: ok_writes };
        const wptr: *!? = unsafe { @ptrCast(&wctx) };
        const written = tail.write(wptr, &writeStopCallback);
        const expected_attempts = @min(ok_writes + 1, 3);
        if (written != (ok_writes == 3)) return false;
        if (wctx.attempted != expected_attempts) return false;
    }
    return true;
}

pub fn verifyAll(): bool {
    return verifyParseRoundTripsAndBoundaries() &&
        verifyAppendsSymbolTableAndDebugFrame() &&
        verifyMergesIntoExistingSymbolTable() &&
        verifyAlignsTailAndRejectsFailedReads() &&
        verifyWriteStopsAtFirstFailure();
}
