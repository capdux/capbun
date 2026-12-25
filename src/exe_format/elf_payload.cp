// Source: bun-v1.5.0 src/exe_format/elf_payload.rs | Eco: standalone

import elf from "./elf.cp";
import elf_ph from "./elf_program_headers.cp";
import mapped from "./mapped_file.cp";
import exe_mod from "./mod.cp";

const Elf64_Ehdr = elf.Elf64_Ehdr;
const Elf64_Phdr = elf.Elf64_Phdr;
const Elf64_Shdr = elf.Elf64_Shdr;
const ElfErr = elf.ElfErr;
const BunSectionInfo = elf.BunSectionInfo;
const PF_X = elf.PF_X;
const PF_W = elf.PF_W;
const PF_R = elf.PF_R;
const PT_LOAD = elf.PT_LOAD;
const SHF_ALLOC = elf.SHF_ALLOC;
const SHF_TLS = elf.SHF_TLS;
const SHT_NOBITS = elf.SHT_NOBITS;

const PAYLOAD_SEGMENT_COUNT = elf_ph.PAYLOAD_SEGMENT_COUNT;
const PT_BUN_PAYLOAD = elf_ph.PT_BUN_PAYLOAD;
const PT_NULL = elf_ph.PT_NULL;
const UsizeRange = elf_ph.UsizeRange;

const ReadOnce = mapped.ReadOnce;
const TemplateBytes = mapped.TemplateBytes;
const ByteRangeU64 = exe_mod.ByteRangeU64;

const ET_EXEC: u16 = 2;

// --- Checked arithmetic helpers ---

fn checkedAddU64(a: u64, b: u64): u64? {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return null;
    return res[0];
}

fn checkedSubU64(a: u64, b: u64): u64? {
    if (a < b) return null;
    return a - b;
}

fn checkedNextMultipleOfU64(value: u64, align_val: u64): u64? {
    if (align_val == 0) return null;
    const rem = value % align_val;
    if (rem == 0) return value;
    return checkedAddU64(value, align_val - rem);
}

fn isMultipleOfU64(value: u64, align_val: u64): bool {
    if (align_val == 0) return false;
    return (value % align_val) == 0;
}

fn zeroedPhdr(): Elf64_Phdr {
    return std.mem.zeroes(Elf64_Phdr);
}

fn readShdrAt(data: []const u8, table_offset: u64, index: u16): Elf64_Shdr {
    const shdr_size: usize = @sizeOf(Elf64_Shdr);
    const off: usize = @as(usize, @intCast(table_offset)) + @as(usize, index) * shdr_size;
    return elf.readStruct(Elf64_Shdr, data[off..off + shdr_size]);
}

fn findBunSectionInBytes(data: []const u8, ehdr: Elf64_Ehdr): BunSectionInfo!ElfErr {
    const shdr_size: usize = @sizeOf(Elf64_Shdr);
    const shdr_table_offset = ehdr.e_shoff;
    const shnum = ehdr.e_shnum;
    if (shnum == 0) return error.BunSectionNotFound;

    const table_size = @as(u64, shnum) * @as(u64, shdr_size);
    if (shdr_table_offset > @as(u64, data.len) || table_size > @as(u64, data.len) - shdr_table_offset || ehdr.e_shstrndx >= shnum) {
        return error.InvalidElfFile;
    }

    const shstrtab_shdr = readShdrAt(data, shdr_table_offset, ehdr.e_shstrndx);
    const strtab_offset = shstrtab_shdr.sh_offset;
    const strtab_size = shstrtab_shdr.sh_size;
    if (strtab_offset > @as(u64, data.len) || strtab_size > @as(u64, data.len) - strtab_offset) {
        return error.InvalidElfFile;
    }

    const strtab_off: usize = @intCast(strtab_offset);
    const strtab_len: usize = @intCast(strtab_size);
    const strtab = data[strtab_off..strtab_off + strtab_len];

    let i: u16 = 0;
    while (i < shnum) : (i += 1) {
        const shdr = readShdrAt(data, shdr_table_offset, i);
        const name_off: usize = @as(usize, shdr.sh_name);
        if (name_off < strtab.len) {
            const name = elf.sliceToNul(strtab[name_off..]);
            if (std.mem.eql(u8, name, elf.BUN_PAYLOAD_SECTION)) {
                return BunSectionInfo{
                    file_offset: shdr.sh_offset,
                    vaddr: shdr.sh_addr,
                    size: shdr.sh_size,
                    section_index: i,
                };
            }
        }
    }
    return error.BunSectionNotFound;
}

// --- Public Piece & RAII Lists ---

pub union(enum) Piece {
    Bytes: ReadOnce,
    Zeros: u64,
    Length: [8]u8,

