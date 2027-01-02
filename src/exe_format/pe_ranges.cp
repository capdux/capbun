// Source: bun-v1.5.0 src/exe_format/pe_ranges.rs | Eco: standalone
//! PE64 virtual/file range analysis, relocation & exception table compaction,
//! hole coalescing, and section table re-layout for `bun build --compile` trimming.

import bun from "bun";
import * as cut_model from "./cut_model.cp";
import * as pe_unwind from "./pe_unwind.cp";

const AddressRange = cut_model.AddressRange;
const CutCapacity = cut_model.CutCapacity;
const CutModel = cut_model.CutModel;
const EndSavings = cut_model.EndSavings;
const ExecutableFormat = cut_model.ExecutableFormat;
const Fill = cut_model.Fill;
const NoCutReason = cut_model.NoCutReason;
const OwnedList = cut_model.OwnedList;
const SlotCosts = cut_model.SlotCosts;

pub const Architecture = pe_unwind.Architecture;
pub const ByteRange = pe_unwind.ByteRange;
pub const DataDirectory = pe_unwind.DataDirectory;
pub const FunctionTable = pe_unwind.FunctionTable;
pub const Headers = pe_unwind.Headers;
pub const OptionalHeader64 = pe_unwind.OptionalHeader64;
pub const PEHeader = pe_unwind.PEHeader;
pub const PELayout = pe_unwind.PELayout;
pub const SectionHeader = pe_unwind.SectionHeader;
pub const IMAGE_DIRECTORY_ENTRY_EXCEPTION = pe_unwind.IMAGE_DIRECTORY_ENTRY_EXCEPTION;

const MAX_SECTIONS: usize = 96;
/// Tools that start a program through Detours handle no more.
pub const MAX_SECTIONS_FOR_DETOURS: usize = 32;
const SLOTS_FOR_A_CUT: usize = 2;
const SLOTS_FOR_A_CUT_IN_DATA: usize = 1;
const MIN_CUT_ALIGNMENT: u64 = 4096;
const CERTIFICATE_TABLE_ALIGNMENT: u64 = 8;
const REMOVED_SECTION_NAME: [8]u8 = ['.', 't', 'r', 'i', 'm', 'm', 'e', 'd'];
const IMAGE_SCN_CNT_UNINITIALIZED_DATA: u32 = 0x0000_0080;
const IMAGE_SCN_MEM_READ: u32 = 0x4000_0000;
const IMAGE_SCN_MEM_WRITE: u32 = 0x8000_0000;
const IMAGE_SCN_MEM_EXECUTE: u32 = 0x2000_0000;
const IMAGE_FILE_MACHINE_AMD64: u16 = 0x8664;
const IMAGE_FILE_MACHINE_ARM64: u16 = 0xaa64;
const IMAGE_DIRECTORY_ENTRY_SECURITY: usize = 4;
const IMAGE_DIRECTORY_ENTRY_BASERELOC: usize = 5;
const IMAGE_DIRECTORY_ENTRY_DEBUG: usize = 6;
const IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY: u16 = 0x0080;
const DEBUG_DIRECTORY_ENTRY_SIZE: usize = 28;
const DEBUG_ENTRY_SIZE_OF_DATA: usize = 16;
const DEBUG_ENTRY_ADDRESS_OF_RAW_DATA: usize = 20;
const DEBUG_ENTRY_POINTER_TO_RAW_DATA: usize = 24;
const RELOCATION_BLOCK_HEADER_SIZE: usize = 8;
const RELOCATION_SIZE: usize = 2;
const RELOCATION_OFFSET_BITS: u4 = 12;
const IMAGE_REL_BASED_ABSOLUTE: u16 = 0;
const IMAGE_REL_BASED_DIR64: u16 = 10;
const ARM64_PACKED_RECORD_FLAGS: u32 = 3;

pub err PeRangeErr {
    UnrecognizedExecutable, MalformedHeaders, CutHoldsHeaders,
    TooManyCuts, HeaderRoomExhausted, InvalidPEFile, Overflow,
}

pub struct MappedSpan { addresses: AddressRange, file_offset: u64 }

