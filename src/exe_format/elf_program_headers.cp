// Source: bun-v1.5.0 src/exe_format/elf_program_headers.rs | Eco: standalone
//! ELF64 program header table parsing, reserved segment discovery, and
//! in-place relocation into the `"Bun\0"` `PT_NOTE` room descriptor.

import bun from "bun";
import elf from "./elf.cp";
import elf_ranges from "./elf_ranges.cp";
import macho_types from "./macho_types.cp";

const Elf64_Ehdr = elf.Elf64_Ehdr;
const Elf64_Phdr = elf.Elf64_Phdr;
const Elf64_Shdr = elf.Elf64_Shdr;
const ImageErr = elf_ranges.ImageErr;
const Architecture = elf_ranges.Architecture;

// In PT_LOOS..=PT_HIOS: the kernel and every libc skip it.
pub const PT_BUN_RESERVED: u32 = 0x6fb0_0001;
/// Spans the payload's segments. llvm-strip writes a second copy of a section that no single segment contains.
pub const PT_BUN_PAYLOAD: u32 = 0x6fb0_0002;
pub const PT_NULL: u32 = elf.PT_NULL;
pub const PT_LOAD: u32 = elf.PT_LOAD;
pub const PT_NOTE: u32 = elf.PT_NOTE;
pub const PT_PHDR: u32 = elf.PT_PHDR;
pub const PF_W: u32 = elf.PF_W;

// FreeBSD reads program headers from the first page only (imgact_elf.c, phdr_in_zero_page).
const MAX_TABLE_END_OFFSET: u64 = 4096;
// Linux refuses a table that is larger than a page (binfmt_elf.c, load_elf_phdrs).
const MAX_TABLE_SIZE: u64 = 4096;
const EI_OSABI: usize = 7;
const ELFOSABI_FREEBSD: u8 = 9;
// Type of the note named "Bun\0" whose descriptor is room for the program header table.
pub const NT_BUN_PROGRAM_HEADER_ROOM: u32 = 1;

const PN_XNUM: u16 = 0xffff;
const PROGRAM_HEADER_SIZE: usize = @sizeOf(Elf64_Phdr);
const PROGRAM_HEADER_ALIGNMENT: u64 = 8;
const ROOM_NOTE_NAME = "Bun\x00";

/// `PT_BUN_PAYLOAD`, data before the compiled code, the code, data after it.
pub const PAYLOAD_SEGMENT_COUNT: usize = 4;

/// Owned RAII growable list isolating allocator operations in `unsafe {}` and `~init()`.
pub struct PhdrList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PhdrList<T> {
        return PhdrList<T>{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): PhdrList<T> {
        let list = PhdrList<T>.init();
        if (cap > 0) list.reserve(cap);
        return list;
    }