    fn len(): u64 {
        return switch (_) {
            .Bytes bytes => @as(u64, bytes.len()),
            .Zeros count => count,
            .Length length => @as(u64, length.len),
        };
    }
}

pub struct PieceList {
    ptr: ([*]Piece!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): PieceList {
        return PieceList{ ptr: null, len_val: 0, cap: 0 };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const Piece {
        if (_.len_val == 0) return [];
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return [];
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        unsafe {
            const new_mem = std.heap.c_allocator.alloc(Piece, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old_ptr := _.ptr) {
                    @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                    std.heap.c_allocator.free(old_ptr[0.._.cap]);
                }
            }
            _.ptr = new_mem.ptr;
            _.cap = new_cap;
        }
    }

    fn push(*_, move item: Piece) {
        _.reserve(1);
        if (*p := _.ptr) {
            unsafe {
                p[_.len_val] = move item;
            }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    unsafe {
                        // Trigger ReadOnce page release if this piece holds an OfMapping slice.
                        switch (p[i]) {
                            .Bytes b => {
                                let owned = b;
                                * = owned;
                            },
                            .Zeros => {},
                            .Length => {},
                        }
                    }
                }
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap]);
                }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

pub struct ProgramHeaderWrite {
    file_offset: u64,
    header: Elf64_Phdr,
}

pub struct HeaderWriteList {
    ptr: ([*]ProgramHeaderWrite!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): HeaderWriteList {
        return HeaderWriteList{ ptr: null, len_val: 0, cap: 0 };
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const ProgramHeaderWrite {
        if (_.len_val == 0) return [];
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return [];
    }

    fn sliceMut(*_): []ProgramHeaderWrite {
        if (_.len_val == 0) return [];
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return [];
    }

    fn push(*_, item: ProgramHeaderWrite) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const new_mem = std.heap.c_allocator.alloc(ProgramHeaderWrite, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old_ptr := _.ptr) {
                        @memcpy(new_mem[0.._.len_val], old_ptr[0.._.len_val]);
                        std.heap.c_allocator.free(old_ptr[0.._.cap]);
                    }
                }
                _.ptr = new_mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) {
            unsafe {
                p[_.len_val] = item;
            }
            _.len_val += 1;
        }
    }

    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap]);
                }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

struct PhdrBuf {
    ptr: ([*]Elf64_Phdr!)? = null,
    len_val: usize = 0,

    static fn initFromBytes(bytes: []const u8, count: usize): PhdrBuf {
        if (count == 0) return PhdrBuf{ ptr: null, len_val: 0 };
        const phdr_size: usize = @sizeOf(Elf64_Phdr);
        unsafe {
            let mem = std.heap.c_allocator.alloc(Elf64_Phdr, count) catch @panic("OOM");
            let i: usize = 0;
            while (i < count) : (i += 1) {
                mem[i] = elf.readStruct(Elf64_Phdr, bytes[i * phdr_size..(i + 1) * phdr_size]);
            }
            return PhdrBuf{ ptr: mem.ptr, len_val: count };
        }
    }

    fn slice(): []const Elf64_Phdr {
        if (_.len_val == 0) return [];
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return [];
    }

    ~init() {
        if (_.len_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.len_val]);
                }
            }
            _.ptr = null;
            _.len_val = 0;
        }
    }
}

// --- Internal planning types ---

struct HoldsPayloadInfo {
    header_index: usize,
    header_count: usize,
    address: u64,
}

struct UnusedSegmentInfo {
    header_index: usize,
    header_count: usize,
}

union(enum) ReservedSegmentUse {
    Absent,
    HoldsPayload: HoldsPayloadInfo,
    Unused: UnusedSegmentInfo,
}

struct PayloadMapping {
    address: u64,
    file_offset: u64,
    header_index: usize,
    header: Elf64_Phdr,

    /// `code` is relative to the start of the section.
    fn splitAtCode(code: ByteRangeU64): [PAYLOAD_SEGMENT_COUNT]Elf64_Phdr {
        let h0 = _.header;
        h0.p_type = PT_BUN_PAYLOAD;
        h0.p_flags = PF_R;

        return [
            h0,
            _.makePiecePhdr(ByteRangeU64{ start: 0, end: code.start }, PF_R),
            _.makePiecePhdr(code, PF_R | PF_X),
            _.makePiecePhdr(ByteRangeU64{ start: code.end, end: _.header.p_filesz }, PF_R),
        ];
    }

