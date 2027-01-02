// Source: bun-v1.5.0 src/exe_format/elf_ranges.rs | Eco: standalone
//! ELF64 virtual/file range analysis, program header room management, and
//! executable range compaction for `bun build --compile` trimming.

import bun from "bun";
import elf from "./elf.cp";
import cut_model from "./cut_model.cp";

const Elf64_Ehdr = elf.Elf64_Ehdr;
const Elf64_Phdr = elf.Elf64_Phdr;
const Elf64_Shdr = elf.Elf64_Shdr;
const AddressRange = cut_model.AddressRange;
const CutCapacity = cut_model.CutCapacity;
const CutModel = cut_model.CutModel;
const EndSavings = cut_model.EndSavings;
const ExecutableFormat = cut_model.ExecutableFormat;
const NoCutReason = cut_model.NoCutReason;
const OwnedList = cut_model.OwnedList;
const SlotCosts = cut_model.SlotCosts;

pub const PT_BUN_RESERVED: u32 = 0x6fb0_0001;
pub const PT_BUN_PAYLOAD: u32 = 0x6fb0_0002;
pub const PAYLOAD_SEGMENT_COUNT: usize = 4;

const SECTION_HEADER_SIZE: usize = @sizeOf(Elf64_Shdr);
const PROGRAM_HEADER_SIZE: usize = @sizeOf(Elf64_Phdr);
const SECTION_TABLE_ALIGNMENT: u64 = 8;
const PROGRAM_HEADER_ALIGNMENT: u64 = 8;
const UNREADABLE_FILE_ALIGNMENT: u64 = 0x1000;
const PROGRAM_HEADERS_FOR_A_CUT: usize = 1;
const PN_XNUM: u16 = 0xffff;
const EI_OSABI: usize = 7;
const ELFOSABI_FREEBSD: u8 = 9;
const MAX_TABLE_END_OFFSET: u64 = 4096;
const MAX_TABLE_SIZE: u64 = 4096;
const NT_BUN_PROGRAM_HEADER_ROOM: u32 = 1;
const ROOM_NOTE_NAME = "Bun\x00";

pub err ImageErr {
    UnrecognizedExecutable, MalformedHeaders, CutsNotSorted, CutNotAligned,
    TooManyCuts, CutNotFileBacked, CutInWritableSegment, CutHoldsHeaders,
    SectionCannotBeSplit, UnknownLoadCommand, UnsupportedFixups, HeaderRoomExhausted,
}

pub enum Architecture: u8 { X86_64 = 0, Aarch64 = 1 }
pub struct MappedSpan { addresses: AddressRange, file_offset: u64 }
pub struct FileRange { start: u64, end: u64 }
pub struct ByteExtent { start: usize, end: usize }
struct CuttableEntry { range: AddressRange, saved_start: usize, saved_end: usize }
struct FileExtent { offset: u64, size: u64 }
struct TableLocation { file_offset: u64, capacity: usize, address: u64? }
struct FreeSlotsResult { slots: usize = 0, reason: NoCutReason? = null }
struct SectionTable { headers: RangeList<Elf64_Shdr>, previous_extent: ByteExtent }
@c struct NoteHeader { name_size: u32 = 0, descriptor_size: u32 = 0, note_type: u32 = 0 }