    static fn fromSlice(items: []const T): PhdrList<T> {
        let list = PhdrList<T>.initCapacity(items.len);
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

    fn insert(*_, index: usize, item: T) {
        _.reserve(_.len_val + 1);
        let i: usize = _.len_val;
        while (i > index) {
            unsafe {
                _.ptr[i] = _.ptr[i - 1];
            }
            i -= 1;
        }
        unsafe {
            _.ptr[index] = item;
        }
        _.len_val += 1;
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

    fn clone(): PhdrList<T> {
        return PhdrList<T>.fromSlice(_.slice());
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

pub struct ReservedSegment {
    header_index: usize,
    header_count: usize,
    address: u64,
}

pub struct UsizeRange {
    start: usize,
    end: usize,

    fn len(): usize {
        return if (_.end > _.start) _.end - _.start else 0;
    }
}

pub fn findReservedSegment(elf_bytes: []const u8): ReservedSegment? {
    const ehdr = readHeader(elf_bytes) catch return null;
    const raw = bytesAt(elf_bytes, ehdr.e_phoff, tableSize(usize(ehdr.e_phnum))) ?? return null;
    const count = raw.len / PROGRAM_HEADER_SIZE;
    let headers = PhdrList<Elf64_Phdr>.initCapacity(count);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const off = i * PROGRAM_HEADER_SIZE;
        headers.push(elf.readStruct(Elf64_Phdr, raw[off..off + PROGRAM_HEADER_SIZE]));
    }
    const items = headers.slice();
    let header_index: usize? = null;
    i = 0;
    while (i < items.len) : (i += 1) {
        if (items[i].p_type == PT_BUN_RESERVED) {
            header_index = i;
            break;
        }
    }
    const start_idx = header_index ?? return null;
    let header_count: usize = 0;
    let j: usize = start_idx;
    while (j < items.len && items[j].p_type == PT_BUN_RESERVED) : (j += 1) {
        header_count += 1;
    }
    return ReservedSegment{
        header_index: start_idx,
        header_count: header_count,
        address: items[start_idx].p_vaddr,
    };
}

pub fn readHeader(elf_bytes: []const u8): Elf64_Ehdr!ImageErr {
    elf.validateElf64Le(elf_bytes) catch return error.UnrecognizedExecutable;
    const ehdr = elf.readEhdr(elf_bytes);
    const uses_extended_numbering = ehdr.e_phnum == PN_XNUM ||
        usize(ehdr.e_shnum) >= elf.SHN_LORESERVE ||
        (ehdr.e_shnum == 0 && ehdr.e_shoff != 0);
    const program_headers = HeaderTable{
        offset: ehdr.e_phoff,
        count: ehdr.e_phnum,
        entry_size: ehdr.e_phentsize,
    };
    const section_headers = HeaderTable{
        offset: ehdr.e_shoff,
        count: ehdr.e_shnum,
        entry_size: ehdr.e_shentsize,
    };
    if (uses_extended_numbering ||
        !program_headers.isInFile(Elf64_Phdr, elf_bytes.len) ||
        !section_headers.isInFile(Elf64_Shdr, elf_bytes.len))
    {
        return error.MalformedHeaders;
    }
    return ehdr;
}

pub fn bytesAt(bytes: []const u8, offset: u64, size: u64): ([]const u8)? {
    if (offset > u64(bytes.len)) return null;
    const off = usize(offset);
    if (size > u64(bytes.len - off)) return null;
    const sz = usize(size);
    return bytes[off..off + sz];
}

pub fn bytesAtMut(bytes: []u8, offset: u64, size: u64): ([]u8)? {
    if (offset > u64(bytes.len)) return null;
    const off = usize(offset);
    if (size > u64(bytes.len - off)) return null;
    const sz = usize(size);
    return bytes[off..off + sz];
}

pub fn tableSize(header_count: usize): u64 {
    return u64(header_count) * u64(PROGRAM_HEADER_SIZE);
}

struct HeaderTable {
    offset: u64,
    count: u16,
    entry_size: u16,

    fn isInFile(comptime Entry: type, file_size: usize): bool {
        const has_expected_entries = _.count == 0 || usize(_.entry_size) == @sizeOf(Entry);
        const size = u64(_.count) * u64(@sizeOf(Entry));
        const end = std.math.add(u64, _.offset, size) catch return false;
        return has_expected_entries && end <= u64(file_size);
    }
}

@c pub struct NoteHeader {
    name_size: u32 = 0,
    descriptor_size: u32 = 0,
    note_type: u32 = 0,
}

pub struct FileExtent {
    offset: u64,
    size: u64,
}

struct TableLocation {
    file_offset: u64,
    capacity: usize,
    address: u64?,
}

pub fn noteAlignment(segment_alignment: u64): usize {
    return if (segment_alignment == 8) 8 else 4;
}

fn checkedNextMultipleOf(value: usize, alignment: usize): usize? {
    if (alignment == 0) return value;
    const rem = value % alignment;
    if (rem == 0) return value;
    return std.math.add(usize, value, alignment - rem) catch null;
}

pub fn findNoteDescriptor(
    notes: []const u8,
    alignment: usize,
    name: []const u8,
    note_type: u32,
): UsizeRange? {
    let note_start: usize = 0;
    while (true) {
        const name_start = std.math.add(usize, note_start, @sizeOf(NoteHeader)) catch return null;
        if (name_start > notes.len) return null;
        const header = elf.readStruct(NoteHeader, notes[note_start..name_start]);
        const name_end = std.math.add(usize, name_start, usize(header.name_size)) catch return null;
        if (name_end > notes.len) return null;
        const descriptor_start = checkedNextMultipleOf(name_end, alignment) ?? return null;
        const descriptor_end = std.math.add(usize, descriptor_start, usize(header.descriptor_size)) catch return null;
        if (descriptor_end > notes.len) return null;
        const note_name = notes[name_start..name_end];
        if (header.note_type == note_type && std.mem.eql(u8, note_name, name)) {
            return UsizeRange{ start: descriptor_start, end: descriptor_end };
        }
        note_start = checkedNextMultipleOf(descriptor_end, alignment) ?? return null;
    }
}

fn findRoomDescriptor(elf_bytes: []const u8, segment: Elf64_Phdr): FileExtent? {
    const notes = bytesAt(elf_bytes, segment.p_offset, segment.p_filesz) ?? return null;
    const descriptor = findNoteDescriptor(
        notes,
        noteAlignment(segment.p_align),
        ROOM_NOTE_NAME,
        NT_BUN_PROGRAM_HEADER_ROOM,
    ) ?? return null;
    return FileExtent{
        offset: segment.p_offset + u64(descriptor.start),
        size: u64(descriptor.len()),
    };
}

// Linux before 5.18 computes AT_PHDR as the first segment's p_vaddr - p_offset + e_phoff.
fn findTableAddress(headers: []const Elf64_Phdr, table: FileExtent): u64? {
    const table_end = std.math.add(u64, table.offset, table.size) catch return null;
    for (load of headers) {
        if (load.p_type == PT_LOAD && load.p_offset == 0 && table_end <= load.p_filesz) {
            return std.math.add(u64, load.p_vaddr, table.offset) catch null;
        }
    }
    return null;
}

pub fn computeRoomCapacity(room: FileExtent, os_abi: u8): usize {
    const max_size: u64 = if (os_abi == ELFOSABI_FREEBSD)
        (if (MAX_TABLE_END_OFFSET > room.offset) MAX_TABLE_END_OFFSET - room.offset else 0)
    else
        MAX_TABLE_SIZE;
    return usize(@min(room.size, max_size) / u64(PROGRAM_HEADER_SIZE));
}

fn findRoom(elf_bytes: []const u8, headers: []const Elf64_Phdr): TableLocation? {
    let found_room: FileExtent? = null;
    for (segment of headers) {
        if (segment.p_type != PT_NOTE) continue;
        if (desc := findRoomDescriptor(elf_bytes, segment)) {
            found_room = desc;
            break;
        }
    }
    const room = found_room ?? return null;
    if (room.offset % PROGRAM_HEADER_ALIGNMENT != 0) return null;
    const address = findTableAddress(headers, room) ?? return null;
    if (EI_OSABI >= elf_bytes.len) return null;
    return TableLocation{
        file_offset: room.offset,
        capacity: computeRoomCapacity(room, elf_bytes[EI_OSABI]),
        address: address,
    };
}

pub struct ProgramHeaderTable {
    headers: PhdrList<Elf64_Phdr>,
    cap_val: usize,
    file_offset: u64,
    address: u64?,
    previous_file_offset: u64,
    previous_count: usize,

    static fn read(elf_bytes: []const u8, ehdr: Elf64_Ehdr): ProgramHeaderTable!ImageErr {
        const count = usize(ehdr.e_phnum);
        const current = FileExtent{
            offset: ehdr.e_phoff,
            size: tableSize(count),
        };
        const raw = bytesAt(elf_bytes, current.offset, current.size) ?? return error.MalformedHeaders;
        let headers = PhdrList<Elf64_Phdr>.initCapacity(count);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const off = i * PROGRAM_HEADER_SIZE;
            headers.push(elf.readStruct(Elf64_Phdr, raw[off..off + PROGRAM_HEADER_SIZE]));
        }
        let location = TableLocation{
            file_offset: current.offset,
            capacity: count,
            address: findTableAddress(headers.slice(), current),
        };
        if (room := findRoom(elf_bytes, headers.slice())) {
            if (room.capacity >= count) {
                location = room;
            }
        }
        return ProgramHeaderTable{
            headers: move headers,
            cap_val: location.capacity,
            file_offset: location.file_offset,
            address: location.address,
            previous_file_offset: current.offset,
            previous_count: count,
        };
    }

    fn capacity(): usize {
        return _.cap_val;
    }

    fn endFileOffset(): u64 {
        return _.file_offset + tableSize(_.cap_val);
    }

    fn insertByAddress(*_, header: Elf64_Phdr) {
        const items = _.headers.slice();
        let next_by_address: usize? = null;
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const other = items[i];
            if ((other.p_type == PT_LOAD || other.p_type == PT_BUN_RESERVED) && other.p_vaddr > header.p_vaddr) {
                next_by_address = i;
                break;
            }
        }
        let after_last_load: usize? = null;
        let j: usize = items.len;
        while (j > 0) {
            j -= 1;
            if (items[j].p_type == PT_LOAD) {
                after_last_load = j + 1;
                break;
            }
        }
        const index = next_by_address ?? (after_last_load ?? items.len);
        _.headers.insert(index, header);
    }

    fn retainNotType(*_, excluded_type: u32) {
        let items = _.headers.sliceMut();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < items.len) : (read_idx += 1) {
            if (items[read_idx].p_type != excluded_type) {
                items[write_idx] = items[read_idx];
                write_idx += 1;
            }
        }
        _.headers.len_val = write_idx;
    }

