// Source: bun-v1.5.0 src/exe_format/pe_unwind.rs | Eco: standalone
//! Unwind information for the code in the `.bun` section. For an address in a loaded image Windows looks at the
//! exception directory of that image and at nothing else, so a table registered at run time can't do it.
import * as cut_model from "./cut_model.cp";

pub const AddressRange = cut_model.AddressRange;
pub const OwnedList = cut_model.OwnedList;

pub err PeUnwindErr { InvalidPEFile, Overflow, SectionExists }
pub enum Architecture: u8 { X86_64 = 0, Aarch64 = 1 }

pub const IMAGE_DIRECTORY_ENTRY_EXCEPTION: usize = 3;
const IMAGE_FILE_MACHINE_AMD64: u16 = 0x8664;
const IMAGE_FILE_MACHINE_ARM64: u16 = 0xaa64;
const PE_SIGNATURE: u32 = 0x0000_4550;
const DOS_SIGNATURE: u16 = 0x5A4D;
const OPTIONAL_HEADER_MAGIC_64: u16 = 0x020B;
const AMD64_FUNCTION_ENTRY_SIZE: usize = 12;
const ARM64_FUNCTION_ENTRY_SIZE: usize = 8;
/// push rbp; mov rbp, rsp. Version 1, without a handler.
const AMD64_RECORD: [8]u8 = [0x01, 0x04, 0x02, 0x05, 0x04, 0x03, 0x01, 0x50];
/// end_c, set_fp, save_fplr_x 16, end: ARM64 exception handling function fragments.
const ARM64_CODES: [4]u8 = [0xe5, 0xe1, 0x81, 0xe4];
const ARM64_HEADER: u32 = 1 << 27;
const ARM64_INSTRUCTION_SIZE: u32 = 4;
const ARM64_MAX_SIZE_OF_ROW: u32 = ((1 << 18) - 1) * ARM64_INSTRUCTION_SIZE;
const ARM64_RECORD_SIZE: u32 = @as(u32, @sizeOf(u32)) + @as(u32, ARM64_CODES.len);

pub struct ByteRange {
    start: usize = 0, end: usize = 0,
    fn len(): usize { return if (_.end > _.start) _.end - _.start else 0; }
}
@c pub struct DataDirectory { virtual_address: u32 = 0, size: u32 = 0 }
@c pub struct PEHeader {
    machine: u16 = 0, number_of_sections: u16 = 0, time_date_stamp: u32 = 0,
    pointer_to_symbol_table: u32 = 0, number_of_symbols: u32 = 0,
    size_of_optional_header: u16 = 0, characteristics: u16 = 0,
}
@c pub struct OptionalHeader64 {
    magic: u16 = 0, major_linker_version: u8 = 0, minor_linker_version: u8 = 0,
    size_of_code: u32 = 0, size_of_initialized_data: u32 = 0, size_of_uninitialized_data: u32 = 0,
    address_of_entry_point: u32 = 0, base_of_code: u32 = 0, image_base: u64 = 0,
    section_alignment: u32 = 0, file_alignment: u32 = 0,
    major_operating_system_version: u16 = 0, minor_operating_system_version: u16 = 0,
    major_image_version: u16 = 0, minor_image_version: u16 = 0,
    major_subsystem_version: u16 = 0, minor_subsystem_version: u16 = 0,
    win32_version_value: u32 = 0, size_of_image: u32 = 0, size_of_headers: u32 = 0,
    checksum: u32 = 0, subsystem: u16 = 0, dll_characteristics: u16 = 0,
    size_of_stack_reserve: u64 = 0, size_of_stack_commit: u64 = 0,
    size_of_heap_reserve: u64 = 0, size_of_heap_commit: u64 = 0,
    loader_flags: u32 = 0, number_of_rva_and_sizes: u32 = 0,
    data_directories: [16]DataDirectory = undefined,
}
@c pub struct SectionHeader {
    name: [8]u8 = undefined, virtual_size: u32 = 0, virtual_address: u32 = 0,
    size_of_raw_data: u32 = 0, pointer_to_raw_data: u32 = 0,
    pointer_to_relocations: u32 = 0, pointer_to_line_numbers: u32 = 0,
    number_of_relocations: u16 = 0, number_of_line_numbers: u16 = 0, characteristics: u32 = 0,
}
pub struct PELayout { pe_header_offset: usize = 0, optional_header_offset: usize = 0, section_headers_offset: usize = 0, num_sections: u16 = 0 }
pub struct Headers { layout: PELayout, file_header: PEHeader, optional: OptionalHeader64, sections: OwnedList<SectionHeader> }
pub struct FunctionTable { file_range: ByteRange, architecture: Architecture }
pub struct DirectoryAndTable { directory: DataDirectory, table: FunctionTable }
pub struct RoomExpansionNeed { section: usize, new_end: u32 }