    fn makePiecePhdr(range: ByteRangeU64, p_flags: u32): Elf64_Phdr {
        if (range.isEmpty()) return zeroedPhdr();
        let h = _.header;
        h.p_flags = p_flags;
        h.p_offset = _.header.p_offset + range.start;
        h.p_vaddr = _.header.p_vaddr + range.start;
        h.p_paddr = _.header.p_paddr + range.start;
        h.p_filesz = range.end - range.start;
        h.p_memsz = range.end - range.start;
        return h;
    }
}

struct PayloadPlace {
    replaces_payload: bool,
    mapping: PayloadMapping,
    spare_headers: UsizeRange,
    tail: ByteRangeU64,
}

struct LoadSegments {
    rw_index: usize,
    rw_phdr: Elf64_Phdr,
    max_vaddr_end: u64,
    next_vaddr: u64,

    fn computeAppendedMapping(
        replaced_address: u64?,
        aligned_size: u64,
        page_size: u64,
    ): PayloadMapping!ElfErr {
        const rw_phdr = _.rw_phdr;

        // Place the new data at a page-aligned virtual address past every existing mapping;
        // a payload from an earlier call keeps its address.
        let address: u64 = 0;
        if (addr := replaced_address) {
            address = addr;
        } else {
            address = checkedNextMultipleOfU64(_.max_vaddr_end, page_size) ?? return error.InvalidElfFile;
        }

        if (replaced_address == null && address < rw_phdr.p_vaddr + rw_phdr.p_memsz) {
            return error.NewVaddrCollides;
        }
        if (replaced_address != null && (address +| aligned_size) > _.next_vaddr) {
            return error.NewVaddrCollides;
        }

        const offset_in_segment = address - rw_phdr.p_vaddr;
        const file_offset = checkedAddU64(rw_phdr.p_offset, offset_in_segment) ?? return error.InvalidElfFile;

        // Extend the existing writable PT_LOAD to cover the appended payload.
        const segment_size = checkedAddU64(offset_in_segment, aligned_size) ?? return error.InvalidElfFile;
        let header = rw_phdr;
        header.p_filesz = segment_size;
        header.p_memsz = segment_size;

        return PayloadMapping{
            address: address,
            file_offset: file_offset,
            header_index: _.rw_index,
            header: header,
        };
    }
}

pub struct PayloadPlan {
    replaces_payload: bool,
    /// `.bun` as linked: where BUN_COMPILED holds the payload's address.
    pointer_file_offset: u64,
    section_index: u16,
    address: u64,
    file_offset: u64,
    content_size: u64,
    aligned_size: u64,
    tail_start: u64,
    tail_end: u64,
    moved_tail_start: u64,
    section_headers_offset: u64,
    section_count: u16,
    header_writes: HeaderWriteList,

    /// Bytes below this offset neither move nor get overwritten by the payload.
    fn headEnd(): u64 {
        return if (_.replaces_payload) _.file_offset else _.tail_start;
    }

    fn isInHead(head_end: u64, offset: u64, size: usize): bool {
        const end = checkedAddU64(offset, @as(u64, size)) ?? return false;
        return end <= head_end;
    }

    fn hasHeadersInHead(): bool {
        const head_end = _.headEnd();
        const phdr_size: usize = @sizeOf(Elf64_Phdr);
        if (head_end > _.file_offset) return false;
        if (!_.isInHead(head_end, 0, @sizeOf(Elf64_Ehdr))) return false;
        for (write of _.header_writes.slice()) {
            if (!_.isInHead(head_end, write.file_offset, phdr_size)) return false;
        }
        if (!_.replaces_payload && !_.isInHead(head_end, _.pointer_file_offset, @sizeOf(u64))) {
            return false;
        }
        return true;
    }

    fn movedTailOffset(offset: u64): u64 {
        // Subtract first: a smaller payload moves the tail down.
        return offset - _.tail_start + _.moved_tail_start;
    }
}

struct FoundSpan {
    header_index: usize,
    span: Elf64_Phdr,
}

fn isPieceHeader(header: Elf64_Phdr, span_vaddr: u64, span_end: u64): bool {
    if (header.p_type == PT_NULL) return true;
    if (header.p_type != PT_LOAD) return false;
    if (header.p_vaddr < span_vaddr) return false;
    const end = checkedAddU64(header.p_vaddr, header.p_memsz) ?? return false;
    return end <= span_end;
}

// --- Core planning & header writing on raw ELF bytes ---

pub fn payloadAddressOfBytes(data: []const u8, payload_length: u64): (u64?)!ElfErr {
    if (elf.readEhdr(data).e_type != ET_EXEC) return null;
    const plan = planPayloadOfBytes(data, payload_length, null)?;
    return plan.address + @as(u64, @sizeOf(u64));
}