/// Owned RAII growable list isolating allocator operations in `unsafe {}` and `~init()`.
pub struct RangeList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): RangeList<T> { return RangeList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn initCapacity(cap: usize): RangeList<T> {
        let list = RangeList<T>.init();
        if (cap > 0) list.reserve(cap);
        return list;
    }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
        unsafe {
            const mem = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, new_cap))
                else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, item: T) {
        _.reserve(_.len_val + 1);
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        _.reserve(_.len_val + items.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + items.len], items); }
        _.len_val += items.len;
    }
    fn insert(*_, index: usize, item: T) {
        _.reserve(_.len_val + 1);
        let i: usize = _.len_val;
        while (i > index) { unsafe { _.ptr[i] = _.ptr[i - 1]; } i -= 1; }
        unsafe { _.ptr[index] = item; }
        _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Owned resizable executable image buffer matching Rust's `dyn ImageBytes`.
pub struct ImageBuf {
    inner: elf.ElfByteBuf,

    static fn fromSlice(src: []const u8): ImageBuf { return ImageBuf{ inner: elf.ElfByteBuf.fromSlice(src) }; }
    fn len(): usize { return _.inner.len(); }
    fn slice(): []const u8 { return _.inner.slice(); }
    fn sliceMut(*_): []u8 { return _.inner.sliceMut(); }
    fn truncate(*_, new_len: usize) { if (new_len < _.inner.len()) _.inner.resizeZeroed(new_len); }
    fn grow(*_, new_len: usize) { if (new_len > _.inner.len()) _.inner.resizeZeroed(new_len); }
    fn moveDown(*_, src_start: usize, src_end: usize, dst_start: usize) {
        if (src_start >= src_end || dst_start == src_start) return;
        let data = _.inner.sliceMut();
        std.mem.copyForwards(u8, data[dst_start..dst_start + (src_end - src_start)], data[src_start..src_end]);
    }
}

// --- AddressRange & RemovedFileRanges helpers ---

pub fn addressRangeFromSize(start: u64, size: u64): AddressRange!ImageErr {
    const res = @addWithOverflow(start, size);
    if (res[1] != 0) return error.MalformedHeaders;
    return AddressRange{ start: start, end: res[0] };
}

pub fn mergeRanges(move ranges: RangeList<AddressRange>): RangeList<AddressRange> {
    let filtered = RangeList<AddressRange>.initCapacity(ranges.len());
    for (r of ranges.slice()) { if (!r.isEmpty()) filtered.push(r); }
    let items = filtered.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].start > key.start) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
    let merged = RangeList<AddressRange>.initCapacity(items.len);
    for (r of items) {
        const n = merged.len();
        if (n > 0) {
            let m = merged.sliceMut();
            if (r.start <= m[n - 1].end) {
                if (r.end > m[n - 1].end) m[n - 1].end = r.end;
                continue;
            }
        }
        merged.push(r);
    }
    return merged;
}

pub fn subtractCuts(range: AddressRange, cuts: []const AddressRange): RangeList<AddressRange> {
    let parts = RangeList<AddressRange>.init();
    let start = range.start;
    let lo: usize = 0;
    let hi: usize = cuts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (cuts[mid].end <= range.start) lo = mid + 1 else hi = mid;
    }
    let idx: usize = lo;
    while (idx < cuts.len) : (idx += 1) {
        const cut = cuts[idx];
        if (cut.start >= range.end) break;
        if (start < cut.start) parts.push(AddressRange{ start: start, end: cut.start });
        start = cut.end;
    }
    if (start < range.end) parts.push(AddressRange{ start: start, end: range.end });
    return parts;
}

pub struct RemovedFileRanges {
    ranges: RangeList<FileRange>,
    removed_before: RangeList<u64>,

    static fn init(move ranges: RangeList<FileRange>): RemovedFileRanges!ImageErr {
        let removed_before = RangeList<u64>.initCapacity(ranges.len() + 1);
        let removed: u64 = 0;
        let prev_end: u64 = 0;
        for (r of ranges.slice()) {
            if (r.start < prev_end || r.start >= r.end) return error.MalformedHeaders;
            removed_before.push(removed);
            removed += r.end - r.start;
            prev_end = r.end;
        }
        removed_before.push(removed);
        return RemovedFileRanges{ ranges: move ranges, removed_before: move removed_before };
    }
    fn firstRangeEndingAfter(offset: u64): usize {
        const rs = _.ranges.slice();
        let lo: usize = 0;
        let hi: usize = rs.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (rs[mid].end <= offset) lo = mid + 1 else hi = mid;
        }
        return lo;
    }
    fn movedFloor(offset: u64): u64 {
        const idx = _.firstRangeEndingAfter(offset);
        const rs = _.ranges.slice();
        const retained = if (idx < rs.len) @min(offset, rs[idx].start) else offset;
        return retained - _.removed_before.slice()[idx];
    }
    fn intersects(start: u64, end: u64): bool {
        const idx = _.firstRangeEndingAfter(start);
        const rs = _.ranges.slice();
        return idx < rs.len && start < end && rs[idx].start < end;
    }
    fn compact(bytes: *ImageBuf) {
        const rs = _.ranges.slice();
        if (rs.len == 0) return;
        const total_len = bytes.len();
        let write_offset: usize = @intCast(@min(rs[0].start, @as(u64, total_len)));
        let i: usize = 0;
        while (i < rs.len) : (i += 1) {
            const r_start: usize = @intCast(@min(rs[i].end, @as(u64, total_len)));
            const r_end: usize = if (i + 1 < rs.len) @intCast(@min(rs[i + 1].start, @as(u64, total_len))) else total_len;
            if (r_end > r_start) {
                bytes.moveDown(r_start, r_end, write_offset);
                write_offset += r_end - r_start;
            }
        }
        bytes.truncate(write_offset);
    }
}

// --- ProgramHeaderTable (from elf_program_headers.rs) ---

pub fn bytesAt(bytes: []const u8, offset: u64, size: u64): ([]const u8)? {
    if (offset > @as(u64, bytes.len) || size > @as(u64, bytes.len) - offset) return null;
    const off: usize = @intCast(offset);
    return bytes[off..off + @as(usize, @intCast(size))];
}