fn readPodAt(comptime T: type, data: []const u8, offset: usize): T? {
    const size = @sizeOf(T);
    if (offset > data.len || data.len - offset < size) return null;
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), data[offset..offset + size]);
    return out;
}
fn writePodAt(comptime T: type, data: []u8, offset: usize, value: T) {
    const size = @sizeOf(T);
    if (offset > data.len || data.len - offset < size) return;
    @memcpy(data[offset..offset + size], std.mem.asBytes(&value));
}
fn u32At(bytes: []const u8, offset: usize): u32 { return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little); }
fn appendU32LE(out: *OwnedList<u8>, value: u32) { for (b of std.mem.toBytes(std.mem.nativeToLittle(u32, value))) { out.append(b); } }
fn divCeilU32(a: u32, b: u32): u32 { return if (a == 0) 0 else ((a - 1) / b) + 1; }
pub fn alignUpU32(value: u32, alignment: u32): u32!PeUnwindErr {
    if (alignment == 0 || (alignment & (alignment - 1)) != 0) return error.InvalidPEFile;
    const mask = alignment - 1;
    const sum = @addWithOverflow(value, mask);
    if (sum[1] != 0) return error.Overflow;
    return sum[0] & ~mask;
}
pub fn functionEntrySize(arch: Architecture): usize { return switch (arch) { .X86_64 => AMD64_FUNCTION_ENTRY_SIZE, .Aarch64 => ARM64_FUNCTION_ENTRY_SIZE }; }
pub fn effectiveVirtualSize(section: SectionHeader): u32 { return if (section.virtual_size == 0) section.size_of_raw_data else section.virtual_size; }
pub fn widenAddressRange(address: u32, size: u32): AddressRange { const start: u64 = address; return AddressRange{ start: start, end: start + @as(u64, size) }; }
pub fn directoryAddresses(directory: DataDirectory): AddressRange { return widenAddressRange(directory.virtual_address, directory.size); }
fn mappedAddresses(section: SectionHeader): AddressRange { return widenAddressRange(section.virtual_address, @min(section.size_of_raw_data, effectiveVirtualSize(section))); }
fn isPayloadSection(section: SectionHeader): bool { return std.mem.eql(u8, section.name[0..5], ".bun\x00"); }