pub fn planPayloadOfBytes(
    data: []const u8,
    payload_length: u64,
    code: ByteRangeU64?,
): PayloadPlan!ElfErr {
    const ehdr = elf.readEhdr(data);
    const bun_section = findBunSectionInBytes(data, ehdr)?;
    const page_size = elf.ElfFile.pageSize(ehdr);

    const content_size: u64 = @as(u64, @sizeOf(u64)) + payload_length;
    const aligned_size = exe_mod.alignUp(content_size, page_size);

    const maybe_span = findPayloadSpanInBytes(data, ehdr, bun_section, page_size)?;
    let place = if (maybe_span != null)
        placeOverSpanInBytes(data, ehdr, maybe_span.?.header_index, maybe_span.?.span, aligned_size)?
    else
        placeOnLinkedSegmentsInBytes(data, ehdr, bun_section, aligned_size, page_size)?;

    const header_size: u64 = @as(u64, @sizeOf(u64));
    let code_in_section: ByteRangeU64? = null;
    if (c := code) {
        const shifted = ByteRangeU64{
            start: c.start + header_size,
            end: c.end + header_size,
        };
        if (isMultipleOfU64(shifted.start, page_size)
            && isMultipleOfU64(shifted.end, page_size)
            && shifted.start < shifted.end
            && shifted.end <= aligned_size)
        {
            code_in_section = shifted;
        }
    }

    const phdr_size: usize = @sizeOf(Elf64_Phdr);

    // A payload of an earlier build without code ends the linked segment, or is a segment.
    let linked_header: ProgramHeaderWrite? = null;
    if (place.replaces_payload
        && code_in_section != null
        && place.spare_headers.start == place.mapping.header_index + 1)
    {
        const linked_size = place.mapping.address - place.mapping.header.p_vaddr;
        if (linked_size == 0) {
            place.spare_headers.start = place.mapping.header_index;
        } else if (place.spare_headers.len() >= PAYLOAD_SEGMENT_COUNT) {
            let linked = place.mapping.header;
            linked.p_filesz = linked_size;
            linked.p_memsz = linked_size;
            linked_header = ProgramHeaderWrite{
                file_offset: ehdr.e_phoff + @as(u64, place.mapping.header_index * phdr_size),
                header: linked,
            };
            place.mapping.header_index = place.spare_headers.start;
            let new_hdr = place.mapping.header;
            new_hdr.p_offset = place.mapping.file_offset;
            new_hdr.p_vaddr = place.mapping.address;
            new_hdr.p_paddr = place.mapping.address;
            new_hdr.p_filesz = aligned_size;
            new_hdr.p_memsz = aligned_size;
            new_hdr.p_align = page_size;
            place.mapping.header = new_hdr;
        }
    }

    const has_own_segment = place.mapping.header_index >= place.spare_headers.start
        && place.mapping.header_index < place.spare_headers.end;

    let header_writes = HeaderWriteList.init();
    let idx = place.spare_headers.start;
    while (idx < place.spare_headers.end) : (idx += 1) {
        header_writes.push(ProgramHeaderWrite{
            file_offset: ehdr.e_phoff + @as(u64, idx * phdr_size),
            header: zeroedPhdr(),
        });
    }

    if (c := code_in_section) {
        if (has_own_segment && place.spare_headers.len() >= PAYLOAD_SEGMENT_COUNT) {
            const split = place.mapping.splitAtCode(c);
            let writes_mut = header_writes.sliceMut();
            let k: usize = 0;
            while (k < PAYLOAD_SEGMENT_COUNT && k < writes_mut.len) : (k += 1) {
                writes_mut[k].header = split[k];
            }
        } else if (has_own_segment) {
            let writes_mut = header_writes.sliceMut();
            writes_mut[0].header = place.mapping.header;
        } else {
            header_writes.push(ProgramHeaderWrite{
                file_offset: ehdr.e_phoff + @as(u64, place.mapping.header_index * phdr_size),
                header: place.mapping.header,
            });
        }
    } else if (has_own_segment) {
        let writes_mut = header_writes.sliceMut();
        writes_mut[0].header = place.mapping.header;
    } else {
        header_writes.push(ProgramHeaderWrite{
            file_offset: ehdr.e_phoff + @as(u64, place.mapping.header_index * phdr_size),
            header: place.mapping.header,
        });
    }

    if (lh := linked_header) {
        header_writes.push(lh);
    }

    const moved_tail_start = checkedAddU64(place.mapping.file_offset, aligned_size) ?? return error.InvalidElfFile;
    if (checkedAddU64(moved_tail_start, place.tail.end - place.tail.start) == null) {
        return error.InvalidElfFile;
    }

    const plan = PayloadPlan{
        replaces_payload: place.replaces_payload,
        pointer_file_offset: bun_section.file_offset,
        section_index: bun_section.section_index,
        address: place.mapping.address,
        file_offset: place.mapping.file_offset,
        content_size: content_size,
        aligned_size: aligned_size,
        tail_start: place.tail.start,
        tail_end: place.tail.end,
        moved_tail_start: moved_tail_start,
        section_headers_offset: ehdr.e_shoff,
        section_count: ehdr.e_shnum,
        header_writes: move header_writes,
    };
    if (!plan.hasHeadersInHead()) {
        return error.InvalidElfFile;
    }
    return move plan;
}