fn bytesAtMut(bytes: []u8, offset: u64, size: u64): ([]u8)? {
    if (offset > @as(u64, bytes.len) || size > @as(u64, bytes.len) - offset) return null;
    const off: usize = @intCast(offset);
    return bytes[off..off + @as(usize, @intCast(size))];
}

fn tableSize(header_count: usize): u64 { return @as(u64, header_count) * @as(u64, PROGRAM_HEADER_SIZE); }

fn headerTableInFile(offset: u64, count: u16, entry_size: u16, expected: usize, file_size: usize): bool {
    if (count != 0 && @as(usize, entry_size) != expected) return false;
    const end_res = @addWithOverflow(offset, @as(u64, count) * @as(u64, expected));
    return end_res[1] == 0 && end_res[0] <= @as(u64, file_size);
}

pub fn readHeader(elf_bytes: []const u8): Elf64_Ehdr!ImageErr {
    elf.validateElf64Le(elf_bytes) catch return error.UnrecognizedExecutable;
    const ehdr = elf.readEhdr(elf_bytes);
    const uses_extended = ehdr.e_phnum == PN_XNUM || @as(usize, ehdr.e_shnum) >= elf.SHN_LORESERVE ||
        (ehdr.e_shnum == 0 && ehdr.e_shoff != 0);
    if (uses_extended ||
        !headerTableInFile(ehdr.e_phoff, ehdr.e_phnum, ehdr.e_phentsize, PROGRAM_HEADER_SIZE, elf_bytes.len) ||
        !headerTableInFile(ehdr.e_shoff, ehdr.e_shnum, ehdr.e_shentsize, SECTION_HEADER_SIZE, elf_bytes.len))
    {
        return error.MalformedHeaders;
    }
    return ehdr;
}

fn findNoteDescriptor(notes: []const u8, alignment: usize, name: []const u8, note_type: u32): ByteExtent? {
    let note_start: usize = 0;
    const hdr_sz: usize = @sizeOf(NoteHeader);
    while (note_start + hdr_sz <= notes.len) {
        const hdr = elf.readStruct(NoteHeader, notes[note_start..note_start + hdr_sz]);
        const name_start = note_start + hdr_sz;
        const name_end_res = @addWithOverflow(name_start, @as(usize, hdr.name_size));
        if (name_end_res[1] != 0 || name_end_res[0] > notes.len) return null;
        const desc_start: usize = @intCast(elf.alignUp(@as(u64, name_end_res[0]), @as(u64, alignment)));
        const desc_end_res = @addWithOverflow(desc_start, @as(usize, hdr.descriptor_size));
        if (desc_end_res[1] != 0 || desc_end_res[0] > notes.len) return null;
        if (hdr.note_type == note_type && std.mem.eql(u8, notes[name_start..name_end_res[0]], name)) {
            return ByteExtent{ start: desc_start, end: desc_end_res[0] };
        }
        note_start = @intCast(elf.alignUp(@as(u64, desc_end_res[0]), @as(u64, alignment)));
    }
    return null;
}

fn findTableAddress(headers: []const Elf64_Phdr, tbl: FileExtent): u64? {
    const end_res = @addWithOverflow(tbl.offset, tbl.size);
    if (end_res[1] != 0) return null;
    for (load of headers) {
        if (load.p_type == elf.PT_LOAD && load.p_offset == 0 && end_res[0] <= load.p_filesz) {
            const addr_res = @addWithOverflow(load.p_vaddr, tbl.offset);
            if (addr_res[1] == 0) return addr_res[0];
        }
    }
    return null;
}

fn findRoom(elf_bytes: []const u8, headers: []const Elf64_Phdr): TableLocation? {
    for (seg of headers) {
        if (seg.p_type != elf.PT_NOTE) continue;
        const notes = bytesAt(elf_bytes, seg.p_offset, seg.p_filesz) ?? continue;
        const desc = findNoteDescriptor(notes, if (seg.p_align == 8) 8 else 4, ROOM_NOTE_NAME, NT_BUN_PROGRAM_HEADER_ROOM) ?? continue;
        const room = FileExtent{ offset: seg.p_offset + @as(u64, desc.start), size: @as(u64, desc.end - desc.start) };
        if (room.offset % PROGRAM_HEADER_ALIGNMENT != 0 || EI_OSABI >= elf_bytes.len) return null;
        const address = findTableAddress(headers, room) ?? return null;
        const max_size: u64 = if (elf_bytes[EI_OSABI] == ELFOSABI_FREEBSD) MAX_TABLE_END_OFFSET -| room.offset else MAX_TABLE_SIZE;
        return TableLocation{
            file_offset: room.offset,
            capacity: @intCast(@min(room.size, max_size) / @as(u64, PROGRAM_HEADER_SIZE)),
            address: address,
        };
    }
    return null;
}