/// Owned RAII byte buffer isolating allocator calls in `unsafe {}` and `~init()`.
pub struct PeByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PeByteBuf { return PeByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn initCapacity(cap: usize): PeByteBuf { let b = PeByteBuf.init(); if (cap > 0) b.reserve(cap); return b; }
    static fn fromSlice(src: []const u8): PeByteBuf { let b = PeByteBuf.initCapacity(src.len); b.extendFromSlice(src); return b; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []u8 {
        if (_.len_val == 0) { let empty: [0]u8 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
        unsafe {
            const mem = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(u8, new_cap))
                else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn resize(*_, new_len: usize, fill_byte: u8) {
        if (new_len > _.len_val) { _.reserve(new_len); unsafe { @memset(_.ptr[_.len_val..new_len], fill_byte); } }
        _.len_val = new_len;
    }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
    fn extendFromSlice(*_, src: []const u8) {
        if (src.len == 0) return;
        _.reserve(_.len_val + src.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + src.len], src); }
        _.len_val += src.len;
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

/// Owned RAII growable list for POD elements with mutable slice access.
pub struct PePodList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PePodList<T> { return PePodList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn initCapacity(cap: usize): PePodList<T> { let l = PePodList<T>.init(); if (cap > 0) l.reserve(cap); return l; }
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
    fn push(*_, item: T) { _.reserve(_.len_val + 1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    ~init() {
        if (_.cap_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

/// Standalone PE64 file state supporting Authenticode stripping and checksum recomputation.
pub struct PeFile {
    data: PeByteBuf,
    layout: PELayout,
    num_sections: u16,

    static fn fromBuf(move data: PeByteBuf): PeFile!PeRangeErr {
        const hdrs = readHeaders(data.slice())?;
        return PeFile{ data: move data, layout: hdrs.layout, num_sections: hdrs.layout.num_sections };
    }

    fn stripAuthenticode(*_): void!PeRangeErr {
        let opt = readPodAt(OptionalHeader64, _.data.slice(), _.layout.optional_header_offset) ?? return error.InvalidPEFile;
        const sec = opt.data_directories[IMAGE_DIRECTORY_ENTRY_SECURITY];
        if (sec.virtual_address == 0 && sec.size == 0) return;
        const cert_start: usize = @intCast(sec.virtual_address);
        const cert_size: usize = @intCast(sec.size);
        if (cert_start > _.data.len() || _.data.len() - cert_start < cert_size) return error.InvalidPEFile;
        const cert_end = cert_start + cert_size;
        const aligned_end: usize = @intCast(alignUpU64(@as(u64, @intCast(cert_end)), CERTIFICATE_TABLE_ALIGNMENT));
        if (aligned_end == _.data.len() || cert_end == _.data.len()) {
            _.data.truncate(cert_start);
        } else {
            @memset(_.data.sliceMut()[cert_start..cert_end], 0);
        }
        opt.data_directories[IMAGE_DIRECTORY_ENTRY_SECURITY] = DataDirectory{ virtual_address: 0, size: 0 };
        opt.dll_characteristics &= ~IMAGE_DLLCHARACTERISTICS_FORCE_INTEGRITY;
        writePodAt(OptionalHeader64, _.data.sliceMut(), _.layout.optional_header_offset, opt);
    }

    fn recomputePeChecksum(*_): void!PeRangeErr {
        const checksum_off = _.layout.optional_header_offset + @offsetOf(OptionalHeader64, "checksum");
        if (checksum_off + 4 > _.data.len()) return error.InvalidPEFile;
        writeU32At(_.data.sliceMut(), checksum_off, 0);
        const raw = _.data.slice();
        let sum: u64 = 0;
        let i: usize = 0;
        while (i + 1 < raw.len) : (i += 2) {
            sum += @as(u64, raw[i]) | (@as(u64, raw[i + 1]) << 8);
            sum = (sum & 0xffff) + (sum >> 16);
        }
        if ((raw.len & 1) != 0) {
            sum += @as(u64, raw[raw.len - 1]);
            sum = (sum & 0xffff) + (sum >> 16);
        }
        sum = (sum & 0xffff) + (sum >> 16);
        writeU32At(_.data.sliceMut(), checksum_off, @intCast((sum + @as(u64, @intCast(raw.len))) & 0xffff_ffff));
    }
}

struct SectionPart { offset: usize, source: ByteRange }
struct NewSection { header: SectionHeader, parts: PePodList<SectionPart> }

/// Owned RAII list of `NewSection` ensuring nested `PePodList<SectionPart>` is dropped.
struct NewSectionList {
    ptr: [*]NewSection! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): NewSectionList { return NewSectionList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn initCapacity(cap: usize): NewSectionList { let l = NewSectionList.init(); if (cap > 0) l.reserve(cap); return l; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const NewSection {
        if (_.len_val == 0) { let empty: [0]NewSection = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn sliceMut(*_): []NewSection {
        if (_.len_val == 0) { let empty: [0]NewSection = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
        unsafe {
            const mem = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(NewSection, new_cap))
                else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, move item: NewSection) { _.reserve(_.len_val + 1); unsafe { _.ptr[_.len_val] = move item; } _.len_val += 1; }
    fn pop(*_): NewSection? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr[_.len_val] };
    }
    fn removeAt(*_, index: usize): NewSection {
        const out = unsafe { _.ptr[index] };
        let i = index;
        while (i + 1 < _.len_val) : (i += 1) { unsafe { _.ptr[i] = _.ptr[i + 1]; } }
        _.len_val -= 1;
        return out;
    }
    fn appendAll(*_, other: *NewSectionList) {
        if (other.len_val == 0) return;
        _.reserve(_.len_val + other.len_val);
        let i: usize = 0;
        while (i < other.len_val) : (i += 1) { unsafe { _.ptr[_.len_val + i] = other.ptr[i]; } }
        _.len_val += other.len_val;
        other.len_val = 0;
    }
    fn spliceSingle(*_, index: usize, replacement: *NewSectionList) {
        unsafe { _.ptr[index].parts.~init(); }
        const rep_len = replacement.len_val;
        const old_len = _.len_val;
        if (rep_len == 0) {
            let i = index;
            while (i + 1 < old_len) : (i += 1) { unsafe { _.ptr[i] = _.ptr[i + 1]; } }
            _.len_val = old_len - 1;
        } else if (rep_len == 1) {
            unsafe { _.ptr[index] = replacement.ptr[0]; }
        } else {
            const delta = rep_len - 1;
            _.reserve(old_len + delta);
            let i = old_len;
            while (i > index + 1) { i -= 1; unsafe { _.ptr[i + delta] = _.ptr[i]; } }
            let r: usize = 0;
            while (r < rep_len) : (r += 1) { unsafe { _.ptr[index + r] = replacement.ptr[r]; } }
            _.len_val = old_len + delta;
        }
        replacement.len_val = 0;
    }
    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) { unsafe { _.ptr[i].parts.~init(); } }
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

struct RelocationBlock { page_address: u32, size: usize }
struct CuttableSpanInfo { span: AddressRange, saved_in_span: usize, saved_at_start: usize, saved_at_end: usize }

pub fn architecture(pe: []const u8): Architecture!PeRangeErr {
    const hdrs = readHeaders(pe)?;
    return architectureOf(hdrs);
}

fn architectureOf(headers: Headers): Architecture!PeRangeErr {
    if (headers.file_header.machine == IMAGE_FILE_MACHINE_AMD64) return .X86_64;
    if (headers.file_header.machine == IMAGE_FILE_MACHINE_ARM64) return .Aarch64;
    return error.UnrecognizedExecutable;
}

pub fn mappedSpans(pe: []const u8): PePodList<MappedSpan>!PeRangeErr {
    const headers = readHeaders(pe)?;
    let out = PePodList<MappedSpan>.initCapacity(headers.sections.len());
    for (section of headers.sections.slice()) {
        if (section.size_of_raw_data > 0) {
            out.push(MappedSpan{
                addresses: mappedAddresses(section),
                file_offset: @intCast(section.pointer_to_raw_data),
            });
        }
    }
    return out;
}

pub fn cutModel(pe: []const u8): CutModel {
    const headers = readHeaders(pe) catch return CutModel.withoutCuts(.Pe, MIN_CUT_ALIGNMENT, .HeadersUnreadable);
    const alignment = @max(@as(u64, headers.optional.section_alignment), MIN_CUT_ALIGNMENT);
    if (headers.sections.len() == 0) return CutModel.withoutCuts(.Pe, alignment, .HeadersUnreadable);
    check(pe, headers) catch return CutModel.withoutCuts(.Pe, alignment, .HeadersUnreadable);
    const spans = findCuttableSpans(pe, headers) catch return CutModel.withoutCuts(.Pe, alignment, .HeadersUnreadable);

    let cuttable_spans = OwnedList<AddressRange>.init();
    let saved_in_span = OwnedList<usize>.init();
    let saved_at_ends = OwnedList<EndSavings>.init();
    let any_saved_in_span = false;
    for (entry of spans.slice()) {
        cuttable_spans.append(entry.span);
        saved_in_span.append(entry.saved_in_span);
        if (entry.saved_in_span > 0) any_saved_in_span = true;
        saved_at_ends.append(EndSavings{ at_start: entry.saved_at_start, at_end: entry.saved_at_end });
    }

    const free_slots = countFreeSlots(headers, headers.sections.len()) -| slotsKeptForTheEndOfTheFunctionTable(headers);
    let has_holes = false;
    for (section of headers.sections.slice()) {
        if (findHole(section, headers) != null) { has_holes = true; break; }
    }
    const fewest_slots: usize = if (any_saved_in_span) SLOTS_FOR_A_CUT_IN_DATA else SLOTS_FOR_A_CUT;
    if (free_slots < fewest_slots && !has_holes) return CutModel.withoutCuts(.Pe, alignment, .HeaderRoomExhausted);
    return CutModel{
        format: .Pe,
        alignment: alignment,
        capacity: CutCapacity{ Cuts: free_slots / SLOTS_FOR_A_CUT },
        cuttable_spans: move cuttable_spans,
        spans_cut_only_at_end: OwnedList<AddressRange>.init(),
        slot_costs: SlotCosts{
            free_slots: free_slots,
            slots_for_a_cut: SLOTS_FOR_A_CUT,
            saved_in_span: move saved_in_span,
            saved_at_ends: move saved_at_ends,
        },
    };
}

/// Whether `removeRanges` takes the file where there is nothing to cut.
pub fn canBeLaidAnew(pe: []const u8): bool {
    const headers = readHeaders(pe) catch return false;
    check(pe, headers) catch return false;
    let empty_cuts: [0]AddressRange = undefined;
    const _sections = createNewSections(headers, empty_cuts[0..0]) catch return false;
    const total_slots = headers.sections.len() + slotsKeptForAProgram(headers.sections.slice());
    * = computeSizeOfHeaders(headers, total_slots) catch return false;
    return true;
}

pub fn removeRanges(pe: *PeByteBuf, cuts: []const AddressRange, fills: []const Fill): void!PeRangeErr {
    let file = PeFile.fromBuf(PeByteBuf.fromSlice(pe.slice()))?;
    removeRangesIn(*file, cuts, fills)?;
    pe.truncate(0);
    pe.extendFromSlice(file.data.slice());
}

/// Lays the data of the sections anew, behind a table that has `count` free slots.
pub fn makeRoomForSectionHeaders(file: *PeFile, count: usize): void!PeRangeErr {
    const headers = readCheckedHeaders(file)?;
    let empty_cuts: [0]AddressRange = undefined;
    const new_sections = createNewSections(headers, empty_cuts[0..0])?;
    writeSectionsBehindTable(file, headers, move new_sections, count)?;
}

/// Lays the data of the sections anew, so that the section at `index` grows to `size` bytes in the file.
pub fn makeRoomBehindSection(file: *PeFile, index: usize, size: u32, free_slots: usize): void!PeRangeErr {
    const headers = readCheckedHeaders(file)?;
    let empty_cuts: [0]AddressRange = undefined;
    let new_sections = createNewSections(headers, empty_cuts[0..0])?;
    new_sections.sliceMut()[index].header.size_of_raw_data = alignUpPe(size, headers.optional.file_alignment)?;
    writeSectionsBehindTable(file, headers, move new_sections, free_slots)?;
}

/// Fills holes left by earlier cuts unless they overlap `stay_cut`.
pub fn fillHoles(pe: *PeByteBuf, stay_cut: []const AddressRange): void!PeRangeErr {
    let file = PeFile.fromBuf(PeByteBuf.fromSlice(pe.slice()))?;
    fillHolesIn(*file, stay_cut)?;
    pe.truncate(0);
    pe.extendFromSlice(file.data.slice());
}

fn fillHolesIn(file: *PeFile, stay_cut: []const AddressRange): void!PeRangeErr {
    const headers = readCheckedHeaders(file)?;
    let has_hole = false;
    for (section of headers.sections.slice()) {
        if (findHole(section, headers) != null) { has_hole = true; break; }
    }
    if (!has_hole) return;
    let empty_cuts: [0]AddressRange = undefined;
    const pieces = createNewSections(headers, empty_cuts[0..0])?;
    const new_sections = joinPiecesOverHoles(move pieces, headers, stay_cut)?;
    writeSections(file, headers, move new_sections)?;
}

fn removeRangesIn(file: *PeFile, cuts: []const AddressRange, fills: []const Fill): void!PeRangeErr {
    let headers = readCheckedHeaders(file)?;
    checkCuts(file.data.slice(), headers, cuts)?;
    let new_sections = createNewSections(headers, cuts)?;
    removeRelocations(file.data.sliceMut(), *headers, cuts, fills)?;
    removeFunctionEntries(file.data.sliceMut(), *headers, *new_sections, fills)?;
    writeSections(file, headers, move new_sections)?;
}

fn readCheckedHeaders(file: *PeFile): Headers!PeRangeErr {
    file.stripAuthenticode()?;
    const headers = readHeaders(file.data.slice())?;
    check(file.data.slice(), headers)?;
    return headers;
}

fn writeSections(file: *PeFile, headers: Headers, move new_sections: NewSectionList): void!PeRangeErr {
    const free_slots = slotsKeptForAProgram(headers.sections.slice());
    writeSectionsBehindTable(file, headers, move new_sections, free_slots)?;
}

fn writeSectionsBehindTable(
    file: *PeFile,
    headers: Headers,
    move new_sections_in: NewSectionList,
    free_slots: usize,
): void!PeRangeErr {
    let new_sections = move new_sections_in;
    const size_of_headers = computeSizeOfHeaders(headers, new_sections.len() + free_slots)?;
    let bytes = writeImage(file.data.slice(), headers, new_sections.sliceMut(), size_of_headers)?;
    updateDebugDirectory(bytes.sliceMut(), headers, new_sections.slice())?;
    file.data.truncate(0);
    file.data.extendFromSlice(bytes.slice());
    file.num_sections = @intCast(new_sections.len());
    file.recomputePeChecksum()?;
}

pub fn readHeaders(pe: []const u8): Headers!PeRangeErr {
    return pe_unwind.readHeaders(pe) catch e => {
        if (e == error.Overflow) return error.Overflow;
        return error.InvalidPEFile;
    };
}

fn alignUpPe(value: u32, alignment: u32): u32!PeRangeErr {
    return pe_unwind.alignUpU32(value, alignment) catch e => {
        if (e == error.Overflow) return error.Overflow;
        return error.InvalidPEFile;
    };
}

fn alignUpU64(value: u64, alignment: u64): u64 { return (value + alignment - 1) & ~(alignment - 1); }
fn u32At(bytes: []const u8, offset: usize): u32 { return std.mem.readInt(u32, bytes[offset..offset + 4][0..4], .little); }
fn writeU32At(bytes: []u8, offset: usize, value: u32) {
    const raw = std.mem.toBytes(std.mem.nativeToLittle(u32, value));
    @memcpy(bytes[offset..offset + 4], raw[0..4]);
}
fn toU32(value: u64): u32!PeRangeErr {
    if (value > std.math.maxInt(u32)) return error.Overflow;
    return @intCast(value);
}
fn mappedAddresses(section: SectionHeader): AddressRange {
    return pe_unwind.widenAddressRange(section.virtual_address, @min(section.size_of_raw_data, pe_unwind.effectiveVirtualSize(section)));
}

pub fn findDirectory(headers: Headers, index: usize): DataDirectory? {
    if (index >= @as(usize, @intCast(headers.optional.number_of_rva_and_sizes)) || index >= 16) return null;
    const directory = headers.optional.data_directories[index];
    if (directory.size > 0) return directory;
    return null;
}

pub fn findFileRange(headers: Headers, addresses: AddressRange): ByteRange? {
    for (section of headers.sections.slice()) {
        if (mappedAddresses(section).contains(addresses)) {
            const offset = addresses.start - @as(u64, section.virtual_address);
            const start = @as(usize, @intCast(section.pointer_to_raw_data)) + @as(usize, @intCast(offset));
            return ByteRange{ start: start, end: start + @as(usize, @intCast(addresses.len())) };
        }
    }
    return null;
}

fn check(pe: []const u8, headers: Headers): void!PeRangeErr {
    if (headers.file_header.pointer_to_symbol_table != 0) return error.MalformedHeaders;
    checkSectionAddresses(headers)?;
    checkHeaderRoom(headers)?;
    checkFileLayout(pe.len, headers)?;
    const _debug = collectDebugData(pe, headers)?;
    checkRelocationBlocks(pe, headers)?;
    * = findFunctionTable(headers)?;
}

fn checkSectionAddresses(headers: Headers): void!PeRangeErr {
    const alignment = headers.optional.section_alignment;
    let expected_address: u32? = null;
    for (section of headers.sections.slice()) {
        const address = section.virtual_address;
        if (exp := expected_address) { if (exp != address) return error.MalformedHeaders; }
        const size = alignUpPe(@max(pe_unwind.effectiveVirtualSize(section), @as(u32, 1)), alignment)?;
        const sum = @addWithOverflow(address, size);
        if (sum[1] != 0) return error.Overflow;
        expected_address = sum[0];
    }
}

fn checkHeaderRoom(headers: Headers): void!PeRangeErr {
    const secs = headers.sections.slice();
    if (secs.len == 0) return;
    const room_end = secs[0].virtual_address;
    const file_alignment = headers.optional.file_alignment;
    if (file_alignment == 0 || (room_end % file_alignment) != 0 || headers.optional.size_of_headers > room_end) {
        return error.MalformedHeaders;
    }
}

fn checkFileLayout(file_size: usize, headers: Headers): void!PeRangeErr {
    let raw_data_end: u64 = 0;
    for (section of headers.sections.slice()) {
        if (section.size_of_raw_data == 0) continue;
        const start: u64 = @intCast(section.pointer_to_raw_data);
        if (start < raw_data_end) return error.MalformedHeaders;
        raw_data_end = start + @as(u64, section.size_of_raw_data);
    }
    const cert = headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_SECURITY];
    const cert_start: u64 = @intCast(cert.virtual_address);
    const cert_end = cert_start + @as(u64, cert.size);
    let expected_size: u64 = 0;
    if (cert_start == 0 || cert_end == cert_start) {
        expected_size = raw_data_end;
    } else if (cert_start == raw_data_end) {
        expected_size = alignUpU64(cert_end, CERTIFICATE_TABLE_ALIGNMENT);
    } else {
        return error.MalformedHeaders;
    }
    if (@as(u64, @intCast(file_size)) != expected_size) return error.MalformedHeaders;
}

fn collectDebugData(pe: []const u8, headers: Headers): PePodList<AddressRange>!PeRangeErr {
    const directory = findDirectory(headers, IMAGE_DIRECTORY_ENTRY_DEBUG) ?? return PePodList<AddressRange>.init();
    const extent = findFileRange(headers, pe_unwind.directoryAddresses(directory)) ?? return error.MalformedHeaders;
    let ranges = PePodList<AddressRange>.init();
    const region = pe[extent.start..extent.end];
    let off: usize = 0;
    while (off + DEBUG_DIRECTORY_ENTRY_SIZE <= region.len) : (off += DEBUG_DIRECTORY_ENTRY_SIZE) {
        const entry = region[off..off + DEBUG_DIRECTORY_ENTRY_SIZE];
        const size = u32At(entry, DEBUG_ENTRY_SIZE_OF_DATA);
        if (size == 0) continue;
        const address = u32At(entry, DEBUG_ENTRY_ADDRESS_OF_RAW_DATA);
        const data = pe_unwind.widenAddressRange(address, size);
        if (address == 0 || findFileRange(headers, data) == null) return error.MalformedHeaders;
        ranges.push(data);
    }
    return ranges;
}

fn partitionPointEndLe(cuts: []const AddressRange, start: u64): usize {
    let lo: usize = 0;
    let hi: usize = cuts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (cuts[mid].end <= start) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

fn partitionPointStartLt(cuts: []const AddressRange, end: u64): usize {
    let lo: usize = 0;
    let hi: usize = cuts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (cuts[mid].start < end) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

fn overlapsCut(range: AddressRange, cuts: []const AddressRange): bool {
    const index = partitionPointEndLe(cuts, range.start);
    return index < cuts.len && cuts[index].start < range.end;
}
fn isAddressInCut(address: u32, cuts: []const AddressRange): bool {
    return overlapsCut(pe_unwind.widenAddressRange(address, 1), cuts);
}

fn findRequiredRanges(pe: []const u8, headers: Headers): PePodList<AddressRange>!PeRangeErr {
    let required = collectDebugData(pe, headers)?;
    required.push(pe_unwind.widenAddressRange(headers.optional.address_of_entry_point, 1));
    let index: usize = 0;
    while (index < 16) : (index += 1) {
        if (index == IMAGE_DIRECTORY_ENTRY_SECURITY) continue;
        if (dir := findDirectory(headers, index)) required.push(pe_unwind.directoryAddresses(dir));
    }
    return required;
}

fn isHole(section: SectionHeader): bool {
    return std.mem.eql(u8, section.name[0..8], REMOVED_SECTION_NAME[0..8]) && section.size_of_raw_data == 0;
}
fn goesOnOverHoles(section: SectionHeader, headers: Headers): bool {
    return canBeCut(section) && (section.characteristics & IMAGE_SCN_MEM_EXECUTE) == 0 && !isFunctionTable(section, headers);
}
fn findHole(section: SectionHeader, headers: Headers): AddressRange? {
    const whole = pe_unwind.widenAddressRange(section.virtual_address, pe_unwind.effectiveVirtualSize(section));
    if (isHole(section)) return whole;
    const end = AddressRange{ start: mappedAddresses(section).end, end: whole.end };
    const alignment: u64 = @intCast(headers.optional.section_alignment);
    const is_cut = !end.isEmpty() && alignment > 0 && (end.start % alignment) == 0;
    if (is_cut && goesOnOverHoles(section, headers)) return end;
    return null;
}

fn findCuttableSpans(pe: []const u8, headers: Headers): PePodList<CuttableSpanInfo>!PeRangeErr {
    const req_raw = findRequiredRanges(pe, headers)?;
    const required = mergeRanges(move req_raw);
    const sections = headers.sections.slice();
    const alignment = headers.optional.section_alignment;
    let spans = PePodList<CuttableSpanInfo>.init();

    let index: usize = 0;
    while (index < sections.len) : (index += 1) {
        const section = sections[index];
        if (!canBeCut(section)) continue;
        const mapped = mappedAddresses(section);
        const pages: u64 = @intCast(alignUpPe(pe_unwind.effectiveVirtualSize(section), alignment)?);
        const is_behind_hole = index > 0 && isHole(sections[index - 1]);
        const is_next_hole = (index + 1) < sections.len && isHole(sections[index + 1]);
        const goes_on = goesOnOverHoles(section, headers);

        let saved_in_span: usize = 0;
        let saved_at_start: usize = 0;
        let saved_at_end: usize = 0;
        let end: u64 = 0;
        if (goes_on) {
            const prev_goes = index > 0 && goesOnOverStart(sections[index - 1], section, headers);
            saved_in_span = SLOTS_FOR_A_CUT - SLOTS_FOR_A_CUT_IN_DATA;
            saved_at_start = if (is_behind_hole || prev_goes) 1 else 0;
            saved_at_end = 1;
            end = mapped.end;
        } else {
            const start_bonus: usize = if (is_behind_hole) 1 else 0;
            const end_bonus: usize = if (is_next_hole) 1 else 0;
            saved_at_start = 1 + start_bonus;
            saved_at_end = 1 + end_bonus;
            end = mapped.start + pages;
        }

        const sub = subtractCuts(mapped, required.slice());
        for (span of sub.slice()) {
            spans.push(CuttableSpanInfo{
                span: span,
                saved_in_span: saved_in_span,
                saved_at_start: if (span.start == mapped.start) saved_at_start else 0,
                saved_at_end: if (span.end == end) saved_at_end else 0,
            });
        }
    }
    return spans;
}

fn goesOnOverStart(first: SectionHeader, second: SectionHeader, headers: Headers): bool {
    return !isHole(first) && arePiecesOfOneSection(first, second) && findHole(first, headers) != null;
}

fn joinHolesThatTouch(sections: *NewSectionList) {
    if (sections.len() < 2) return;
    let write_idx: usize = 0;
    let read_idx: usize = 1;
    while (read_idx < sections.len()) : (read_idx += 1) {
        let items = sections.sliceMut();
        const touch = isHole(items[write_idx].header) &&
            isHole(items[read_idx].header) &&
            items[write_idx].header.virtual_address + items[write_idx].header.virtual_size ==
                items[read_idx].header.virtual_address;
        if (touch) {
            items[write_idx].header.virtual_size += items[read_idx].header.virtual_size;
            items[read_idx].parts.~init();
        } else {
            write_idx += 1;
            if (write_idx != read_idx) unsafe { sections.ptr[write_idx] = sections.ptr[read_idx]; }
        }
    }
    sections.len_val = write_idx + 1;
}

fn canBeCut(section: SectionHeader): bool {
    return section.size_of_raw_data > 0 && (section.characteristics & IMAGE_SCN_MEM_WRITE) == 0;
}
fn arePiecesOfOneSection(first: SectionHeader, second: SectionHeader): bool {
    return std.mem.eql(u8, first.name[0..8], second.name[0..8]) && first.characteristics == second.characteristics;
}
fn canEndAtACut(section: SectionHeader, headers: Headers): bool {
    const alignment = headers.optional.section_alignment;
    return (canBeCut(section) && alignment > 0 && (section.virtual_size % alignment) == 0) || isFunctionTable(section, headers);
}
fn isFoundByName(section: SectionHeader): bool { return std.mem.eql(u8, section.name[0..4], ".bun"); }

fn takeIn(section: *NewSection, move next_in: NewSection) {
    const next = move next_in;
    const offset: usize = @intCast(next.header.virtual_address - section.header.virtual_address);
    section.header.virtual_size = @as(u32, @intCast(offset)) + pe_unwind.effectiveVirtualSize(next.header);
    section.header.size_of_raw_data = @as(u32, @intCast(offset)) + next.header.size_of_raw_data;
    for (part of next.parts.slice()) {
        section.parts.push(SectionPart{ offset: offset + part.offset, source: part.source });
    }
}

fn canHoleBeFilled(hole: SectionHeader, stay_cut: []const AddressRange): bool {
    return isHole(hole) && !overlapsCut(pe_unwind.widenAddressRange(hole.virtual_address, hole.virtual_size), stay_cut);
}

fn joinPiecesOverHoles(
    move pieces_in: NewSectionList,
    headers: Headers,
    stay_cut: []const AddressRange,
): NewSectionList!PeRangeErr {
    let pieces = move pieces_in;
    let joined = NewSectionList.initCapacity(pieces.len());
    let last_ended_with_hole = false;

    while (pieces.len() > 0) {
        let piece = pieces.removeAt(0);
        const follows = last_ended_with_hole;
        let ends_with_hole = false;
        if (!isHole(piece.header)) {
            if (hole := findHole(piece.header, headers)) ends_with_hole = !overlapsCut(hole, stay_cut);
        }
        last_ended_with_hole = ends_with_hole;
        if (last_ended_with_hole) {
            piece.header.size_of_raw_data = alignUpPe(pe_unwind.effectiveVirtualSize(piece.header), headers.optional.file_alignment)?;
        }

        const merge_with_prev = follows && joined.len() > 0 &&
            arePiecesOfOneSection(joined.slice()[joined.len() - 1].header, piece.header);
        if (merge_with_prev) {
            let last = &joined.sliceMut()[joined.len() - 1];
            takeIn(last, move piece);
        } else {
            const is_behind_hole = joined.len() > 0 && canHoleBeFilled(joined.slice()[joined.len() - 1].header, stay_cut);
            const has_in_front = joined.len() >= 2;
            const is_inside = has_in_front &&
                canBeCut(joined.slice()[joined.len() - 2].header) &&
                arePiecesOfOneSection(joined.slice()[joined.len() - 2].header, piece.header);
            const is_beginning = !isFoundByName(piece.header) &&
                !(has_in_front && canEndAtACut(joined.slice()[joined.len() - 2].header, headers));
            if (!is_behind_hole || !canBeCut(piece.header) || (!is_inside && !is_beginning)) {
                joined.push(move piece);
            } else {
                const hole_opt = joined.pop();
                if (hole_opt != null) {
                    const hole = hole_opt.?;
                    if (!is_inside) {
                        let synth_hdr = piece.header;
                        synth_hdr.virtual_address = hole.header.virtual_address;
                        synth_hdr.virtual_size = 0;
                        synth_hdr.size_of_raw_data = 0;
                        joined.push(NewSection{ header: synth_hdr, parts: PePodList<SectionPart>.init() });
                    }
                    if (joined.len() > 0) {
                        let last_sec = &joined.sliceMut()[joined.len() - 1];
                        takeIn(last_sec, move piece);
                    } else {
                        joined.push(move piece);
                    }
                } else {
                    joined.push(move piece);
                }
            }
        }
    }
    return joined;
}

fn checkCuts(pe: []const u8, headers: Headers, cuts: []const AddressRange): void!PeRangeErr {
    const required = findRequiredRanges(pe, headers)?;
    for (range of required.slice()) {
        if (overlapsCut(range, cuts)) return error.CutHoldsHeaders;
    }
}

fn sortNewSectionsByAddr(sections: []NewSection) {
    let i: usize = 1;
    while (i < sections.len) : (i += 1) {
        const key_addr = sections[i].header.virtual_address;
        let j = i;
        while (j > 0 && sections[j - 1].header.virtual_address > key_addr) {
            const tmp = sections[j];
            sections[j] = sections[j - 1];
            sections[j - 1] = tmp;
            j -= 1;
        }
    }
}

fn createNewSections(headers: Headers, cuts: []const AddressRange): NewSectionList!PeRangeErr {
    const file_alignment = headers.optional.file_alignment;
    const secs = headers.sections.slice();
    let new_sections = NewSectionList.initCapacity(secs.len + 2 * cuts.len);

    let index: usize = 0;
    while (index < secs.len) : (index += 1) {
        const section = secs[index];
        const range = pe_unwind.widenAddressRange(section.virtual_address, pe_unwind.effectiveVirtualSize(section));
        const first_cut = partitionPointEndLe(cuts, range.start);
        const cut_count = partitionPointStartLt(cuts[first_cut..], range.end);
        const section_cuts = cuts[first_cut..first_cut + cut_count];
        if (section_cuts.len == 0) {
            const start: usize = @intCast(section.pointer_to_raw_data);
            let parts = PePodList<SectionPart>.initCapacity(1);
            parts.push(SectionPart{
                offset: 0,
                source: ByteRange{ start: start, end: start + @as(usize, @intCast(section.size_of_raw_data)) },
            });
            new_sections.push(NewSection{ header: section, parts: move parts });
            continue;
        }

        let raw_holes = PePodList<AddressRange>.initCapacity(section_cuts.len + 1);
        for (c of section_cuts) { raw_holes.push(c); }
        if (!isHole(section)) {
            if (cut_before := findHole(section, headers)) raw_holes.push(cut_before);
        }
        const holes = mergeRanges(move raw_holes);
        let pieces = NewSectionList.initCapacity(2 * holes.len() + 1);
        const retained_list = subtractCuts(range, holes.slice());
        for (piece of retained_list.slice()) { pieces.push(createRetainedPiece(section, piece, file_alignment)?); }
        for (hole of holes.slice()) { pieces.push(createRemovedSection(hole)?); }
        sortNewSectionsByAddr(pieces.sliceMut());

        if (goesOnOverHoles(section, headers)) {
            const is_taken_in = pieces.len() > 0 && isHole(pieces.slice()[0].header) &&
                index > 0 && goesOnOverStart(secs[index - 1], section, headers);
            if (is_taken_in && new_sections.len() > 0) {
                const first_hole = pieces.removeAt(0);
                let last = &new_sections.sliceMut()[new_sections.len() - 1];
                goOnOver(last, first_hole);
            }
            if (pieces.len() >= 2) {
                let w: usize = 0;
                let r: usize = 1;
                while (r < pieces.len()) : (r += 1) {
                    let ps = pieces.sliceMut();
                    if (isHole(ps[r].header)) {
                        goOnOver(&ps[w], ps[r]);
                        ps[r].parts.~init();
                    } else {
                        w += 1;
                        if (w != r) unsafe { pieces.ptr[w] = pieces.ptr[r]; }
                    }
                }
                pieces.len_val = w + 1;
            }
        }
        new_sections.appendAll(*pieces);
    }

    joinHolesThatTouch(*new_sections);
    const kept_slots = slotsKeptForAProgram(secs);
    const max_sections = std.math.clamp(secs.len + kept_slots, MAX_SECTIONS_FOR_DETOURS, MAX_SECTIONS);
    if (new_sections.len() + kept_slots > max_sections) return error.TooManyCuts;
    return new_sections;
}

fn goOnOver(section: *NewSection, hole: NewSection) {
    const end = hole.header.virtual_address + hole.header.virtual_size;
    section.header.virtual_size = end - section.header.virtual_address;
}

fn createRetainedPiece(section: SectionHeader, piece: AddressRange, file_alignment: u32): NewSection!PeRangeErr {
    const address = toU32(piece.start)?;
    const size = toU32(piece.len())?;
    const section_offset = address - section.virtual_address;
    const raw_size = @min(section.size_of_raw_data -| section_offset, alignUpPe(size, file_alignment)?);
    const start = @as(usize, @intCast(section.pointer_to_raw_data)) + @as(usize, @intCast(section_offset));
    let header = section;
    header.virtual_size = size;
    header.virtual_address = address;
    header.size_of_raw_data = raw_size;
    let parts = PePodList<SectionPart>.initCapacity(1);
    parts.push(SectionPart{ offset: 0, source: ByteRange{ start: start, end: start + @as(usize, @intCast(raw_size)) } });
    return NewSection{ header: header, parts: move parts };
}

fn createRemovedSection(cut: AddressRange): NewSection!PeRangeErr {
    const header = SectionHeader{
        name: REMOVED_SECTION_NAME,
        virtual_size: toU32(cut.len())?,
        virtual_address: toU32(cut.start)?,
        size_of_raw_data: 0,
        pointer_to_raw_data: 0,
        pointer_to_relocations: 0,
        pointer_to_line_numbers: 0,
        number_of_relocations: 0,
        number_of_line_numbers: 0,
        characteristics: IMAGE_SCN_CNT_UNINITIALIZED_DATA | IMAGE_SCN_MEM_READ,
    };
    return NewSection{ header: header, parts: PePodList<SectionPart>.init() };
}

fn findRelocationFileRange(headers: Headers): ByteRange?!PeRangeErr {
    const directory = findDirectory(headers, IMAGE_DIRECTORY_ENTRY_BASERELOC) ?? return null;
    const range = findFileRange(headers, pe_unwind.directoryAddresses(directory)) ?? return error.InvalidPEFile;
    return range;
}

fn readRelocationBlock(blocks: []const u8, offset: usize): RelocationBlock!PeRangeErr {
    const remaining = blocks.len - offset;
    if (remaining < RELOCATION_BLOCK_HEADER_SIZE) return error.InvalidPEFile;
    const page_address = u32At(blocks, offset);
    const size: usize = @intCast(u32At(blocks, offset + 4));
    if (size < RELOCATION_BLOCK_HEADER_SIZE || (size % 4) != 0 || size > remaining) return error.InvalidPEFile;
    return RelocationBlock{ page_address: page_address, size: size };
}

fn checkRelocationBlocks(pe: []const u8, headers: Headers): void!PeRangeErr {
    const extent_opt = findRelocationFileRange(headers)?;
    if (extent := extent_opt) {
        const blocks = pe[extent.start..extent.end];
        let offset: usize = 0;
        while (offset < blocks.len) {
            const blk = readRelocationBlock(blocks, offset)?;
            offset += blk.size;
        }
    }
}

fn removeRelocations(pe: []u8, headers: *Headers, cuts: []const AddressRange, fills: []const Fill): void!PeRangeErr {
    const extent_opt = findRelocationFileRange(headers.*)?;
    if (extent := extent_opt) {
        let raw_removed = PePodList<AddressRange>.initCapacity(fills.len + cuts.len);
        for (f of fills) { raw_removed.push(f.range); }
        for (c of cuts) { raw_removed.push(c); }
        const removed = mergeRanges(move raw_removed);
        const retained_size = compactRelocationBlocks(pe[extent.start..extent.end], cuts, removed.slice())?;
        headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_BASERELOC].size = @intCast(retained_size);
    }
}

fn compactRelocationBlocks(blocks: []u8, cuts: []const AddressRange, removed: []const AddressRange): usize!PeRangeErr {
    let read_offset: usize = 0;
    let write_offset: usize = 0;
    while (read_offset < blocks.len) {
        const block = readRelocationBlock(blocks, read_offset)?;
        if (!isAddressInCut(block.page_address, cuts)) {
            if (write_offset != read_offset) {
                let i: usize = 0;
                while (i < block.size) : (i += 1) { blocks[write_offset + i] = blocks[read_offset + i]; }
            }
            write_offset += compactRelocationBlock(blocks[write_offset..write_offset + block.size], block.page_address, removed);
        }
        read_offset += block.size;
    }
    @memset(blocks[write_offset..], 0);
    return write_offset;
}

fn isRelocEntryRemoved(entry_val: u16, page: u32, removed: []const AddressRange): bool {
    if ((entry_val >> RELOCATION_OFFSET_BITS) != IMAGE_REL_BASED_DIR64) return false;
    const offset: u64 = @intCast(entry_val & ((@as(u16, 1) << RELOCATION_OFFSET_BITS) - 1));
    const start = @as(u64, page) + offset;
    const end = start + @as(u64, @sizeOf(u64));
    const index = partitionPointEndLe(removed, start);
    return index < removed.len && removed[index].contains(AddressRange{ start: start, end: end });
}

fn compactRelocationBlock(block: []u8, page: u32, removed: []const AddressRange): usize {
    const size = block.len;
    let entries_bytes = block[RELOCATION_BLOCK_HEADER_SIZE..];
    const entry_count = entries_bytes.len / RELOCATION_SIZE;

    let any_removed = false;
    let i: usize = 0;
    while (i < entry_count) : (i += 1) {
        const off = i * RELOCATION_SIZE;
        const val = std.mem.readInt(u16, entries_bytes[off..off + 2][0..2], .little);
        if (isRelocEntryRemoved(val, page, removed)) { any_removed = true; break; }
    }
    if (!any_removed) return size;

    let count: usize = 0;
    let idx: usize = 0;
    while (idx < entry_count) : (idx += 1) {
        const off = idx * RELOCATION_SIZE;
        const val = std.mem.readInt(u16, entries_bytes[off..off + 2][0..2], .little);
        if ((val >> RELOCATION_OFFSET_BITS) != IMAGE_REL_BASED_ABSOLUTE && !isRelocEntryRemoved(val, page, removed)) {
            const dst_off = count * RELOCATION_SIZE;
            entries_bytes[dst_off] = entries_bytes[off];
            entries_bytes[dst_off + 1] = entries_bytes[off + 1];
            count += 1;
        }
    }
    if (count == 0) return 0;

    @memset(entries_bytes[count * RELOCATION_SIZE..], 0);
    const new_size = RELOCATION_BLOCK_HEADER_SIZE + ((count + 1) & ~@as(usize, 1)) * RELOCATION_SIZE;
    writeU32At(block, @sizeOf(u32), @intCast(new_size));
    return new_size;
}

pub fn findFunctionTable(headers: Headers): FunctionTable?!PeRangeErr {
    const directory = findDirectory(headers, IMAGE_DIRECTORY_ENTRY_EXCEPTION) ?? return null;
    const arch = architectureOf(headers) catch return null;
    const file_range = findFileRange(headers, pe_unwind.directoryAddresses(directory)) ?? return error.InvalidPEFile;
    if ((file_range.len() % pe_unwind.functionEntrySize(arch)) != 0) return error.InvalidPEFile;
    return FunctionTable{ file_range: file_range, architecture: arch };
}

fn isFunctionTable(section: SectionHeader, headers: Headers): bool {
    if (directory := findDirectory(headers, IMAGE_DIRECTORY_ENTRY_EXCEPTION)) {
        return directory.virtual_address == section.virtual_address &&
            directory.size == pe_unwind.effectiveVirtualSize(section);
    }
    return false;
}

fn removeFunctionEntries(pe: []u8, headers: *Headers, new_sections: *NewSectionList, fills: []const Fill): void!PeRangeErr {
    const table_opt = findFunctionTable(headers.*)?;
    if (table := table_opt) {
        let raw_removed = PePodList<AddressRange>.initCapacity(new_sections.len() + fills.len);
        for (sec of new_sections.slice()) {
            if (hole := findHole(sec.header, headers.*)) raw_removed.push(hole);
        }
        for (f of fills) { raw_removed.push(f.range); }
        const removed = mergeRanges(move raw_removed);
        const entries = pe[table.file_range.start..table.file_range.end];
        const retained_size: u32 = @intCast(compactFunctionEntries(entries, table.architecture, removed.slice()));
        endSectionOfFunctionTable(headers.*, new_sections, retained_size)?;
        headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION].size = retained_size;
        if (retained_size == 0) headers.optional.data_directories[IMAGE_DIRECTORY_ENTRY_EXCEPTION].virtual_address = 0;
    }
}

fn compactFunctionEntries(entries: []u8, arch: Architecture, removed: []const AddressRange): usize {
    const entry_size = pe_unwind.functionEntrySize(arch);
    let write_offset: usize = 0;
    let read_offset: usize = 0;
    while (read_offset + entry_size <= entries.len) : (read_offset += entry_size) {
        const function_rva = u32At(entries, read_offset);
        const record_rva = u32At(entries, read_offset + entry_size - 4);
        const is_packed = arch == .Aarch64 && (record_rva & ARM64_PACKED_RECORD_FLAGS) != 0;
        const is_removed = isAddressInCut(function_rva, removed) || (!is_packed && isAddressInCut(record_rva, removed));
        if (!is_removed) {
            if (write_offset != read_offset) {
                let k: usize = 0;
                while (k < entry_size) : (k += 1) { entries[write_offset + k] = entries[read_offset + k]; }
            }
            write_offset += entry_size;
        }
    }
    @memset(entries[write_offset..], 0);
    return write_offset;
}

fn endSectionOfFunctionTable(headers: Headers, new_sections: *NewSectionList, retained_size: u32): void!PeRangeErr {
    const secs = new_sections.slice();
    let found_idx: usize? = null;
    let i: usize = 0;
    while (i < secs.len) : (i += 1) {
        if (isFunctionTable(secs[i].header, headers)) { found_idx = i; break; }
    }
    const index = found_idx ?? return;
    const section = secs[index].header;
    const alignment = headers.optional.section_alignment;
    const ret_end = pe_unwind.widenAddressRange(section.virtual_address, alignUpPe(retained_size, alignment)?).end;
    const full_end = pe_unwind.widenAddressRange(section.virtual_address, alignUpPe(pe_unwind.effectiveVirtualSize(section), alignment)?).end;
    const given_up = AddressRange{ start: ret_end, end: full_end };

    let pieces = NewSectionList.initCapacity(2);
    if (retained_size > 0) {
        pieces.push(createRetainedPiece(section, pe_unwind.widenAddressRange(section.virtual_address, retained_size), headers.optional.file_alignment)?);
    }
    if (!given_up.isEmpty()) pieces.push(createRemovedSection(given_up)?);
    const is_in_front_of_hole = (index + 1) < secs.len && isHole(secs[index + 1].header);
    if (pieces.len() > 1 && !is_in_front_of_hole && countFreeSlots(headers, new_sections.len()) == 0) return;
    new_sections.spliceSingle(index, *pieces);
    joinHolesThatTouch(new_sections);
}

fn slotsKeptForTheEndOfTheFunctionTable(headers: Headers): usize {
    const sections = headers.sections.slice();
    let found_idx: usize? = null;
    let i: usize = 0;
    while (i < sections.len) : (i += 1) {
        if (isFunctionTable(sections[i], headers)) { found_idx = i; break; }
    }
    const index = found_idx ?? return 0;
    const has_pages = pe_unwind.effectiveVirtualSize(sections[index]) > headers.optional.section_alignment;
    const next_is_hole = (index + 1) < sections.len && isHole(sections[index + 1]);
    return if (has_pages && !next_is_hole) 1 else 0;
}

fn countFreeSlots(headers: Headers, section_count: usize): usize {
    const secs = headers.sections.slice();
    const room_end: usize = if (secs.len > 0) @intCast(secs[0].virtual_address) else 0;
    const room = room_end -| headers.layout.section_headers_offset;
    const slots = @min(MAX_SECTIONS_FOR_DETOURS, room / @sizeOf(SectionHeader));
    return slots -| (section_count + slotsKeptForAProgram(secs));
}

fn isPayloadSection(section: SectionHeader): bool { return std.mem.eql(u8, section.name[0..5], ".bun\x00"); }
fn slotsKeptForAProgram(sections: []const SectionHeader): usize {
    for (s of sections) { if (isPayloadSection(s)) return 0; }
    return 1;
}

fn computeSizeOfHeaders(headers: Headers, slot_count: usize): u32!PeRangeErr {
    const table_end = toU32(@as(u64, @intCast(headers.layout.section_headers_offset + @sizeOf(SectionHeader) * slot_count)))?;
    const size_of_headers = @max(alignUpPe(table_end, headers.optional.file_alignment)?, headers.optional.size_of_headers);
    const secs = headers.sections.slice();
    if (secs.len > 0 && size_of_headers <= secs[0].virtual_address) return size_of_headers;
    return error.HeaderRoomExhausted;
}

fn assignRawDataPointers(new_sections: []NewSection, size_of_headers: u32, file_alignment: u32): u32!PeRangeErr {
    let file_end = size_of_headers;
    for (*section of new_sections) {
        const raw_size = section.header.size_of_raw_data;
        if (raw_size == 0) { section.header.pointer_to_raw_data = 0; continue; }
        const start = alignUpPe(file_end, file_alignment)?;
        section.header.pointer_to_raw_data = start;
        const sum = @addWithOverflow(start, raw_size);
        if (sum[1] != 0) return error.Overflow;
        file_end = sum[0];
    }
    return file_end;
}

fn writeImage(pe: []const u8, headers: Headers, new_sections: []NewSection, size_of_headers: u32): PeByteBuf!PeRangeErr {
    const layout = headers.layout;
    const file_size = assignRawDataPointers(new_sections, size_of_headers, headers.optional.file_alignment)?;

    let bytes = PeByteBuf.initCapacity(@intCast(file_size));
    bytes.resize(@intCast(file_size), 0);
    const dst = bytes.sliceMut();
    const table_offset = layout.section_headers_offset;
    @memcpy(dst[0..table_offset], pe[0..table_offset]);

    let index: usize = 0;
    while (index < new_sections.len) : (index += 1) {
        const sec = new_sections[index];
        writePodAt(SectionHeader, dst, table_offset + index * @sizeOf(SectionHeader), sec.header);
        for (part of sec.parts.slice()) {
            const plen = part.source.len();
            if (plen == 0) continue;
            const start = @as(usize, @intCast(sec.header.pointer_to_raw_data)) + part.offset;
            @memcpy(dst[start..start + plen], pe[part.source.start..part.source.end]);
        }
    }

    let file_header = headers.file_header;
    file_header.number_of_sections = @intCast(new_sections.len);
    writePodAt(PEHeader, dst, layout.pe_header_offset, file_header);
    let optional = headers.optional;
    optional.size_of_headers = size_of_headers;
    writePodAt(OptionalHeader64, dst, layout.optional_header_offset, optional);
    return bytes;
}

fn fileOffsetOf(sections: []const NewSection, rva: u32): u32? {
    const address = pe_unwind.widenAddressRange(rva, 1);
    for (section of sections) {
        if (mappedAddresses(section.header).contains(address)) {
            return section.header.pointer_to_raw_data + (rva - section.header.virtual_address);
        }
    }
    return null;
}

fn updateDebugDirectory(bytes: []u8, headers: Headers, sections: []const NewSection): void!PeRangeErr {
    const directory = findDirectory(headers, IMAGE_DIRECTORY_ENTRY_DEBUG) ?? return;
    const start: usize = @intCast(fileOffsetOf(sections, directory.virtual_address) ?? return error.MalformedHeaders);
    const region = bytes[start..start + @as(usize, @intCast(directory.size))];
    let off: usize = 0;
    while (off + DEBUG_DIRECTORY_ENTRY_SIZE <= region.len) : (off += DEBUG_DIRECTORY_ENTRY_SIZE) {
        const entry = region[off..off + DEBUG_DIRECTORY_ENTRY_SIZE];
        if (u32At(entry, DEBUG_ENTRY_SIZE_OF_DATA) == 0) continue;
        const address = u32At(entry, DEBUG_ENTRY_ADDRESS_OF_RAW_DATA);
        const offset = fileOffsetOf(sections, address) ?? return error.MalformedHeaders;
        writeU32At(entry, DEBUG_ENTRY_POINTER_TO_RAW_DATA, offset);
    }
}

fn mergeRanges(move input: PePodList<AddressRange>): PePodList<AddressRange> {
    let list = move input;
    let items = list.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].start > key.start) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
    let merged = PePodList<AddressRange>.initCapacity(items.len);
    for (r of list.slice()) {
        if (r.isEmpty()) continue;
        const mlen = merged.len();
        if (mlen > 0) {
            let last = &merged.sliceMut()[mlen - 1];
            if (r.start <= last.end) { last.end = @max(last.end, r.end); continue; }
        }
        merged.push(r);
    }
    return merged;
}

fn subtractCuts(range: AddressRange, cuts: []const AddressRange): PePodList<AddressRange> {
    let out = PePodList<AddressRange>.init();
    if (range.isEmpty()) return out;
    let cursor = range.start;
    for (cut of cuts) {
        if (cut.end <= cursor) continue;
        if (cut.start >= range.end) break;
        if (cut.start > cursor) out.push(AddressRange{ start: cursor, end: cut.start });
        cursor = @max(cursor, cut.end);
        if (cursor >= range.end) break;
    }
    if (cursor < range.end) out.push(AddressRange{ start: cursor, end: range.end });
    return out;
}

fn readPodAt(comptime T: type, data: []const u8, offset: usize): T? {
    const size = @sizeOf(T);
    if (offset > data.len || data.len - offset < size) return null;
    let out: T = undefined;
    @memcpy(std.mem.asBytes(&out), data[offset..offset + size]);
    return out;
}

fn writePodAt(comptime T: type, dst: []u8, offset: usize, value: T) {
    const size = @sizeOf(T);
    if (offset > dst.len || dst.len - offset < size) return;
    @memcpy(dst[offset..offset + size], std.mem.asBytes(&value));
}