fn placeOnLinkedSegmentsInBytes(
    data: []const u8,
    ehdr: Elf64_Ehdr,
    bun_section: BunSectionInfo,
    aligned_size: u64,
    page_size: u64,
): PayloadPlace!ElfErr {
    const segments = findLoadSegmentsInBytes(data, ehdr, bun_section.vaddr)?;
    const rw_phdr = segments.rw_phdr;
    const replaces_payload = bunSectionIsPayloadInBytes(
        data,
        ehdr,
        bun_section,
        rw_phdr,
        segments.max_vaddr_end,
        page_size,
    )?;
    const replaced_address: u64? = if (replaces_payload) bun_section.vaddr else null;
    const appended = segments.computeAppendedMapping(replaced_address, aligned_size, page_size)?;
    const tail = findTailInBytes(data, ehdr, rw_phdr)?;

    const reserved = reservedSegmentInBytes(
        data,
        replaces_payload,
        segments.max_vaddr_end,
        aligned_size,
        page_size,
    );
    switch (reserved) {
        .HoldsPayload info => {
            // The writable segment stays as it is, so `.bss` gets no file bytes.
            const file_offset = exe_mod.alignUp(tail.start, page_size);
            let header = rw_phdr;
            header.p_offset = file_offset;
            header.p_vaddr = info.address;
            header.p_paddr = info.address;
            header.p_filesz = aligned_size;
            header.p_memsz = aligned_size;
            header.p_align = page_size;
            return PayloadPlace{
                replaces_payload: replaces_payload,
                mapping: PayloadMapping{
                    address: info.address,
                    file_offset: file_offset,
                    header_index: info.header_index,
                    header: header,
                },
                spare_headers: UsizeRange{
                    start: info.header_index,
                    end: info.header_index + info.header_count,
                },
                tail: tail,
            };
        },
        .Unused info => {
            return PayloadPlace{
                replaces_payload: replaces_payload,
                mapping: appended,
                spare_headers: UsizeRange{
                    start: info.header_index,
                    end: info.header_index + info.header_count,
                },
                tail: tail,
            };
        },
        .Absent => {
            return PayloadPlace{
                replaces_payload: replaces_payload,
                mapping: appended,
                spare_headers: UsizeRange{ start: 0, end: 0 },
                tail: tail,
            };
        },
    }
}

/// The header that spans a payload with compiled code from an earlier build (`splitAtCode`), and its index.
fn findPayloadSpanInBytes(
    data: []const u8,
    ehdr: Elf64_Ehdr,
    bun_section: BunSectionInfo,
    page_size: u64,
): (FoundSpan?)!ElfErr {
    const phdr_size: usize = @sizeOf(Elf64_Phdr);
    if (ehdr.e_phoff > @as(u64, data.len)) return error.InvalidElfFile;
    const phoff: usize = @intCast(ehdr.e_phoff);
    const table_len = @as(usize, ehdr.e_phnum) * phdr_size;
    if (table_len > data.len - phoff) return error.InvalidElfFile;

    const headers_buf = PhdrBuf.initFromBytes(data[phoff..phoff + table_len], @as(usize, ehdr.e_phnum));
    const headers = headers_buf.slice();

    let found_index: usize? = null;
    let i: usize = 0;
    while (i < headers.len) : (i += 1) {
        if (headers[i].p_type == PT_BUN_PAYLOAD) {
            found_index = i;
            break;
        }
    }
    const header_index = found_index ?? return null;
    const span = headers[header_index];
    const span_end = checkedAddU64(span.p_vaddr, span.p_memsz) ?? return error.InvalidElfFile;

    const pieces_start = header_index + 1;
    const pieces_end = header_index + PAYLOAD_SEGMENT_COUNT;

    const aligned_sec = checkedNextMultipleOfU64(bun_section.size, page_size);
    let aligned_matches = false;
    if (as_val := aligned_sec) {
        aligned_matches = as_val == span.p_filesz;
    }
    const spans_section = span.p_vaddr == bun_section.vaddr
        && span.p_offset == bun_section.file_offset
        && span.p_filesz == span.p_memsz
        && aligned_matches;

    let is_followed_by_pieces = false;
    if (pieces_end <= headers.len) {
        is_followed_by_pieces = true;
        let k = pieces_start;
        while (k < pieces_end) : (k += 1) {
            if (!isPieceHeader(headers[k], span.p_vaddr, span_end)) {
                is_followed_by_pieces = false;
                break;
            }
        }
    }

    // Nothing is mapped past the payload, so a longer one runs into no other mapping.
    let is_highest = true;
    let j: usize = 0;
    while (j < headers.len) : (j += 1) {
        const hdr = headers[j];
        if (hdr.p_type != PT_LOAD) continue;
        if (j >= pieces_start && j < pieces_end) continue;
        if (end := checkedAddU64(hdr.p_vaddr, hdr.p_memsz)) {
            if (end > span.p_vaddr) {
                is_highest = false;
                break;
            }
        } else {
            is_highest = false;
            break;
        }
    }

    if (spans_section && is_followed_by_pieces && is_highest) {
        return FoundSpan{ header_index: header_index, span: span };
    }
    return error.BunSectionAlreadyWritten;
}