    fn write(elf_bytes: []u8): void!ImageErr {
        if (_.headers.len() > _.cap_val) {
            return error.HeaderRoomExhausted;
        }
        const ehdr_bytes = bytesAt(elf_bytes, 0, u64(@sizeOf(Elf64_Ehdr))) ?? return error.MalformedHeaders;
        let ehdr = elf.readStruct(Elf64_Ehdr, ehdr_bytes);
        ehdr.e_phoff = _.file_offset;
        if (_.headers.len() > 0xffff) {
            return error.HeaderRoomExhausted;
        }
        ehdr.e_phnum = u16(_.headers.len());

        const previous_size = tableSize(_.previous_count);
        const prev_slice = bytesAtMut(elf_bytes, _.previous_file_offset, previous_size) ?? return error.MalformedHeaders;
        @memset(prev_slice, 0);

        const table = bytesAtMut(elf_bytes, _.file_offset, tableSize(_.cap_val)) ?? return error.MalformedHeaders;
        @memset(table, 0);
        const items = _.headers.slice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const off = i * PROGRAM_HEADER_SIZE;
            const resolved = _.resolveTableSegment(items[i]);
            elf.writeStruct(Elf64_Phdr, table[off..off + PROGRAM_HEADER_SIZE], resolved);
        }
        elf.writeStruct(Elf64_Ehdr, elf_bytes, ehdr);
    }

    fn resolveTableSegment(header: Elf64_Phdr): Elf64_Phdr {
        if (header.p_type != PT_PHDR) return header;
        const size = tableSize(_.headers.len());
        let out = header;
        out.p_offset = _.file_offset;
        out.p_vaddr = _.address ?? header.p_vaddr;
        out.p_paddr = _.address ?? header.p_paddr;
        out.p_filesz = size;
        out.p_memsz = size;
        return out;
    }
}