pub struct ProgramHeaderTable {
    headers: RangeList<Elf64_Phdr>,
    cap_slots: usize,
    file_offset: u64,
    address: u64?,
    previous_file_offset: u64,
    previous_count: usize,

    static fn read(elf_bytes: []const u8, ehdr: Elf64_Ehdr): ProgramHeaderTable!ImageErr {
        const count: usize = @as(usize, ehdr.e_phnum);
        const current = FileExtent{ offset: ehdr.e_phoff, size: tableSize(count) };
        const raw = bytesAt(elf_bytes, current.offset, current.size) ?? return error.MalformedHeaders;
        let headers = RangeList<Elf64_Phdr>.initCapacity(count);
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const off = i * PROGRAM_HEADER_SIZE;
            headers.push(elf.readStruct(Elf64_Phdr, raw[off..off + PROGRAM_HEADER_SIZE]));
        }
        let loc = TableLocation{ file_offset: current.offset, capacity: count, address: findTableAddress(headers.slice(), current) };
        if (room := findRoom(elf_bytes, headers.slice())) { if (room.capacity >= count) loc = room; }
        return ProgramHeaderTable{
            headers: move headers, cap_slots: loc.capacity, file_offset: loc.file_offset,
            address: loc.address, previous_file_offset: current.offset, previous_count: count,
        };
    }
    fn capacity(): usize { return _.cap_slots; }
    fn endFileOffset(): u64 { return _.file_offset + tableSize(_.cap_slots); }
    fn insertByAddress(*_, header: Elf64_Phdr) {
        const hs = _.headers.slice();
        let next_by_addr: usize? = null;
        let last_load: usize? = null;
        let i: usize = 0;
        while (i < hs.len) : (i += 1) {
            if (next_by_addr == null && (hs[i].p_type == elf.PT_LOAD || hs[i].p_type == PT_BUN_RESERVED) && hs[i].p_vaddr > header.p_vaddr) {
                next_by_addr = i;
            }
            if (hs[i].p_type == elf.PT_LOAD) last_load = i + 1;
        }
        _.headers.insert(next_by_addr ?? last_load ?? hs.len, header);
    }
    fn resolveTableSegment(header: Elf64_Phdr): Elf64_Phdr {
        if (header.p_type != elf.PT_PHDR) return header;
        const size = tableSize(_.headers.len());
        let out = header;
        out.p_offset = _.file_offset;
        if (addr := _.address) { out.p_vaddr = addr; out.p_paddr = addr; }
        out.p_filesz = size;
        out.p_memsz = size;
        return out;
    }
    fn write(elf_bytes: []u8): void!ImageErr {
        if (_.headers.len() > _.cap_slots || _.headers.len() > std.math.maxInt(u16)) return error.HeaderRoomExhausted;
        if (elf_bytes.len < @sizeOf(Elf64_Ehdr)) return error.MalformedHeaders;
        let ehdr = elf.readEhdr(elf_bytes);
        ehdr.e_phoff = _.file_offset;
        ehdr.e_phnum = @intCast(_.headers.len());
        let prev = bytesAtMut(elf_bytes, _.previous_file_offset, tableSize(_.previous_count)) ?? return error.MalformedHeaders;
        @memset(prev, 0);
        let tbl = bytesAtMut(elf_bytes, _.file_offset, tableSize(_.cap_slots)) ?? return error.MalformedHeaders;
        @memset(tbl, 0);
        let i: usize = 0;
        for (h of _.headers.slice()) {
            const off = i * PROGRAM_HEADER_SIZE;
            elf.writeStruct(Elf64_Phdr, tbl[off..off + PROGRAM_HEADER_SIZE], _.resolveTableSegment(h));
            i += 1;
        }
        elf.writeStruct(Elf64_Ehdr, elf_bytes, ehdr);
    }
}

// --- Public elf_ranges API ---

pub fn architecture(ehdr: Elf64_Ehdr): Architecture!ImageErr {
    return switch (ehdr.e_machine) {
        elf.EM_X86_64 => .X86_64,
        elf.EM_AARCH64 => .Aarch64,
        else => error.UnrecognizedExecutable,
    };
}

pub fn mappedSpans(elf_bytes: []const u8): RangeList<MappedSpan>!ImageErr {
    const ehdr = readHeader(elf_bytes)?;
    const table = ProgramHeaderTable.read(elf_bytes, ehdr)?;
    let spans = RangeList<MappedSpan>.init();
    for (h of table.headers.slice()) {
        if (h.p_type == elf.PT_LOAD && h.p_filesz > 0) {
            spans.push(MappedSpan{ addresses: addressRangeFromSize(h.p_vaddr, h.p_filesz)?, file_offset: h.p_offset });
        }
    }
    return spans;
}