/// The new payload takes the address, the place in the file and the headers of the one that `span` covers.
fn placeOverSpanInBytes(
    data: []const u8,
    ehdr: Elf64_Ehdr,
    header_index: usize,
    span: Elf64_Phdr,
    aligned_size: u64,
): PayloadPlace!ElfErr {
    if (checkedAddU64(span.p_vaddr, aligned_size) == null) return error.InvalidElfFile;
    const tail = findTailInBytes(data, ehdr, span)?;
    let header = span;
    header.p_type = PT_LOAD;
    header.p_flags = PF_R | PF_W;
    header.p_filesz = aligned_size;
    header.p_memsz = aligned_size;
    return PayloadPlace{
        replaces_payload: true,
        mapping: PayloadMapping{
            address: span.p_vaddr,
            file_offset: span.p_offset,
            header_index: header_index,
            header: header,
        },
        spare_headers: UsizeRange{
            start: header_index,
            end: header_index + PAYLOAD_SEGMENT_COUNT,
        },
        tail: tail,
    };
}

fn findLoadSegmentsInBytes(
    data: []const u8,
    ehdr: Elf64_Ehdr,
    bun_section_vaddr: u64,
): LoadSegments!ElfErr {
    const phdr_size: usize = @sizeOf(Elf64_Phdr);
    const table_end = checkedAddU64(ehdr.e_phoff, @as(u64, ehdr.e_phnum) * @as(u64, phdr_size)) ?? return error.InvalidElfFile;
    if (table_end > @as(u64, data.len)) return error.InvalidElfFile;

    let rw_index_opt: usize? = null;
    let rw_phdr_val: Elf64_Phdr = zeroedPhdr();
    let max_vaddr_end: u64 = 0;
    let next_vaddr: u64 = std.math.maxInt(u64);

    let i: usize = 0;
    const phnum: usize = @as(usize, ehdr.e_phnum);
    while (i < phnum) : (i += 1) {
        const phdr_offset: usize = @as(usize, @intCast(ehdr.e_phoff)) + i * phdr_size;
        const phdr = elf.readStruct(Elf64_Phdr, data[phdr_offset..phdr_offset + phdr_size]);
        if (phdr.p_type != PT_LOAD) continue;

        const vaddr_end = checkedAddU64(phdr.p_vaddr, phdr.p_memsz) ?? return error.InvalidElfFile;
        if (vaddr_end > max_vaddr_end) {
            max_vaddr_end = vaddr_end;
        }
        if (phdr.p_vaddr > bun_section_vaddr && phdr.p_vaddr < next_vaddr) {
            next_vaddr = phdr.p_vaddr;
        }
        if ((phdr.p_flags & PF_W) != 0
            && phdr.p_vaddr <= bun_section_vaddr
            && bun_section_vaddr < vaddr_end)
        {
            rw_index_opt = i;
            rw_phdr_val = phdr;
        }
    }

    const rw_index = rw_index_opt ?? return error.NoWritableLoadSegment;
    return LoadSegments{
        rw_index: rw_index,
        rw_phdr: rw_phdr_val,
        max_vaddr_end: max_vaddr_end,
        next_vaddr: next_vaddr,
    };
}

fn findTailInBytes(
    data: []const u8,
    ehdr: Elf64_Ehdr,
    rw_phdr: Elf64_Phdr,
): ByteRangeU64!ElfErr {
    const tail_end: u64 = @as(u64, data.len);
    const tail_start = checkedAddU64(rw_phdr.p_offset, rw_phdr.p_filesz) ?? return error.InvalidElfFile;
    if (tail_start > tail_end) return error.InvalidElfFile;

    const shdr_table_size = @as(u64, ehdr.e_shnum) * @as(u64, @sizeOf(Elf64_Shdr));
    if (ehdr.e_shoff < tail_start || ehdr.e_shoff + shdr_table_size > tail_end) {
        return error.InvalidElfFile;
    }
    return ByteRangeU64{ start: tail_start, end: tail_end };
}