// --- Test fixtures & standalone verification (1:1 port of Rust #[cfg(test)] mod tests) ---

pub const BASE_ADDRESS: u64 = 0x20_0000;
pub const EHDR_SIZE: u64 = u64(@sizeOf(Elf64_Ehdr));
pub const PHDR_SIZE: u64 = u64(PROGRAM_HEADER_SIZE);
const SHDR_SIZE: usize = @sizeOf(Elf64_Shdr);
pub const TOY_SEGMENT_COUNT: u64 = 7;
const NOTE_INDEX: usize = 1;
const READ_ONLY_INDEX: usize = 2;
pub const TEXT_INDEX: usize = 3;
pub const DATA_INDEX: usize = 4;
pub const DYNAMIC_INDEX: usize = 5;
pub const STACK_INDEX: usize = 6;
pub const NOTES_OFFSET: u64 = EHDR_SIZE + TOY_SEGMENT_COUNT * PHDR_SIZE;
pub const NOTE_HEADER_SIZE: u64 = 16;
pub const ROOM_OFFSET: u64 = NOTES_OFFSET + NOTE_HEADER_SIZE;
const ROOM_SIZE: u32 = 3584;
pub const ROOM_CAPACITY: usize = 64;
pub const BUILD_ID_NOTE_SIZE: u64 = NOTE_HEADER_SIZE + 20;
pub const RODATA_OFFSET: u64 = 0x1100;
const ET_EXEC: u16 = 2;
pub const PT_DYNAMIC: u32 = 2;
const PT_GNU_STACK: u32 = 0x6474_e551;
const PF_X: u32 = 1;
const PF_R: u32 = 4;
const SHT_DYNAMIC: u32 = 6;
const SHT_NOTE: u32 = 7;
const NT_GNU_BUILD_ID: u32 = 3;