pub fn readHeaders(pe: []const u8): Headers!PeUnwindErr {
    if (pe.len < 64 || std.mem.readInt(u16, pe[0..2], .little) != DOS_SIGNATURE) return error.InvalidPEFile;
    const pe_sig_off: usize = @intCast(u32At(pe, 60));
    if (pe_sig_off > pe.len || pe.len - pe_sig_off < 4 + @sizeOf(PEHeader)) return error.InvalidPEFile;
    if (u32At(pe, pe_sig_off) != PE_SIGNATURE) return error.InvalidPEFile;
    const pe_header_offset = pe_sig_off + 4;
    const file_header = readPodAt(PEHeader, pe, pe_header_offset) ?? return error.InvalidPEFile;
    const optional_header_offset = pe_header_offset + @sizeOf(PEHeader);
    const optional = readPodAt(OptionalHeader64, pe, optional_header_offset) ?? return error.InvalidPEFile;
    if (optional.magic != OPTIONAL_HEADER_MAGIC_64) return error.InvalidPEFile;
    const section_headers_offset = optional_header_offset + @as(usize, file_header.size_of_optional_header);
    const num_sections: usize = file_header.number_of_sections;
    const sec_size = @sizeOf(SectionHeader);
    if (section_headers_offset > pe.len || pe.len - section_headers_offset < num_sections * sec_size) return error.InvalidPEFile;
    let sections = OwnedList<SectionHeader>.init();
    let i: usize = 0;
    while (i < num_sections) : (i += 1) {
        const hdr = readPodAt(SectionHeader, pe, section_headers_offset + i * sec_size) ?? return error.InvalidPEFile;
        sections.append(hdr);
    }
    return Headers{
        layout: PELayout{
            pe_header_offset: pe_header_offset,
            optional_header_offset: optional_header_offset,
            section_headers_offset: section_headers_offset,
            num_sections: file_header.number_of_sections,
        },
        file_header: file_header, optional: optional, sections: move sections,
    };
}

pub fn findDirectory(headers: Headers, index: usize): DataDirectory? {
    if (index >= @as(usize, headers.optional.number_of_rva_and_sizes) || index >= 16) return null;
    const dir = headers.optional.data_directories[index];
    return if (dir.size > 0) dir else null;
}

pub fn findFileRange(headers: Headers, addresses: AddressRange): ByteRange? {
    for (section of headers.sections.slice()) {
        if (mappedAddresses(section).contains(addresses)) {
            const offset: usize = @intCast(addresses.start - @as(u64, section.virtual_address));
            const start = @as(usize, section.pointer_to_raw_data) + offset;
            return ByteRange{ start: start, end: start + @as(usize, @intCast(addresses.len())) };
        }
    }
    return null;
}

pub fn findFunctionTable(headers: Headers): (FunctionTable?)!PeUnwindErr {
    const dir = findDirectory(headers, IMAGE_DIRECTORY_ENTRY_EXCEPTION) ?? return null;
    const arch: Architecture = if (headers.file_header.machine == IMAGE_FILE_MACHINE_AMD64) .X86_64
        else if (headers.file_header.machine == IMAGE_FILE_MACHINE_ARM64) .Aarch64
        else return null;
    const range = findFileRange(headers, directoryAddresses(dir)) ?? return error.InvalidPEFile;
    if (range.len() % functionEntrySize(arch) != 0) return error.InvalidPEFile;
    return FunctionTable{ file_range: range, architecture: arch };
}

/// How compiled code is unwound: by the frame pointer, wherever in it.
pub struct CodeUnwinding {
    architecture: Architecture,
    code_size: u32,

    fn rowCount(): u32 {
        return switch (_.architecture) {
            .X86_64 => 1,
            .Aarch64 => @max(divCeilU32(_.code_size, ARM64_MAX_SIZE_OF_ROW), 1),
        };
    }

    fn sizeOfRows(): usize { return @as(usize, _.rowCount()) * functionEntrySize(_.architecture); }

    /// On arm64 the record says how much code a row covers: one for all rows but the last, and one for the last.
    fn records(): OwnedList<u8> {
        let out = OwnedList<u8>.init();
        switch (_.architecture) {
            .X86_64 => { for (b of AMD64_RECORD) { out.append(b); } },
            .Aarch64 => {
                const last = _.code_size - (_.rowCount() - 1) * ARM64_MAX_SIZE_OF_ROW;
                appendU32LE(&out, ARM64_HEADER | divCeilU32(ARM64_MAX_SIZE_OF_ROW, ARM64_INSTRUCTION_SIZE));
                for (b of ARM64_CODES) { out.append(b); }
                appendU32LE(&out, ARM64_HEADER | divCeilU32(last, ARM64_INSTRUCTION_SIZE));
                for (b of ARM64_CODES) { out.append(b); }
            },
        }
        return move out;
    }