pub fn cutModel(elf_bytes: []const u8): CutModel {
    const format = ExecutableFormat.Elf;
    const ehdr = readHeader(elf_bytes) catch return CutModel.withoutCuts(format, UNREADABLE_FILE_ALIGNMENT, .HeadersUnreadable);
    const alignment = elf.ElfFile.pageSize(ehdr);
    const table = ProgramHeaderTable.read(elf_bytes, ehdr) catch return CutModel.withoutCuts(format, alignment, .HeadersUnreadable);
    const free_res = countFreeSlots(ehdr, table, alignment);
    if (reason := free_res.reason) return CutModel.withoutCuts(format, alignment, reason);
    const spans = findCuttableSpans(elf_bytes, ehdr, table) catch return CutModel.withoutCuts(format, alignment, .HeadersUnreadable);

    let cuttable = OwnedList<AddressRange>.init();
    let saved_in_span = OwnedList<usize>.init();
    let saved_at_ends = OwnedList<EndSavings>.init();
    for (entry of spans.slice()) {
        cuttable.append(entry.range);
        saved_in_span.append(0);
        saved_at_ends.append(EndSavings{ at_start: entry.saved_start, at_end: entry.saved_end });
    }
    return CutModel{
        format: format, alignment: alignment,
        capacity: CutCapacity{ Cuts: free_res.slots },
        cuttable_spans: move cuttable,
        spans_cut_only_at_end: OwnedList<AddressRange>.init(),
        slot_costs: SlotCosts{
            free_slots: free_res.slots, slots_for_a_cut: PROGRAM_HEADERS_FOR_A_CUT,
            saved_in_span: move saved_in_span, saved_at_ends: move saved_at_ends,
        },
    };
}

pub fn removeRanges(elf_buf: *ImageBuf, cuts: []const AddressRange): void!ImageErr {
    if (cuts.len == 0) return;
    const ehdr = readHeader(elf_buf.slice())?;
    let table = ProgramHeaderTable.read(elf_buf.slice(), ehdr)?;
    const file_ranges = findRemovedFileRanges(table, cuts, @as(u64, elf_buf.len()))?;
    const removal = Removal{ cuts: cuts, file_ranges: move file_ranges, alignment: elf.ElfFile.pageSize(ehdr) };
    const image_end = findImageEnd(table.headers.slice())?;
    table.headers = removal.updateProgramHeaders(table.headers.slice())?;
    const reserved_count = countHeadersToReserve(table.headers.slice());
    if (table.headers.len() + reserved_count > table.capacity()) return error.HeaderRoomExhausted;
    let i: usize = 0;
    while (i < reserved_count) : (i += 1) {
        table.insertByAddress(createReservedHeader(image_end, removal.alignment)?);
    }
    const section_table = removal.planSectionTable(elf_buf.slice(), ehdr)?;
    table.write(elf_buf.sliceMut())?;
    removal.file_ranges.compact(elf_buf);
    writeSectionTable(elf_buf, section_table);
}

pub fn reservePayloadSegments(elf_bytes: []u8): bool!ImageErr {
    const ehdr = readHeader(elf_bytes)?;
    let table = ProgramHeaderTable.read(elf_bytes, ehdr)?;
    for (h of table.headers.slice()) {
        if (h.p_type == PT_BUN_RESERVED || h.p_type == PT_BUN_PAYLOAD) return true;
    }
    let kept = RangeList<Elf64_Phdr>.initCapacity(table.headers.len());
    for (h of table.headers.slice()) { if (h.p_type != elf.PT_NULL) kept.push(h); }
    table.headers = move kept;
    const free_headers = table.capacity() -| table.headers.len();
    if (free_headers == 0) return false;
    const image_end = findImageEnd(table.headers.slice())?;
    const alignment = elf.ElfFile.pageSize(ehdr);
    const to_insert = @min(PAYLOAD_SEGMENT_COUNT, free_headers);
    let i: usize = 0;
    while (i < to_insert) : (i += 1) { table.insertByAddress(createReservedHeader(image_end, alignment)?); }
    table.write(elf_bytes)?;
    return true;
}

// --- Internal helpers ---

fn computeFileOffset(base_offset: u64, base_address: u64, address: u64): u64!ImageErr {
    if (address < base_address) return error.MalformedHeaders;
    const res = @addWithOverflow(base_offset, address - base_address);
    if (res[1] != 0) return error.MalformedHeaders;
    return res[0];
}