// The top byte of the product differs from page to page, so a shift by whole pages shows.
pub fn toyByte(address: u64): u8 {
    const hi: u64 = 0x9e37_79b9;
    const lo: u64 = 0x7f4a_7c15;
    const mul: u64 = (hi << 32) | lo;
    return u8((address *% mul) >> 56);
}

fn createNullSectionHeader(): Elf64_Shdr {
    let zeros: [SHDR_SIZE]u8 = undefined;
    @memset(zeros[0..SHDR_SIZE], 0);
    return elf.readStruct(Elf64_Shdr, zeros[0..SHDR_SIZE]);
}

fn createNoteHeader(name: []const u8, note_type: u32, descriptor_size: u32): [16]u8 {
    let header: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    std.mem.writeInt(u32, header[0..4], u32(name.len), .little);
    std.mem.writeInt(u32, header[4..8], descriptor_size, .little);
    std.mem.writeInt(u32, header[8..12], note_type, .little);
    let i: usize = 0;
    while (i < name.len && i < 4) : (i += 1) {
        header[12 + i] = name[i];
    }
    return header;
}

fn createRoomNoteHeader(descriptor_size: u32): [16]u8 {
    return createNoteHeader(ROOM_NOTE_NAME, NT_BUN_PROGRAM_HEADER_ROOM, descriptor_size);
}

fn createSegment(
    p_type: u32,
    p_flags: u32,
    p_align: u64,
    first: Elf64_Shdr,
    last: Elf64_Shdr,
): Elf64_Phdr {
    const last_file_size: u64 = if (last.sh_type == elf.SHT_NOBITS) 0 else last.sh_size;
    return Elf64_Phdr{
        p_type: p_type,
        p_flags: p_flags,
        p_offset: first.sh_offset,
        p_vaddr: first.sh_addr,
        p_paddr: first.sh_addr,
        p_filesz: last.sh_offset + last_file_size - first.sh_offset,
        p_memsz: last.sh_addr + last.sh_size - first.sh_addr,
        p_align: p_align,
    };
}

struct ToyBuilder {
    page_size: u64,
    bytes: PhdrList<u8>,
    address: u64,
    section_names: PhdrList<u8>,
    sections: PhdrList<Elf64_Shdr>,

    fn appendPattern(*_, size: u64) {
        let i: u64 = 0;
        while (i < size) : (i += 1) {
            _.bytes.push(toyByte(_.address + i));
        }
        _.address += size;
    }

    fn startSegment(*_) {
        const page_offset = u64(_.bytes.len()) % _.page_size;
        _.address = elf.alignUp(_.address, _.page_size) + page_offset;
    }

    fn addSection(*_, name: []const u8, kind: u32, flags: u64, size: u64): Elf64_Shdr {
        const is_allocated = (flags & elf.SHF_ALLOC) != 0;
        let header = createNullSectionHeader();
        header.sh_name = u32(_.section_names.len());
        header.sh_type = kind;
        header.sh_flags = flags;
        header.sh_addr = if (is_allocated) _.address else 0;
        header.sh_offset = u64(_.bytes.len());
        header.sh_size = size;
        header.sh_addralign = 1;
        _.section_names.appendSlice(name);
        _.section_names.push(0);
        _.sections.push(header);
        if (kind == elf.SHT_NOBITS) {
            _.address += size;
        } else {
            _.appendPattern(size);
        }
        return header;
    }