    /// `code`, `records_addr`: their virtual addresses.
    fn rows(code: u32, records_addr: u32): OwnedList<u8> {
        let out = OwnedList<u8>.init();
        switch (_.architecture) {
            .X86_64 => {
                appendU32LE(&out, code);
                appendU32LE(&out, code + _.code_size);
                appendU32LE(&out, records_addr);
            },
            .Aarch64 => {
                const last = _.rowCount() - 1;
                let idx: u32 = 0;
                while (idx <= last) : (idx += 1) {
                    const rec_off: u32 = if (idx == last) ARM64_RECORD_SIZE else 0;
                    appendU32LE(&out, code + idx * ARM64_MAX_SIZE_OF_ROW);
                    appendU32LE(&out, records_addr + rec_off);
                }
            },
        }
        return move out;
    }
}

/// Checks whether the exception section needs raw-data expansion behind it in the file.
pub fn checkRoomForRows(image: []const u8, code_size: u32): (RoomExpansionNeed?)!PeUnwindErr {
    const headers = readHeaders(image)?;
    const found = findTable(headers) ?? return null;
    const section = findSectionThatEndsWith(headers, found.directory) ?? return null;
    const unwinding = CodeUnwinding{ architecture: found.table.architecture, code_size: code_size };
    const header = headers.sections.slice()[section];
    const used = header.virtual_size;
    const add_res = @addWithOverflow(used, @as(u32, @intCast(unwinding.sizeOfRows())));
    if (add_res[1] != 0) return null;
    const end = add_res[0];
    const ends_in_memory = alignUpU32(used, headers.optional.section_alignment)?;
    if (used > 0 && end > header.size_of_raw_data && end <= ends_in_memory) {
        return RoomExpansionNeed{ section: section, new_end: end };
    }
    return null;
}

/// Rows behind all others in the exception directory, which is copied behind the payload where it has no room for them.
pub struct NewRows {
    unwinding: CodeUnwinding,
    directory: DataDirectory,
    table: ByteRange,
    section_with_room: usize?,

    static fn plan(image: []const u8, code_size: u32): (NewRows?)!PeUnwindErr {
        const headers = readHeaders(image)?;
        const found = findTable(headers) ?? return null;
        const unwinding = CodeUnwinding{ architecture: found.table.architecture, code_size: code_size };
        const table_range = found.table.file_range;
        if (table_range.end > image.len || table_range.start > table_range.end) return null;
        const place = ByteRange{ start: table_range.end, end: table_range.end + unwinding.sizeOfRows() };
        let section_with_room: usize? = null;
        if (sec := findSectionThatEndsWith(headers, found.directory)) {
            if (hasRoom(image, headers, sec, place)?) { section_with_room = sec; }
        }
        return NewRows{ unwinding: unwinding, directory: found.directory, table: table_range, section_with_room: section_with_room };
    }

    /// Of what `write` puts behind the payload: the records, and with a copy the directory that was there and all rows.
    fn size(): usize {
        const recs = _.unwinding.records();
        const rec_len = recs.len();
        if (_.section_with_room != null) return rec_len;
        return rec_len + @sizeOf(DataDirectory) + _.table.len() + _.unwinding.sizeOfRows();
    }