fn isCongruent(load: Elf64_Phdr, alignment: u64): bool {
    return alignment == 0 || (load.p_vaddr % alignment) == (load.p_offset % alignment);
}

fn computeHeadersEnd(table: ProgramHeaderTable): u64 {
    return @max(table.endFileOffset(), @as(u64, @sizeOf(Elf64_Ehdr)));
}

fn findPayloadHeadersStart(headers: []const Elf64_Phdr): usize? {
    let i: usize = 0;
    while (i < headers.len) : (i += 1) { if (headers[i].p_type == PT_BUN_PAYLOAD) return i; }
    return null;
}

fn isHeaderInUse(headers: []const Elf64_Phdr, index: usize, payload_start: usize?): bool {
    const h = headers[index];
    if (h.p_type == PT_BUN_RESERVED) return false;
    if (h.p_type == elf.PT_NULL) {
        if (start := payload_start) return index >= start && index < start + PAYLOAD_SEGMENT_COUNT;
        return false;
    }
    return true;
}

fn countHeadersToReserve(headers: []const Elf64_Phdr): usize {
    return if (findPayloadHeadersStart(headers) != null) 0 else PAYLOAD_SEGMENT_COUNT;
}

fn countFreeSlots(ehdr: Elf64_Ehdr, table: ProgramHeaderTable, alignment: u64): FreeSlotsResult {
    if (ehdr.e_shnum == 0) return FreeSlotsResult{ reason: .SectionHeadersMissing };
    const hs = table.headers.slice();
    for (h of hs) {
        if (h.p_type == elf.PT_LOAD && !isCongruent(h, alignment)) return FreeSlotsResult{ reason: .SegmentsNotCongruent };
    }
    const payload_start = findPayloadHeadersStart(hs);
    let used: usize = 0;
    let i: usize = 0;
    while (i < hs.len) : (i += 1) { if (isHeaderInUse(hs, i, payload_start)) used += 1; }
    const needed = used + countHeadersToReserve(hs);
    if (table.capacity() < needed) return FreeSlotsResult{ reason: .HeaderRoomExhausted };
    return FreeSlotsResult{ slots: table.capacity() - needed, reason: null };
}

fn readSectionHeaders(elf_bytes: []const u8, ehdr: Elf64_Ehdr): RangeList<Elf64_Shdr>!ImageErr {
    const raw = bytesAt(elf_bytes, ehdr.e_shoff, @as(u64, ehdr.e_shnum) * @as(u64, SECTION_HEADER_SIZE)) ?? return error.MalformedHeaders;
    let out = RangeList<Elf64_Shdr>.initCapacity(@as(usize, ehdr.e_shnum));
    let i: usize = 0;
    while (i < ehdr.e_shnum) : (i += 1) {
        const off = i * SECTION_HEADER_SIZE;
        out.push(elf.readStruct(Elf64_Shdr, raw[off..off + SECTION_HEADER_SIZE]));
    }
    return out;
}

fn findRequiredRanges(elf_bytes: []const u8, ehdr: Elf64_Ehdr, table: ProgramHeaderTable): RangeList<AddressRange>!ImageErr {
    const headers_end = computeHeadersEnd(table);
    let required = RangeList<AddressRange>.init();
    for (h of table.headers.slice()) {
        if (h.p_type == elf.PT_NULL || h.p_type == PT_BUN_RESERVED || h.p_type == elf.PT_PHDR) continue;
        const size: u64 = if (h.p_type == elf.PT_LOAD) headers_end -| h.p_offset else h.p_filesz;
        required.push(addressRangeFromSize(h.p_vaddr, size)?);
    }
    const sections = readSectionHeaders(elf_bytes, ehdr)?;
    for (sec of sections.slice()) {
        if ((sec.sh_flags & elf.SHF_ALLOC) != 0 && sec.sh_type != elf.SHT_NOBITS && sec.sh_size > 0 && sec.sh_type != elf.SHT_PROGBITS) {
            required.push(addressRangeFromSize(sec.sh_addr, sec.sh_size)?);
        }
    }
    return mergeRanges(move required);
}

fn findCuttableSpans(elf_bytes: []const u8, ehdr: Elf64_Ehdr, table: ProgramHeaderTable): RangeList<CuttableEntry>!ImageErr {
    const required = findRequiredRanges(elf_bytes, ehdr, table)?;
    let spans = RangeList<CuttableEntry>.init();
    for (load of table.headers.slice()) {
        if (load.p_type != elf.PT_LOAD || load.p_filesz == 0 || (load.p_flags & elf.PF_W) != 0) continue;
        const addresses = addressRangeFromSize(load.p_vaddr, load.p_filesz)?;
        const mapped_range = addressRangeFromSize(load.p_vaddr, load.p_memsz)?;
        const mapped_end = mapped_range.end;
        const pieces = subtractCuts(addresses, required.slice());
        for (span of pieces.slice()) {
            spans.push(CuttableEntry{
                range: span,
                saved_start: if (span.start == addresses.start) 1 else 0,
                saved_end: if (span.end == mapped_end) 1 else 0,
            });
        }
    }
    return spans;
}