fn reservedSegmentInBytes(
    data: []const u8,
    replaces_payload: bool,
    image_end: u64,
    aligned_size: u64,
    page_size: u64,
): ReservedSegmentUse {
    const reserved = elf_ph.findReservedSegment(data) ?? return ReservedSegmentUse.Absent;
    if (!replaces_payload) {
        if (addr := checkedNextMultipleOfU64(reserved.address, page_size)) {
            if (addr >= image_end && checkedAddU64(addr, aligned_size) != null) {
                return ReservedSegmentUse{
                    HoldsPayload: HoldsPayloadInfo{
                        header_index: reserved.header_index,
                        header_count: reserved.header_count,
                        address: addr,
                    },
                };
            }
        }
    }
    return ReservedSegmentUse{
        Unused: UnusedSegmentInfo{
            header_index: reserved.header_index,
            header_count: reserved.header_count,
        },
    };
}

/// Whether `.bun` is a payload that an earlier build appended, in the layout that `planPayloadOfBytes` produces.
fn bunSectionIsPayloadInBytes(
    data: []const u8,
    ehdr: Elf64_Ehdr,
    bun_section: BunSectionInfo,
    rw_phdr: Elf64_Phdr,
    max_vaddr_end: u64,
    page_size: u64,
): bool!ElfErr {
    if (bun_section.file_offset > @as(u64, data.len)) return error.InvalidElfFile;
    const off: usize = @intCast(bun_section.file_offset);
    if (data.len - off < 8) return error.InvalidElfFile;
    const first_word = elf.readU64Le(data[off..off + 8]);

    // BUN_COMPILED as linked. A payload starts with its length, and `write_executable` writes no empty one.
    if (first_word == 0) return false;

    // Where the linked image ends. `.tbss` takes no room in it.
    let linked_end: u64 = 0;
    let i: u16 = 0;
    while (i < ehdr.e_shnum) : (i += 1) {
        if (i == bun_section.section_index) continue;
        const shdr = readShdrAt(data, ehdr.e_shoff, i);
        if ((shdr.sh_flags & SHF_ALLOC) == 0) continue;
        if (shdr.sh_type == SHT_NOBITS && (shdr.sh_flags & SHF_TLS) != 0) continue;
        const end = shdr.sh_addr +| shdr.sh_size;
        if (end > linked_end) linked_end = end;
    }

    const rw_vaddr_end = checkedAddU64(rw_phdr.p_vaddr, rw_phdr.p_memsz);
    let payload_vaddr_end: u64? = null;
    if (aligned_sec := checkedNextMultipleOfU64(bun_section.size, page_size)) {
        payload_vaddr_end = checkedAddU64(bun_section.vaddr, aligned_sec);
    }

    let has_length_prefix = false;
    if (sub := checkedSubU64(bun_section.size, @as(u64, @sizeOf(u64)))) {
        has_length_prefix = sub == first_word;
    }
    const is_page_aligned = isMultipleOfU64(bun_section.vaddr, page_size);
    let follows_linked_sections = false;
    if (gap := checkedSubU64(bun_section.vaddr, linked_end)) {
        follows_linked_sections = gap < page_size;
    }

    const vaddr_diff = checkedSubU64(bun_section.vaddr, rw_phdr.p_vaddr);
    const off_diff = checkedSubU64(bun_section.file_offset, rw_phdr.p_offset);
    let offset_matches_segment = false;
    if (vd := vaddr_diff) {
        if (od := off_diff) {
            offset_matches_segment = vd == od;
        }
    } else {
        offset_matches_segment = off_diff == null;
    }

    const is_file_backed = rw_phdr.p_filesz == rw_phdr.p_memsz;
    let segment_is_highest = false;
    if (rve := rw_vaddr_end) {
        segment_is_highest = rve == max_vaddr_end;
    }
    let ends_segment = false;
    if (pve := payload_vaddr_end) {
        if (rve := rw_vaddr_end) {
            ends_segment = pve == rve;
        }
    } else {
        ends_segment = rw_vaddr_end == null;
    }
    const starts_segment = bun_section.vaddr == rw_phdr.p_vaddr;

    if (has_length_prefix
        && is_page_aligned
        && (starts_segment || (follows_linked_sections && segment_is_highest))
        && offset_matches_segment
        && is_file_backed
        && ends_segment)
    {
        return true;
    }
    return error.BunSectionAlreadyWritten;
}