    fn finish(move _, e_machine: u16, e_entry: u64, segments: []const Elf64_Phdr): PhdrList<u8> {
        let builder = move _;
        const shstrtab_name = ".shstrtab";
        const names_size = u64(builder.section_names.len() + shstrtab_name.len + 1);
        const names = builder.addSection(shstrtab_name, elf.SHT_STRTAB, 0, names_size);
        writeBytesAt(builder.bytes.sliceMut(), names.sh_offset, builder.section_names.slice());

        const e_shoff = elf.alignUp(u64(builder.bytes.len()), 8);
        const file_size = usize(e_shoff) + builder.sections.len() * SHDR_SIZE;
        builder.bytes.resize(file_size, 0);

        const secs = builder.sections.slice();
        let i: usize = 0;
        while (i < secs.len) : (i += 1) {
            const off = usize(e_shoff) + i * SHDR_SIZE;
            elf.writeStruct(Elf64_Shdr, builder.bytes.sliceMut()[off..off + SHDR_SIZE], secs[i]);
        }
        i = 0;
        while (i < segments.len) : (i += 1) {
            const off = usize(EHDR_SIZE) + i * PROGRAM_HEADER_SIZE;
            elf.writeStruct(Elf64_Phdr, builder.bytes.sliceMut()[off..off + PROGRAM_HEADER_SIZE], segments[i]);
        }
        const ehdr = Elf64_Ehdr{
            e_ident: [ 0x7f, 'E', 'L', 'F', 2, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 0 ],
            e_type: ET_EXEC,
            e_machine: e_machine,
            e_version: 1,
            e_entry: e_entry,
            e_phoff: EHDR_SIZE,
            e_shoff: e_shoff,
            e_flags: 0,
            e_ehsize: u16(EHDR_SIZE),
            e_phentsize: u16(PHDR_SIZE),
            e_phnum: u16(segments.len),
            e_shentsize: u16(SHDR_SIZE),
            e_shnum: u16(secs.len),
            e_shstrndx: u16(secs.len - 1),
        };
        elf.writeStruct(Elf64_Ehdr, builder.bytes.sliceMut(), ehdr);
        return move builder.bytes;
    }
}

fn writeBytesAt(buf: []u8, offset: u64, src: []const u8) {
    const off = usize(offset);
    @memcpy(buf[off..off + src.len], src);
}