fn findImageEnd(headers: []const Elf64_Phdr): u64!ImageErr {
    let image_end: u64 = 0;
    for (h of headers) {
        if (h.p_type == elf.PT_LOAD || h.p_type == PT_BUN_RESERVED) {
            const addresses = addressRangeFromSize(h.p_vaddr, h.p_memsz)?;
            if (addresses.end > image_end) image_end = addresses.end;
        }
    }
    return image_end;
}

fn createReservedHeader(image_end: u64, alignment: u64): Elf64_Phdr!ImageErr {
    if (alignment == 0) return error.MalformedHeaders;
    let address = image_end;
    const rem = image_end % alignment;
    if (rem != 0) {
        const res = @addWithOverflow(image_end, alignment - rem);
        if (res[1] != 0) return error.MalformedHeaders;
        address = res[0];
    }
    let h = Elf64_Phdr.zeroed();
    h.p_type = PT_BUN_RESERVED;
    h.p_vaddr = address;
    h.p_paddr = address;
    h.p_align = alignment;
    return h;
}

fn findFileRange(headers: []const Elf64_Phdr, cut: AddressRange): FileRange!ImageErr {
    for (load of headers) {
        if (load.p_type != elf.PT_LOAD) continue;
        if (!(addressRangeFromSize(load.p_vaddr, load.p_filesz)?).contains(cut)) continue;
        if ((load.p_flags & elf.PF_W) != 0) return error.CutInWritableSegment;
        return FileRange{
            start: computeFileOffset(load.p_offset, load.p_vaddr, cut.start)?,
            end: computeFileOffset(load.p_offset, load.p_vaddr, cut.end)?,
        };
    }
    return error.CutNotFileBacked;
}

fn findRemovedFileRanges(table: ProgramHeaderTable, cuts: []const AddressRange, file_size: u64): RemovedFileRanges!ImageErr {
    const headers_end = computeHeadersEnd(table);
    let ranges = RangeList<FileRange>.initCapacity(cuts.len);
    for (cut of cuts) {
        const fr = findFileRange(table.headers.slice(), cut)?;
        if (fr.end > file_size) return error.MalformedHeaders;
        if (fr.start < headers_end) return error.CutHoldsHeaders;
        ranges.push(fr);
    }
    return RemovedFileRanges.init(move ranges);
}

fn writeSectionTable(elf_buf: *ImageBuf, table: SectionTable) {
    const prev = table.previous_extent;
    if (prev.end == elf_buf.len()) {
        elf_buf.truncate(prev.start);
    } else if (prev.start < prev.end && prev.end <= elf_buf.len()) {
        @memset(elf_buf.sliceMut()[prev.start..prev.end], 0);
    }
    const offset: usize = @intCast(elf.alignUp(@as(u64, elf_buf.len()), SECTION_TABLE_ALIGNMENT));
    elf_buf.grow(offset + table.headers.len() * SECTION_HEADER_SIZE);
    let data = elf_buf.sliceMut();
    let i: usize = 0;
    for (sh of table.headers.slice()) {
        const at = offset + i * SECTION_HEADER_SIZE;
        elf.writeStruct(Elf64_Shdr, data[at..at + SECTION_HEADER_SIZE], sh);
        i += 1;
    }
    let ehdr = elf.readEhdr(data);
    ehdr.e_shoff = @as(u64, offset);
    ehdr.e_shnum = @intCast(table.headers.len());
    elf.writeStruct(Elf64_Ehdr, data, ehdr);
}

struct Removal {
    cuts: []const AddressRange,
    file_ranges: RemovedFileRanges,
    alignment: u64,