pub fn writePayloadHeadersInBytes(data: []u8, plan: PayloadPlan) {
    // Write the vaddr of the appended data at the ORIGINAL .bun section location (where BUN_COMPILED symbol points).
    if (!plan.replaces_payload) {
        const ptr_off: usize = @intCast(plan.pointer_file_offset);
        elf.writeU64Le(data[ptr_off..ptr_off + 8], plan.address);
    }

    // Update e_shoff in ELF header (offset 40).
    elf.writeU64Le(data[40..48], plan.movedTailOffset(plan.section_headers_offset));

    const shdr_size: usize = @sizeOf(Elf64_Shdr);
    let i: usize = 0;
    const sec_count: usize = @as(usize, plan.section_count);
    while (i < sec_count) : (i += 1) {
        const shdr_file_offset: u64 = plan.section_headers_offset + @as(u64, i) * @as(u64, shdr_size);
        const shdr_off: usize = @intCast(shdr_file_offset);
        let shdr = elf.readStruct(Elf64_Shdr, data[shdr_off..shdr_off + shdr_size]);

        if (i == @as(usize, plan.section_index)) {
            shdr.sh_offset = plan.file_offset;
            shdr.sh_size = plan.content_size;
            shdr.sh_addr = plan.address;
        } else if (shdr.sh_type != SHT_NOBITS
            && shdr.sh_offset >= plan.tail_start
            && shdr.sh_offset < plan.tail_end)
        {
            shdr.sh_offset = plan.movedTailOffset(shdr.sh_offset);
        }

        elf.writeStruct(Elf64_Shdr, data[shdr_off..shdr_off + shdr_size], shdr);
    }

    const phdr_size: usize = @sizeOf(Elf64_Phdr);
    for (write of plan.header_writes.slice()) {
        const phdr_offset: usize = @intCast(write.file_offset);
        elf.writeStruct(Elf64_Phdr, data[phdr_offset..phdr_offset + phdr_size], write.header);
    }
}

// --- ElfPayloadFile over TemplateBytes ---

pub struct ElfPayloadFile {
    data: TemplateBytes,

    static fn over(move data: TemplateBytes): ElfPayloadFile!ElfErr {
        elf.validateElf64Le(data.slice())?;
        return ElfPayloadFile{ data: move data };
    }

    fn payloadAddress(payload_length: u64): (u64?)!ElfErr {
        return payloadAddressOfBytes(_.data.slice(), payload_length);
    }

    fn planPayload(payload_length: u64, code: ByteRangeU64?): PayloadPlan!ElfErr {
        return planPayloadOfBytes(_.data.slice(), payload_length, code);
    }

    fn writePayloadHeaders(*_, plan: PayloadPlan) {
        writePayloadHeadersInBytes(_.data.sliceMut(), plan);
    }

    /// Find the `.bun` section and place the payload so the kernel `mmap`s it at exec time
    /// alongside the rest of the binary. `parts`, one behind the other, are the payload.
    fn bunSectionInPieces(
        move _,
        parts: []const []const u8,
        code: ByteRangeU64?,
    ): PieceList!ElfErr {
        let payload_length: u64 = 0;
        for (part of parts) {
            payload_length += @as(u64, part.len);
        }
        const plan = planPayloadOfBytes(_.data.slice(), payload_length, code)?;
        writePayloadHeadersInBytes(_.data.sliceMut(), plan);

        const head_end = plan.headEnd();
        let ro_data = _.data.readOnce();
        const head_end_usz: usize = @intCast(head_end);
        const head = ro_data.takeFirst(head_end_usz - ro_data.offset());

        const tail_start_usz: usize = @intCast(plan.tail_start);
        const skipped = ro_data.takeFirst(tail_start_usz - ro_data.offset());
        * = skipped;

        const tail_end_usz: usize = @intCast(plan.tail_end);
        const tail = ro_data.takeFirst(tail_end_usz - ro_data.offset());

        let len_bytes: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
        std.mem.writeInt(u64, &len_bytes, payload_length, .little);

        let pieces = PieceList.init();
        pieces.reserve(5 + parts.len);
        pieces.push(Piece{ Bytes: move head });
        pieces.push(Piece{ Zeros: plan.file_offset - head_end });
        pieces.push(Piece{ Length: len_bytes });
        for (part of parts) {
            pieces.push(Piece{ Bytes: ReadOnce.kept(part) });
        }
        pieces.push(Piece{ Zeros: plan.aligned_size - plan.content_size });
        pieces.push(Piece{ Bytes: move tail });
        return move pieces;
    }
}