    /// `code` lies behind every other function of the image. `end` is where the `size` bytes behind the payload are.
    fn write(image: []u8, code: u32, end: u32, end_in_file: usize)!PeUnwindErr {
        let headers = readHeaders(image)?;
        const recs = _.unwinding.records();
        const rec_slice = recs.slice();
        @memcpy(image[end_in_file..end_in_file + rec_slice.len], rec_slice);
        const new_rows = _.unwinding.rows(code, end);
        const new_rows_slice = new_rows.slice();
        const total_size = _.directory.size + @as(u32, @intCast(new_rows_slice.len));
        if (section := _.section_with_room) {
            @memcpy(image[_.table.end.._.table.end + new_rows_slice.len], new_rows_slice);
            resizeTable(image, &headers, section, total_size);
            return;
        }
        const original = end_in_file + rec_slice.len;
        const rows_off = original + @sizeOf(DataDirectory);
        writePodAt(DataDirectory, image, original, _.directory);
        std.mem.copyForwards(u8, image[rows_off..rows_off + _.table.len()], image[_.table.start.._.table.end]);
        const new_rows_dst = rows_off + _.table.len();
        @memcpy(image[new_rows_dst..new_rows_dst + new_rows_slice.len], new_rows_slice);
        const virtual_address = end + @as(u32, @intCast(rows_off - end_in_file));
        setDirectory(image, &headers, DataDirectory{ virtual_address: virtual_address, size: total_size });
    }
}

/// The rows of a payload, with addresses from the payload's start.
pub struct PayloadRows {
    words: OwnedList<u32>,
    table: u32?,

    static fn find(image: []const u8): PayloadRows? {
        const headers = readHeaders(image) catch return null;
        const payload_addr = findPayloadAddress(headers) ?? return null;
        const found = findTable(headers) ?? return null;
        const rows_range = findRowsFrom(payload_addr, image, found.table) ?? return null;
        if (rows_range.end > image.len || rows_range.start > rows_range.end) return null;
        const rows_bytes = image[rows_range.start..rows_range.end];
        let words = OwnedList<u32>.init();
        let off: usize = 0;
        while (off + 4 <= rows_bytes.len) : (off += 4) {
            const w = u32At(rows_bytes, off);
            if (w < payload_addr) return null;
            words.append(w - payload_addr);
        }
        const table_off: u32? = if (found.directory.virtual_address >= payload_addr) found.directory.virtual_address - payload_addr else null;
        return PayloadRows{ words: move words, table: table_off };
    }

    fn eql(other: PayloadRows): bool {
        return _.table == other.table && std.mem.eql(u32, _.words.slice(), other.words.slice());
    }

    /// Whether anything had to change. Does not recompute the checksum.
    fn write(image: []u8): bool!PeUnwindErr {
        if (existing := PayloadRows.find(image)) { if (_.eql(existing)) return false; }
        let headers = readHeaders(image)?;
        const payload_addr = findPayloadAddress(headers) ?? return error.InvalidPEFile;
        if (offset := _.table) {
            const dir = headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION];
            const sum = @addWithOverflow(payload_addr, offset);
            if (sum[1] != 0) return error.Overflow;
            setDirectory(image, &headers, DataDirectory{ virtual_address: sum[0], size: dir.size });
        }
        const found = findTable(headers) ?? return error.InvalidPEFile;
        const range = found.table.file_range;
        if (range.end > image.len || range.start > range.end) return error.InvalidPEFile;
        const word_count = range.len() / 4;
        const my_words = _.words.slice();
        if (word_count < my_words.len) return error.InvalidPEFile;
        let i: usize = 0;
        while (i < my_words.len) : (i += 1) {
            const dst_off = range.start + (word_count - 1 - i) * 4;
            const le = std.mem.toBytes(std.mem.nativeToLittle(u32, payload_addr +% my_words[my_words.len - 1 - i]));
            @memcpy(image[dst_off..dst_off + 4], le[0..4]);
        }
        return true;
    }
}