    fn computeMovedOffset(offset: u64, size: u64): u64!ImageErr {
        if (_.file_ranges.intersects(offset, offset +| size)) return error.MalformedHeaders;
        return _.file_ranges.movedFloor(offset);
    }
    fn updateProgramHeaders(headers: []const Elf64_Phdr): RangeList<Elf64_Phdr>!ImageErr {
        let updated = RangeList<Elf64_Phdr>.initCapacity(headers.len + _.cuts.len + PAYLOAD_SEGMENT_COUNT);
        const payload_start = findPayloadHeadersStart(headers);
        let i: usize = 0;
        while (i < headers.len) : (i += 1) {
            if (!isHeaderInUse(headers, i, payload_start)) continue;
            const h = headers[i];
            if (h.p_type == elf.PT_LOAD) {
                const split = _.splitLoadSegment(h)?;
                updated.appendSlice(split.slice());
            } else if (h.p_type == elf.PT_NULL || h.p_type == elf.PT_PHDR) {
                updated.push(h);
            } else {
                let moved_h = h;
                moved_h.p_offset = _.computeMovedOffset(h.p_offset, h.p_filesz) catch return error.CutHoldsHeaders;
                updated.push(moved_h);
            }
        }
        return updated;
    }
    fn splitLoadSegment(load: Elf64_Phdr): RangeList<Elf64_Phdr>!ImageErr {
        const addresses = addressRangeFromSize(load.p_vaddr, load.p_memsz)?;
        const file_backed_range = addressRangeFromSize(load.p_vaddr, load.p_filesz)?;
        const file_backed_end = file_backed_range.end;
        const pieces = subtractCuts(addresses, _.cuts);
        let out = RangeList<Elf64_Phdr>.initCapacity(pieces.len());
        for (piece of pieces.slice()) {
            const offset = computeFileOffset(load.p_offset, load.p_vaddr, piece.start)?;
            const p_filesz = @min(piece.end, file_backed_end) -| piece.start;
            let header = load;
            header.p_offset = _.computeMovedOffset(offset, p_filesz)?;
            header.p_vaddr = piece.start;
            header.p_paddr = load.p_paddr +% (piece.start - load.p_vaddr);
            header.p_filesz = p_filesz;
            header.p_memsz = piece.len();
            if (!isCongruent(header, header.p_align)) header.p_align = _.alignment;
            out.push(header);
        }
        return out;
    }
    fn planSectionTable(elf_bytes: []const u8, ehdr: Elf64_Ehdr): SectionTable!ImageErr {
        if (ehdr.e_shnum == 0) return error.SectionCannotBeSplit;
        const sections = readSectionHeaders(elf_bytes, ehdr)?;
        const size = sections.len() * SECTION_HEADER_SIZE;
        const start: usize = @intCast(_.computeMovedOffset(ehdr.e_shoff, @as(u64, size))?);
        return SectionTable{
            headers: _.updateSectionHeaders(sections.slice())?,
            previous_extent: ByteExtent{ start: start, end: start + size },
        };
    }
    fn updateSectionHeaders(sections: []const Elf64_Shdr): RangeList<Elf64_Shdr>!ImageErr {
        let updated = RangeList<Elf64_Shdr>.initCapacity(sections.len + _.cuts.len);
        let later_pieces = RangeList<Elf64_Shdr>.init();
        for (sec of sections) {
            const has_file_bytes = sec.sh_type != elf.SHT_NOBITS && sec.sh_size > 0;
            if (sec.sh_type == elf.SHT_NULL) {
                updated.push(sec);
            } else if (has_file_bytes && (sec.sh_flags & elf.SHF_ALLOC) != 0) {
                const pieces = _.splitAllocatedSection(sec)?;
                const ps = pieces.slice();
                if (ps.len == 0) updated.push(Elf64_Shdr.zeroed()) else {
                    updated.push(ps[0]);
                    if (ps.len > 1) later_pieces.appendSlice(ps[1..]);
                }
            } else {
                let moved_sec = sec;
                moved_sec.sh_offset = _.computeMovedOffset(sec.sh_offset, if (has_file_bytes) sec.sh_size else 0)?;
                updated.push(moved_sec);
            }
        }
        updated.appendSlice(later_pieces.slice());
        if (updated.len() >= elf.SHN_LORESERVE) return error.HeaderRoomExhausted;
        return updated;
    }
    fn splitAllocatedSection(section: Elf64_Shdr): RangeList<Elf64_Shdr>!ImageErr {
        const addresses = addressRangeFromSize(section.sh_addr, section.sh_size)?;
        const pieces = subtractCuts(addresses, _.cuts);
        const ps = pieces.slice();
        const unchanged = ps.len == 1 && ps[0].start == addresses.start && ps[0].end == addresses.end;
        if (!unchanged && section.sh_type != elf.SHT_PROGBITS) return error.SectionCannotBeSplit;
        let out = RangeList<Elf64_Shdr>.initCapacity(ps.len);
        for (piece of ps) {
            const offset = computeFileOffset(section.sh_offset, section.sh_addr, piece.start)?;
            let moved_sec = section;
            moved_sec.sh_addr = piece.start;
            moved_sec.sh_offset = _.computeMovedOffset(offset, piece.len())?;
            moved_sec.sh_size = piece.len();
            out.push(moved_sec);
        }
        return out;
    }
}