pub fn toyElf(arch: Architecture, has_room: bool): PhdrList<u8> {
    const e_machine: u16 = switch (arch) {
        .X86_64 => elf.EM_X86_64,
        .Aarch64 => elf.EM_AARCH64,
    };
    const page_size: u64 = switch (arch) {
        .X86_64 => 0x1000,
        .Aarch64 => 0x1_0000,
    };
    let section_names = PhdrList<u8>.init();
    section_names.push(0);
    let sections = PhdrList<Elf64_Shdr>.init();
    sections.push(createNullSectionHeader());
    let toy = ToyBuilder{
        page_size: page_size,
        bytes: PhdrList<u8>.init(),
        address: BASE_ADDRESS,
        section_names: move section_names,
        sections: move sections,
    };
    const executable = elf.SHF_ALLOC | elf.SHF_EXECINSTR;
    const writable = elf.SHF_ALLOC | elf.SHF_WRITE;
    const room_note_size = NOTE_HEADER_SIZE + u64(ROOM_SIZE);

    toy.appendPattern(NOTES_OFFSET);
    let room_note: Elf64_Shdr? = null;
    if (has_room) {
        room_note = toy.addSection(".note.bun", SHT_NOTE, elf.SHF_ALLOC, room_note_size);
    }
    const build_id_note = toy.addSection(".note.gnu.build-id", SHT_NOTE, elf.SHF_ALLOC, BUILD_ID_NOTE_SIZE);
    toy.appendPattern(RODATA_OFFSET - u64(toy.bytes.len()));
    * = toy.addSection(".rodata", elf.SHT_PROGBITS, elf.SHF_ALLOC, 8 * page_size);
    * = toy.addSection(".bun_builtins", elf.SHT_PROGBITS, elf.SHF_ALLOC, 0x300);
    * = toy.addSection(".bun_trim", elf.SHT_PROGBITS, elf.SHF_ALLOC, 0x1000);
    const features = toy.addSection(".bun_features", elf.SHT_PROGBITS, elf.SHF_ALLOC, 0x400);
    toy.startSegment();
    const text = toy.addSection(".text", elf.SHT_PROGBITS, executable, 8 * page_size);
    toy.startSegment();
    const dynamic = toy.addSection(".dynamic", SHT_DYNAMIC, writable, 0x100);
    * = toy.addSection(".data", elf.SHT_PROGBITS, writable, 2 * page_size);
    const payload = toy.addSection(".bun", elf.SHT_PROGBITS, writable, 16);
    const bss = toy.addSection(".bss", elf.SHT_NOBITS, writable, 2 * page_size);
    * = toy.addSection(".comment", elf.SHT_PROGBITS, 0, 0x20);

    if (note := room_note) {
        const header = createRoomNoteHeader(ROOM_SIZE);
        writeBytesAt(toy.bytes.sliceMut(), note.sh_offset, header[0..16]);
    }
    const build_id_header = createNoteHeader("GNU\x00", NT_GNU_BUILD_ID, 20);
    writeBytesAt(toy.bytes.sliceMut(), build_id_note.sh_offset, build_id_header[0..16]);
    const zeros16: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    writeBytesAt(toy.bytes.sliceMut(), payload.sh_offset, zeros16[0..16]);

    let file_start = createNullSectionHeader();
    file_start.sh_addr = BASE_ADDRESS;
    let table_sec = createNullSectionHeader();
    table_sec.sh_addr = BASE_ADDRESS + EHDR_SIZE;
    table_sec.sh_offset = EHDR_SIZE;
    table_sec.sh_size = TOY_SEGMENT_COUNT * PHDR_SIZE;

    const first_note = room_note ?? build_id_note;
    const note_align: u64 = if (has_room) 8 else 4;
    let gnu_stack = Elf64_Phdr.zeroed();
    gnu_stack.p_type = PT_GNU_STACK;
    gnu_stack.p_flags = PF_R | PF_W;
    const segments: [7]Elf64_Phdr = [
        createSegment(PT_PHDR, PF_R, 8, table_sec, table_sec),
        createSegment(PT_NOTE, PF_R, note_align, first_note, build_id_note),
        createSegment(PT_LOAD, PF_R, page_size, file_start, features),
        createSegment(PT_LOAD, PF_R | PF_X, page_size, text, text),
        createSegment(PT_LOAD, PF_R | PF_W, page_size, dynamic, bss),
        createSegment(PT_DYNAMIC, PF_R | PF_W, 8, dynamic, dynamic),
        gnu_stack,
    ];
    return toy.finish(e_machine, text.sh_addr, segments[0..7]);
}

pub fn isZeroAt(elf_bytes: []const u8, offset: u64, size: u64): bool {
    const bytes = bytesAt(elf_bytes, offset, size) ?? return false;
    for (b of bytes) {
        if (b != 0) return false;
    }
    return true;
}

fn verifyMalformedHeadersAreErrors(): bool {
    const base = toyElf(.X86_64, true);
    let case_idx: usize = 0;
    while (case_idx < 9) : (case_idx += 1) {
        let mutated = base.clone();
        let ehdr = elf.readEhdr(mutated.slice());
        if (case_idx == 0) ehdr.e_phnum = 0xfffe
        else if (case_idx == 1) ehdr.e_phnum = PN_XNUM
        else if (case_idx == 2) ehdr.e_phentsize = 32
        else if (case_idx == 3) ehdr.e_phoff = std.math.maxInt(u64) - 8
        else if (case_idx == 4) ehdr.e_shentsize = 40
        else if (case_idx == 5) ehdr.e_shnum = 0xff00
        else if (case_idx == 6) ehdr.e_shnum = 0
        else if (case_idx == 7) ehdr.e_shoff += 8
        else ehdr.e_shoff = std.math.maxInt(u64) - 8;
        elf.writeStruct(Elf64_Ehdr, mutated.sliceMut(), ehdr);
        const res = readHeader(mutated.slice()) catch |e| {
            if (e != error.MalformedHeaders) return false;
            continue;
        };
        * = res;
        return false;
    }
    return true;
}