/// Takes out the rows of a `.bun` section at `bun_address`.
pub fn removeRows(image: []u8, bun_address: u32)!PeUnwindErr {
    let headers = readHeaders(image)?;
    const found = findTable(headers) ?? return;
    if (found.directory.virtual_address >= bun_address) {
        const orig = readOriginalDirectory(image, found.table.file_range.start) ?? return error.SectionExists;
        const addresses = directoryAddresses(orig);
        if (addresses.end > @as(u64, bun_address) || findFileRange(headers, addresses) == null) return error.SectionExists;
        setDirectory(image, &headers, orig);
        return;
    }
    const rows = findRowsFrom(bun_address, image, found.table) ?? return;
    const section = findSectionThatEndsWith(headers, found.directory) ?? return error.SectionExists;
    const new_size = found.directory.size - @as(u32, @intCast(rows.len()));
    @memset(image[rows.start..rows.end], 0);
    resizeTable(image, &headers, section, new_size);
}

fn findRowsFrom(address: u32, image: []const u8, table: FunctionTable): ByteRange? {
    const row_size = functionEntrySize(table.architecture);
    const range = table.file_range;
    if (range.end > image.len || range.start > range.end) return null;
    const total_rows = range.len() / row_size;
    let count: usize = 0;
    while (count < total_rows) : (count += 1) {
        if (u32At(image, range.end - (count + 1) * row_size) < address) break;
    }
    if (count == 0) return null;
    return ByteRange{ start: range.end - count * row_size, end: range.end };
}
fn readOriginalDirectory(image: []const u8, rows_start: usize): DataDirectory? {
    const dir_size = @sizeOf(DataDirectory);
    if (rows_start < dir_size || rows_start > image.len) return null;
    const start = rows_start - dir_size;
    return DataDirectory{ virtual_address: u32At(image, start), size: u32At(image, start + 4) };
}
fn findPayloadAddress(headers: Headers): u32? {
    for (section of headers.sections.slice()) { if (isPayloadSection(section)) return section.virtual_address; }
    return null;
}
fn findTable(headers: Headers): DirectoryAndTable? {
    const directory = findDirectory(headers, IMAGE_DIRECTORY_ENTRY_EXCEPTION) ?? return null;
    const table_opt = findFunctionTable(headers) catch return null;
    const table = table_opt ?? return null;
    return DirectoryAndTable{ directory: directory, table: table };
}
fn hasRoom(image: []const u8, headers: Headers, section: usize, behind_table: ByteRange): bool!PeUnwindErr {
    const header = headers.sections.slice()[section];
    const used = effectiveVirtualSize(header);
    const pages = alignUpU32(used, headers.optional.section_alignment)?;
    const limit = @min(pages, header.size_of_raw_data);
    const room: u32 = if (limit > used) limit - used else 0;
    if (@as(usize, room) < behind_table.len() || behind_table.end > image.len || behind_table.start > behind_table.end) return false;
    for (b of image[behind_table.start..behind_table.end]) { if (b != 0) return false; }
    return true;
}
fn findSectionThatEndsWith(headers: Headers, directory: DataDirectory): usize? {
    const table_addrs = directoryAddresses(directory);
    const secs = headers.sections.slice();
    let i: usize = 0;
    while (i < secs.len) : (i += 1) {
        const addrs = widenAddressRange(secs[i].virtual_address, effectiveVirtualSize(secs[i]));
        if (addrs.contains(table_addrs) && addrs.end == table_addrs.end) return i;
    }
    return null;
}
fn setDirectory(image: []u8, headers: *Headers, directory: DataDirectory) {
    headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION] = directory;
    writePodAt(OptionalHeader64, image, headers.layout.optional_header_offset, headers.optional);
}
fn resizeTable(image: []u8, headers: *Headers, section: usize, size: u32) {
    const virtual_address = headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION].virtual_address;
    let sec_hdr = headers.sections.slice()[section];
    sec_hdr.virtual_size = virtual_address - sec_hdr.virtual_address + size;
    unsafe { headers.sections.ptr[section] = sec_hdr; }
    writePodAt(SectionHeader, image, headers.layout.section_headers_offset + section * @sizeOf(SectionHeader), sec_hdr);
    setDirectory(image, headers, DataDirectory{ virtual_address: virtual_address, size: size });
}