fn verifyOtherFilesAreNotRecognized(): bool {
    const base = toyElf(.X86_64, true);
    if (findReservedSegment(base.slice()) != null) return false;
    const short_res = readHeader(base.slice()[0..63]) catch |e| {
        if (e != error.UnrecognizedExecutable) return false;
        let macho = PhdrList<u8>.initCapacity(4096);
        macho.resize(4096, 0);
        std.mem.writeInt(u32, macho.sliceMut()[0..4], macho_types.MH_MAGIC_64, .little);
        const m_res = readHeader(macho.slice()) catch |me| {
            return me == error.UnrecognizedExecutable && findReservedSegment(macho.slice()) == null;
        };
        * = m_res;
        return false;
    };
    * = short_res;
    return false;
}

fn verifyRoomCapacityOnFreebsdAndLinux(): bool {
    const fbsd = computeRoomCapacity(FileExtent{ offset: ROOM_OFFSET, size: u64(ROOM_SIZE) }, ELFOSABI_FREEBSD);
    if (fbsd != ROOM_CAPACITY) return false;
    if (computeRoomCapacity(FileExtent{ offset: 0x3a0, size: u64(ROOM_SIZE) }, ELFOSABI_FREEBSD) != 56) return false;
    if (computeRoomCapacity(FileExtent{ offset: MAX_TABLE_END_OFFSET - PHDR_SIZE, size: u64(ROOM_SIZE) }, ELFOSABI_FREEBSD) != 1) return false;
    if (computeRoomCapacity(FileExtent{ offset: MAX_TABLE_END_OFFSET + 8, size: u64(ROOM_SIZE) }, ELFOSABI_FREEBSD) != 0) return false;
    if (computeRoomCapacity(FileExtent{ offset: 0x2f8, size: 73 * PHDR_SIZE }, 0) != 73) return false;
    if (computeRoomCapacity(FileExtent{ offset: 0x2f8, size: 2 * MAX_TABLE_SIZE }, 0) != 73) return false;
    return true;
}

fn verifyInsertByAddressAndWrite(): bool {
    let elf_buf = toyElf(.X86_64, true);
    const ehdr = readHeader(elf_buf.slice()) catch return false;
    let table = ProgramHeaderTable.read(elf_buf.slice(), ehdr) catch return false;
    if (table.capacity() != ROOM_CAPACITY) return false;
    table.write(elf_buf.sliceMut()) catch return false;
    const after = readHeader(elf_buf.slice()) catch return false;
    if (after.e_phoff != ROOM_OFFSET || u64(after.e_phnum) != TOY_SEGMENT_COUNT) return false;
    const tsize = TOY_SEGMENT_COUNT * PHDR_SIZE;
    if (!isZeroAt(elf_buf.slice(), EHDR_SIZE, tsize)) return false;

    let reserved = Elf64_Phdr.zeroed();
    reserved.p_type = PT_BUN_RESERVED;
    reserved.p_vaddr = std.math.maxInt(u64);
    table.insertByAddress(reserved);
    if (table.headers.slice()[DATA_INDEX + 1].p_type != PT_BUN_RESERVED) return false;

    table.headers.resize(ROOM_CAPACITY + 1, Elf64_Phdr.zeroed());
    table.write(elf_buf.sliceMut()) catch |e| {
        return e == error.HeaderRoomExhausted;
    };
    return false;
}

pub fn verifyAll(): bool {
    return verifyMalformedHeadersAreErrors() &&
        verifyOtherFilesAreNotRecognized() &&
        verifyRoomCapacityOnFreebsdAndLinux() &&
        verifyInsertByAddressAndWrite();
}
