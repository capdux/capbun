// Source: bun-v1.5.0 src/exe_format/macho_ranges.rs | Eco: standalone
//! Mach-O 64-bit virtual/file range analysis, payload splitting/joining, and
//! executable range compaction for `bun build --compile` trimming.

import bun from "bun";
import * as cut_model from "./cut_model.cp";
import * as macho_types from "./macho_types.cp";
import * as macho_fixups from "./macho_fixups.cp";

const AddressRange = cut_model.AddressRange;
const CutCapacity = cut_model.CutCapacity;
const CutModel = cut_model.CutModel;
const OwnedList = cut_model.OwnedList;
const CommandKind = macho_types.CommandKind;
const LC = macho_types.LC;
const LoadCommandIterator = macho_types.LoadCommandIterator;
const PROT = macho_types.PROT;
const DysymtabCmd = macho_types.dysymtab_command;
const LinkeditDataCmd = macho_types.linkedit_data_command;
const MachHeader64 = macho_types.mach_header_64;
const Nlist64 = macho_types.nlist_64;
const Section64 = macho_types.section_64;
const SegmentCmd64 = macho_types.segment_command_64;
const SymtabCmd = macho_types.symtab_command;
const SegmentPiece = macho_fixups.SegmentPiece;
const FixupByteBuf = macho_fixups.FixupByteBuf;

pub const CUT_ALIGNMENT: u64 = 0x4000;
const HEADER_SIZE: usize = @sizeOf(MachHeader64);
const SEGMENT_COMMAND_SIZE: usize = @sizeOf(SegmentCmd64);
const SECTION_SIZE: usize = @sizeOf(Section64);
const SYMBOL_SIZE: usize = @sizeOf(Nlist64);
const BYTES_PER_CUT: usize = SEGMENT_COMMAND_SIZE + SECTION_SIZE;
const MAX_SECTIONS: usize = 255;
const FIXUPS_GROWTH_ALIGNMENT: u64 = 16;
const SEGMENT_NAME_SIZE: usize = 16;
const SEG_LINKEDIT: []const u8 = "__LINKEDIT";
const SIG_PAGE_SIZE: u64 = 1 << 12;
const SIG_HASH_SIZE: usize = 32;
const SIG_IDENT_LEN: usize = 6;

pub err MachoRangeErr {
    UnrecognizedExecutable, MalformedHeaders, CutsNotSorted, CutNotAligned,
    TooManyCuts, CutNotFileBacked, CutHoldsHeaders, SectionCannotBeSplit,
    UnknownLoadCommand, UnsupportedFixups, HeaderRoomExhausted,
}

pub enum Architecture: u8 { X86_64 = 0, Aarch64 = 1 }
pub struct MappedSpan { addresses: AddressRange, file_offset: u64 }
pub struct U64Range { start: u64 = 0, end: u64 = 0, fn len(): u64 { return if (_.end > _.start) _.end - _.start else 0; } }
pub struct ByteRange { start: usize = 0, end: usize = 0, fn len(): usize { return if (_.end > _.start) _.end - _.start else 0; } }

/// Owned RAII resizable byte buffer matching Rust's `dyn ImageBytes`.
pub struct MachoImageBuf {
    ptr: [*]u8! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): MachoImageBuf { return MachoImageBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn initCapacity(cap: usize): MachoImageBuf { let b = MachoImageBuf.init(); if (cap > 0) b.reserve(cap); return b; }
    static fn fromSlice(src: []const u8): MachoImageBuf { let b = MachoImageBuf.initCapacity(src.len); b.extendFromSlice(src); return b; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 { if (_.len_val == 0) { let e: [0]u8 = undefined; return e[0..0]; } return unsafe { _.ptr[0.._.len_val] }; }
    fn sliceMut(*_): []u8 { if (_.len_val == 0) { let e: [0]u8 = undefined; return e[0..0]; } return unsafe { _.ptr[0.._.len_val] }; }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (nc < needed) { nc = @max(nc * 2, needed); }
        unsafe {
            const m = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(u8, nc)) else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], nc));
            _.ptr = m.ptr; _.cap_val = m.len;
        }
    }
    fn grow(*_, new_len: usize) { if (new_len > _.len_val) { _.reserve(new_len); unsafe { @memset(_.ptr[_.len_val..new_len], 0); } _.len_val = new_len; } }
    fn resize(*_, new_len: usize, fill_byte: u8) { if (new_len > _.len_val) { _.reserve(new_len); unsafe { @memset(_.ptr[_.len_val..new_len], fill_byte); } } _.len_val = new_len; }
    fn truncate(*_, new_len: usize) { if (new_len < _.len_val) _.len_val = new_len; }
    fn extendFromSlice(*_, src: []const u8) {
        if (src.len == 0) return;
        _.reserve(_.len_val + src.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + src.len], src); }
        _.len_val += src.len;
    }
    fn copyWithin(*_, src_start: usize, src_end: usize, dst_start: usize) {
        const count = src_end - src_start;
        if (count == 0 || src_start == dst_start) return;
        let data = _.sliceMut();
        if (dst_start < src_start) { let i: usize = 0; while (i < count) : (i += 1) { data[dst_start + i] = data[src_start + i]; } }
        else { let i: usize = count; while (i > 0) { i -= 1; data[dst_start + i] = data[src_start + i]; } }
    }
    ~init() { if (_.cap_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; } }
}

/// Owned RAII growable list for POD elements.
pub struct PodList<T> {
    ptr: [*]T! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): PodList<T> { return PodList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn initCapacity(cap: usize): PodList<T> { let l = PodList<T>.init(); if (cap > 0) l.reserve(cap); return l; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T { if (_.len_val == 0) { let e: [0]T = undefined; return e[0..0]; } return unsafe { _.ptr[0.._.len_val] }; }
    fn sliceMut(*_): []T { if (_.len_val == 0) { let e: [0]T = undefined; return e[0..0]; } return unsafe { _.ptr[0.._.len_val] }; }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (nc < needed) { nc = @max(nc * 2, needed); }
        unsafe {
            const m = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, nc)) else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], nc));
            _.ptr = m.ptr; _.cap_val = m.len;
        }
    }
    fn push(*_, item: T) { _.reserve(_.len_val + 1); unsafe { _.ptr[_.len_val] = item; } _.len_val += 1; }
    fn cloneFrom(*_, src: []const T) {
        _.len_val = 0;
        if (src.len == 0) return;
        _.reserve(src.len);
        unsafe { @memcpy(_.ptr[0..src.len], src); }
        _.len_val = src.len;
    }
    ~init() { if (_.cap_val > 0) { unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; } }
}

/// Owned RAII growable list for nested RAII elements (`T` must implement `~init()`).
struct RaiiList<T> {
    ptr: [*]T! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): RaiiList<T> { return RaiiList<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const T { if (_.len_val == 0) { let e: [0]T = undefined; return e[0..0]; } return unsafe { _.ptr[0.._.len_val] }; }
    fn sliceMut(*_): []T { if (_.len_val == 0) { let e: [0]T = undefined; return e[0..0]; } return unsafe { _.ptr[0.._.len_val] }; }
    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let nc: usize = if (_.cap_val == 0) 4 else _.cap_val;
        while (nc < needed) { nc = @max(nc * 2, needed); }
        unsafe {
            const m = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, nc)) else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], nc));
            _.ptr = m.ptr; _.cap_val = m.len;
        }
    }
    fn push(*_, move item: T) { _.reserve(_.len_val + 1); unsafe { _.ptr[_.len_val] = move item; } _.len_val += 1; }
    fn replace(*_, index: usize, move item: T) { unsafe { _.ptr[index].~init(); _.ptr[index] = move item; } }
    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0; while (i < _.len_val) : (i += 1) { unsafe { _.ptr[i].~init(); } }
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0; _.cap_val = 0;
        }
    }
}

struct CommandEntry { kind: CommandKind, range: ByteRange }
struct Segment { command: SegmentCmd64, sections: PodList<Section64>, first_ordinal: usize, ~init() { _.sections.~init(); } }
struct OrdinalSection { old_ordinal: usize, section: Section64 }
struct NewSegment { command: SegmentCmd64, sections: PodList<OrdinalSection>, ~init() { _.sections.~init(); } }
struct OrdinalPart { addr: u64, ordinal: u8 }

type SegmentList = RaiiList<Segment>;
type NewSegmentList = RaiiList<NewSegment>;
type NewSegmentGroups = RaiiList<NewSegmentList>;
type OrdinalPartList = PodList<OrdinalPart>;
type OrdinalTable = RaiiList<OrdinalPartList>;

struct Parsed {
    header: MachHeader64, commands: PodList<CommandEntry>, segments: SegmentList,
    header_room_end: usize, image_base: u64, linkedit: usize,
}
struct RemovedFileRanges {
    ranges: PodList<U64Range>,
    static fn init(move input: PodList<U64Range>): RemovedFileRanges!MachoRangeErr {
        let list = move input;
        let items = list.sliceMut();
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            let j = i;
            while (j > 0 && items[j - 1].start > key.start) { items[j] = items[j - 1]; j -= 1; }
            items[j] = key;
        }
        let prev_end: u64 = 0;
        for (r of list.slice()) {
            if (r.start > r.end || r.start < prev_end) return error.CutsNotSorted;
            prev_end = r.end;
        }
        return RemovedFileRanges{ ranges: move list };
    }
    fn moved(offset: u64): u64? {
        let shift: u64 = 0;
        for (r of _.ranges.slice()) {
            if (offset < r.start) break;
            if (offset < r.end) return null;
            shift += r.len();
        }
        return offset - shift;
    }
    fn movedFloor(offset: u64): u64 {
        let shift: u64 = 0;
        for (r of _.ranges.slice()) {
            if (offset <= r.start) break;
            if (offset < r.end) return r.start - shift;
            shift += r.len();
        }
        return offset - shift;
    }
    fn compact(image: *MachoImageBuf) {
        const rs = _.ranges.slice();
        if (rs.len == 0) return;
        let write_pos: usize = 0;
        let read_pos: usize = 0;
        for (r of rs) {
            const r_start: usize = @intCast(r.start);
            const r_end: usize = @intCast(r.end);
            if (r_start > read_pos) { image.copyWithin(read_pos, r_start, write_pos); write_pos += r_start - read_pos; }
            read_pos = r_end;
        }
        const total = image.len();
        if (read_pos < total) { image.copyWithin(read_pos, total, write_pos); write_pos += total - read_pos; }
        image.truncate(write_pos);
    }
}
struct FileOffsetMap {
    removed: RemovedFileRanges, old_linkedit: U64Range, old_fixups_end: u64, growth: u64,
    fn moveLinkeditOffset(offset: u64): u64!MachoRangeErr {
        const moved = _.removed.moved(offset) ?? return error.MalformedHeaders;
        return moved + @as(u64, if (offset >= _.old_fixups_end) _.growth else 0);
    }
    fn remap(offset: u32): u32!MachoRangeErr {
        if (offset == 0) return 0;
        * = findLinkeditBlob(_.old_linkedit, offset, 0)?;
        return toU32(_.moveLinkeditOffset(@as(u64, offset))?);
    }
}
pub enum OldSignature: u8 { Kept = 0, Replaced = 1 }
struct Plan {
    map: FileOffsetMap, old_symbols: ByteRange, new_ordinals: OrdinalTable,
    fixups: FixupByteBuf, signature: ByteRange, old_signature: OldSignature, headers: MachoImageBuf,
}

pub fn architecture(macho: []const u8): Architecture!MachoRangeErr {
    const hdr = readHeader(macho)?;
    if (hdr.cputype == macho_types.CPU_TYPE_X86_64) return .X86_64;
    if (hdr.cputype == macho_types.CPU_TYPE_ARM64) return .Aarch64;
    return error.UnrecognizedExecutable;
}

pub fn mappedSpans(macho: []const u8): PodList<MappedSpan>!MachoRangeErr {
    const parsed = parse(macho)?;
    let spans = PodList<MappedSpan>.initCapacity(parsed.linkedit);
    const segs = parsed.segments.slice();
    let i: usize = 0;
    while (i < parsed.linkedit) : (i += 1) {
        const addrs = fileBackedAddresses(segs[i].command);
        if (!addrs.isEmpty()) {
            spans.push(MappedSpan{ addresses: addrs, file_offset: segs[i].command.fileoff });
        }
    }
    return spans;
}

pub fn cutModel(macho: []const u8): CutModel {
    const parsed = parse(macho) catch return CutModel.withoutCuts(.MachO, CUT_ALIGNMENT, .HeadersUnreadable);
    const cap = computeCapacity(macho, parsed) catch return CutModel.withoutCuts(.MachO, CUT_ALIGNMENT, .HeadersUnreadable);
    switch (cap) {
        .Cuts => return CutModel{
            format: .MachO,
            alignment: CUT_ALIGNMENT,
            capacity: cap,
            cuttable_spans: findCuttableSpans(parsed),
            spans_cut_only_at_end: findReadOnlySegments(parsed),
            slot_costs: null,
        },
        .NoCuts reason => return CutModel.withoutCuts(.MachO, CUT_ALIGNMENT, reason),
    }
}

pub fn removeRanges(macho: *MachoImageBuf, cuts: []const AddressRange): void!MachoRangeErr {
    const parsed = parse(macho.slice())?;
    const plan = planRemoval(macho.slice(), parsed, cuts)?;
    applyPlan(macho, parsed.header_room_end, plan);
}

struct PayloadPart {
    segment: [SEGMENT_NAME_SIZE]u8,
    section: [SEGMENT_NAME_SIZE]u8,

    static fn init(segment: []const u8, section: []const u8): PayloadPart {
        return PayloadPart{ segment: padName(segment), section: padName(section) };
    }
    fn matches(seg: Segment): bool {
        if (!std.mem.eql(u8, seg.command.segname[0..SEGMENT_NAME_SIZE], _.segment[0..SEGMENT_NAME_SIZE])) return false;
        const sects = seg.sections.slice();
        return sects.len == 1 && std.mem.eql(u8, sects[0].sectname[0..SEGMENT_NAME_SIZE], _.section[0..SEGMENT_NAME_SIZE]);
    }
    fn find(segments: []const Segment): usize? {
        let i: usize = 0;
        while (i < segments.len) : (i += 1) { if (_.matches(segments[i])) return i; }
        return null;
    }
}

fn padName(name: []const u8): [SEGMENT_NAME_SIZE]u8 {
    let padded: [SEGMENT_NAME_SIZE]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    const n = @min(name.len, SEGMENT_NAME_SIZE);
    let idx: usize = 0;
    while (idx < n) : (idx += 1) { padded[idx] = name[idx]; }
    return padded;
}

fn createPayloadPart(base_cmd: SegmentCmd64, base_sect: Section64, ordinal: usize, part: PayloadPart, range: U64Range, access: macho_types.vm_prot_t, section_flags: u32): NewSegment!MachoRangeErr {
    let command = base_cmd;
    command.segname = part.segment;
    command.vmaddr += range.start;
    command.vmsize = range.end - range.start;
    command.fileoff += range.start;
    command.filesize = command.vmsize;
    command.initprot = access;
    command.maxprot = access;
    let section = base_sect;
    section.sectname = part.section;
    section.segname = part.segment;
    section.size = @min(section.size, range.end) - range.start;
    section.addr += range.start;
    section.offset = toU32(@as(u64, section.offset) + range.start)?;
    section.flags = (section.flags & ~macho_types.S_ATTR_SOME_INSTRUCTIONS) | section_flags;
    let sections = PodList<OrdinalSection>.initCapacity(1);
    sections.push(OrdinalSection{ old_ordinal: ordinal, section: section });
    return NewSegment{ command: command, sections: move sections };
}

/// Splits the payload's segment in front of `pages` and behind them.
pub fn splitPayload(macho: *MachoImageBuf, pages: U64Range, signature: OldSignature): void!MachoRangeErr {
    const payload_part = PayloadPart.init("__BUN", "__bun");
    const data_before = PayloadPart.init("__BUN", "__bun_data");
    const code_part = PayloadPart.init("__BUN_CODE", "__bun_code");
    const data_behind = PayloadPart.init("__BUN_DATA", "__bun_data");

    const parsed = parse(macho.slice())?;
    const index = payload_part.find(parsed.segments.slice()) ?? return error.MalformedHeaders;
    const seg = parsed.segments.slice()[index];
    const command = seg.command;
    const ordinal = seg.first_ordinal;
    const section = seg.sections.slice()[0];
    if (section.addr != command.vmaddr || command.filesize != command.vmsize) return error.MalformedHeaders;
    const is_code_last = pages.end == section.size;
    const code_end = if (is_code_last) command.vmsize else pages.end;
    const executable = PROT.READ | PROT.EXECUTE;

    let parts = NewSegmentList.init();
    parts.push(createPayloadPart(command, section, ordinal, data_before, U64Range{ start: 0, end: pages.start }, PROT.READ, 0)?);
    parts.push(createPayloadPart(command, section, ordinal, code_part, U64Range{ start: pages.start, end: code_end }, executable, macho_types.S_ATTR_SOME_INSTRUCTIONS)?);
    if (!is_code_last) {
        parts.push(createPayloadPart(command, section, ordinal, data_behind, U64Range{ start: code_end, end: command.vmsize }, PROT.READ, 0)?);
    }

    const removed = RemovedFileRanges.init(PodList<U64Range>.init())?;
    let empty_cuts: [0]AddressRange = undefined;
    let pieces = splitSegments(parsed, empty_cuts[0..0], removed)?;
    pieces.replace(index, move parts);
    const plan = planSegments(macho.slice(), parsed, move pieces, move removed, signature)?;
    applyPlan(macho, parsed.header_room_end, plan);
}

/// Undoes `splitPayload`.
pub fn joinPayload(macho: *MachoImageBuf, signature: OldSignature): void!MachoRangeErr {
    const payload_part = PayloadPart.init("__BUN", "__bun");
    const data_before = PayloadPart.init("__BUN", "__bun_data");
    const code_part = PayloadPart.init("__BUN_CODE", "__bun_code");
    const data_behind = PayloadPart.init("__BUN_DATA", "__bun_data");

    const parsed = parse(macho.slice())?;
    const segs = parsed.segments.slice();
    const index = data_before.find(segs) ?? return;
    const first = segs[index];
    let command = first.command;
    let section = first.sections.slice()[0];
    let part_count: usize = 1;
    let j: usize = index + 1;
    while (j < segs.len) : (j += 1) {
        const part = segs[j];
        const is_next = (code_part.matches(part) || data_behind.matches(part)) &&
            part.command.vmaddr == command.vmaddr + command.vmsize &&
            part.command.fileoff == command.fileoff + command.filesize;
        if (!is_next) break;
        command.vmsize += part.command.vmsize;
        command.filesize += part.command.filesize;
        section.size = sectionAddresses(part.sections.slice()[0]).end - section.addr;
        part_count += 1;
    }
    section.sectname = payload_part.section;

    const removed = RemovedFileRanges.init(PodList<U64Range>.init())?;
    let empty_cuts: [0]AddressRange = undefined;
    let pieces = splitSegments(parsed, empty_cuts[0..0], removed)?;
    let merged_sections = PodList<OrdinalSection>.initCapacity(1);
    merged_sections.push(OrdinalSection{ old_ordinal: first.first_ordinal, section: section });
    let merged_list = NewSegmentList.init();
    merged_list.push(NewSegment{ command: command, sections: move merged_sections });
    pieces.replace(index, move merged_list);
    let k: usize = index + 1;
    while (k < index + part_count) : (k += 1) {
        pieces.replace(k, NewSegmentList.init());
    }
    const plan = planSegments(macho.slice(), parsed, move pieces, move removed, signature)?;
    applyPlan(macho, parsed.header_room_end, plan);
}

fn computeCapacity(macho: []const u8, parsed: Parsed): CutCapacity!MachoRangeErr {
    let empty_cuts: [0]AddressRange = undefined;
    const _plan = planRemoval(macho, parsed, empty_cuts[0..0])?;
    const header_room = parsed.header_room_end - HEADER_SIZE - @as(usize, @intCast(parsed.header.sizeofcmds));
    const section_count = parsed.segments.slice()[parsed.linkedit].first_ordinal - 1;
    const free_ordinals = MAX_SECTIONS -| section_count;
    const free_slots = @min(free_ordinals, header_room / BYTES_PER_CUT);
    return CutCapacity.fromFreeSlots(free_slots);
}

fn findCuttableSpans(parsed: Parsed): OwnedList<AddressRange> {
    const segs = parsed.segments.slice()[0..parsed.linkedit];
    let required = PodList<AddressRange>.initCapacity(16);
    required.push(AddressRange{
        start: parsed.image_base,
        end: parsed.image_base +| @as(u64, @intCast(parsed.header_room_end)),
    });
    for (seg of segs) {
        for (sect of seg.sections.slice()) {
            if (sect.size > 0 && !canSplit(sect)) required.push(sectionAddresses(sect));
        }
    }
    const merged = mergeRanges(move required);
    let out = OwnedList<AddressRange>.init();
    for (seg of segs) {
        const sub = subtractCuts(fileBackedAddresses(seg.command), merged.slice());
        for (r of sub.slice()) { out.append(r); }
    }
    return out;
}

/// The kernel refuses an executable that has two segments with `SG_READ_ONLY`.
fn findReadOnlySegments(parsed: Parsed): OwnedList<AddressRange> {
    let out = OwnedList<AddressRange>.init();
    for (seg of parsed.segments.slice()[0..parsed.linkedit]) {
        if ((seg.command.flags & macho_types.SG_READ_ONLY) != 0) out.append(fileBackedAddresses(seg.command));
    }
    return out;
}

fn readHeader(macho: []const u8): MachHeader64!MachoRangeErr {
    if (macho.len < HEADER_SIZE) return error.UnrecognizedExecutable;
    const magic = readPodAt(u32, macho, 0) ?? return error.UnrecognizedExecutable;
    if (magic != macho_types.MH_MAGIC_64) return error.UnrecognizedExecutable;
    const header = readPodAt(MachHeader64, macho, 0) ?? return error.UnrecognizedExecutable;
    if (header.filetype != macho_types.MH_EXECUTE || @as(usize, @intCast(header.sizeofcmds)) > macho.len - HEADER_SIZE) return error.MalformedHeaders;
    return header;
}

fn parse(macho: []const u8): Parsed!MachoRangeErr {
    const header = readHeader(macho)?;
    const commands_end = HEADER_SIZE + @as(usize, @intCast(header.sizeofcmds));
    let commands = PodList<CommandEntry>.initCapacity(@intCast(header.ncmds));
    let segments = SegmentList.init();

    let iter = LoadCommandIterator.init(header.ncmds, macho[HEADER_SIZE..commands_end]);
    while (entry := iter.next()) {
        const start = HEADER_SIZE + entry.offset;
        const end = start + entry.data.len;
        const kind = macho_types.commandKind(entry.cmd());
        if (kind == .Segment) {
            const seg = readSegment(macho[start..end], @as(u64, @intCast(macho.len)), segments.slice())?;
            segments.push(move seg);
        }
        commands.push(CommandEntry{ kind: kind, range: ByteRange{ start: start, end: end } });
    }

    const segs_slice = segments.slice();
    let header_seg_idx: usize? = null;
    let idx: usize = 0;
    while (idx < segs_slice.len) : (idx += 1) {
        if (segs_slice[idx].command.fileoff == 0 && segs_slice[idx].command.filesize > 0) { header_seg_idx = idx; break; }
    }
    const hs_idx = header_seg_idx ?? return error.MalformedHeaders;
    const header_segment = segs_slice[hs_idx];
    const image_base = header_segment.command.vmaddr;
    let room_end_u64 = header_segment.command.filesize;
    for (sect of header_segment.sections.slice()) {
        if (sect.size > 0 && !isZeroFill(sect)) room_end_u64 = @min(room_end_u64, @as(u64, sect.offset));
    }
    const header_room_end: usize = @intCast(room_end_u64);

    if (segs_slice.len == 0) return error.MalformedHeaders;
    const linkedit = segs_slice.len - 1;
    let found_linkedit: usize? = null;
    let li: usize = 0;
    while (li < segs_slice.len) : (li += 1) {
        if (segNameEql(segs_slice[li].command, SEG_LINKEDIT)) { found_linkedit = li; break; }
    }
    if (commands.len() != @as(usize, @intCast(header.ncmds)) ||
        header_room_end < commands_end ||
        found_linkedit == null ||
        found_linkedit.? != linkedit ||
        segs_slice[linkedit].sections.len() != 0)
    {
        return error.MalformedHeaders;
    }

    return Parsed{
        header: header,
        commands: move commands,
        segments: move segments,
        header_room_end: header_room_end,
        image_base: image_base,
        linkedit: linkedit,
    };
}

fn readSegment(bytes: []const u8, file_size: u64, previous: []const Segment): Segment!MachoRangeErr {
    const command = readPodAt(SegmentCmd64, bytes, 0) ?? return error.MalformedHeaders;
    const sect_bytes = bytes[SEGMENT_COMMAND_SIZE..];
    if ((sect_bytes.len % SECTION_SIZE) != 0) return error.MalformedHeaders;
    const sect_count = sect_bytes.len / SECTION_SIZE;

    const file_end_add = @addWithOverflow(command.fileoff, command.filesize);
    const vm_end_add = @addWithOverflow(command.vmaddr, command.vmsize);
    let min_fileoff: u64 = 0;
    let pi: usize = previous.len;
    while (pi > 0) {
        pi -= 1;
        if (previous[pi].command.filesize > 0) {
            min_fileoff = previous[pi].command.fileoff + previous[pi].command.filesize;
            break;
        }
    }
    let min_vmaddr: u64 = 0;
    let first_ordinal: usize = 1;
    if (previous.len > 0) {
        const last = previous[previous.len - 1];
        min_vmaddr = vmAddresses(last.command).end;
        first_ordinal = last.first_ordinal + last.sections.len();
    }

    if (sect_count != @as(usize, @intCast(command.nsects)) ||
        file_end_add[1] != 0 || file_end_add[0] > file_size || vm_end_add[1] != 0 ||
        (command.filesize > command.vmsize && command.vmsize != 0) ||
        (command.filesize > 0 && command.fileoff < min_fileoff) ||
        command.vmaddr < min_vmaddr)
    {
        return error.MalformedHeaders;
    }

    let sections = PodList<Section64>.initCapacity(sect_count);
    let i: usize = 0;
    while (i < sect_count) : (i += 1) {
        const sect = readPodAt(Section64, sect_bytes, i * SECTION_SIZE) ?? return error.MalformedHeaders;
        checkSectionLayout(sect, command)?;
        sections.push(sect);
    }
    return Segment{ command: command, sections: move sections, first_ordinal: first_ordinal };
}

fn checkSectionLayout(section: Section64, segment: SegmentCmd64): void!MachoRangeErr {
    const addresses = addressRangeFromSize(section.addr, section.size)?;
    if (!vmAddresses(segment).contains(addresses)) return error.MalformedHeaders;
    if (addresses.isEmpty() || isZeroFill(section)) return;
    if (!fileBackedAddresses(segment).contains(addresses) ||
        @as(u64, section.offset) != segment.fileoff + (section.addr - segment.vmaddr))
    {
        return error.MalformedHeaders;
    }
}

fn vmAddresses(command: SegmentCmd64): AddressRange {
    return AddressRange{ start: command.vmaddr, end: command.vmaddr + command.vmsize };
}
fn fileBackedAddresses(command: SegmentCmd64): AddressRange {
    return AddressRange{ start: command.vmaddr, end: command.vmaddr + @min(command.filesize, command.vmsize) };
}
fn sectionAddresses(section: Section64): AddressRange {
    return AddressRange{ start: section.addr, end: section.addr + section.size };
}
fn isZeroFill(section: Section64): bool {
    const st = section.flags & macho_types.SECTION_TYPE;
    return st == macho_types.S_ZEROFILL || st == macho_types.S_GB_ZEROFILL || st == macho_types.S_THREAD_LOCAL_ZEROFILL;
}
fn canSplit(section: Section64): bool {
    const st = section.flags & macho_types.SECTION_TYPE;
    return st == macho_types.S_REGULAR || st == macho_types.S_CSTRING_LITERALS ||
        st == macho_types.S_4BYTE_LITERALS || st == macho_types.S_8BYTE_LITERALS || st == macho_types.S_16BYTE_LITERALS;
}
fn toU32(value: u64): u32!MachoRangeErr {
    if (value > std.math.maxInt(u32)) return error.MalformedHeaders;
    return @intCast(value);
}

fn findCommand(comptime T: type, macho: []const u8, parsed: Parsed, cmd: u32): T?!MachoRangeErr {
    let found: ByteRange? = null;
    for (entry of parsed.commands.slice()) {
        const tag = readPodAt(u32, macho, entry.range.start) ?? return error.MalformedHeaders;
        if (tag == cmd) {
            if (found != null) return error.MalformedHeaders;
            found = entry.range;
        }
    }
    if (r := found) {
        const val = readPodAt(T, macho[r.start..r.end], 0) ?? return error.MalformedHeaders;
        return val;
    }
    return null;
}

fn planRemoval(macho: []const u8, parsed: Parsed, cuts: []const AddressRange): Plan!MachoRangeErr {
    const removed = findRemovedFileRanges(parsed, cuts)?;
    let pieces = splitSegments(parsed, cuts, removed)?;
    return planSegments(macho, parsed, move pieces, move removed, .Replaced);
}

fn splitSegments(parsed: Parsed, cuts: []const AddressRange, removed: RemovedFileRanges): NewSegmentGroups!MachoRangeErr {
    let groups = NewSegmentGroups.init();
    for (seg of parsed.segments.slice()) {
        const split = splitSegment(seg, cuts, removed)?;
        groups.push(move split);
    }
    return groups;
}

fn planSegments(macho: []const u8, parsed: Parsed, move pieces_in: NewSegmentGroups, move removed: RemovedFileRanges, use_of_old_signature: OldSignature): Plan!MachoRangeErr {
    let pieces = move pieces_in;
    const linkedit_segment = parsed.segments.slice()[parsed.linkedit];
    const old_linkedit = U64Range{ start: linkedit_segment.command.fileoff, end: @as(u64, @intCast(macho.len)) };
    if (old_linkedit.start + linkedit_segment.command.filesize != old_linkedit.end) return error.MalformedHeaders;
    const new_ordinals = numberSections(linkedit_segment.first_ordinal, pieces.slice())?;
    let old_fixups: ByteRange? = null;
    const fixups_cmd_opt = findCommand(LinkeditDataCmd, macho, parsed, LC.DYLD_CHAINED_FIXUPS)?;
    if (fc := fixups_cmd_opt) old_fixups = findLinkeditBlob(old_linkedit, fc.dataoff, @intCast(fc.datasize))?;
    let old_signature: ByteRange? = null;
    const sig_cmd_opt = findCommand(LinkeditDataCmd, macho, parsed, LC.CODE_SIGNATURE)?;
    if (sc := sig_cmd_opt) old_signature = findLinkeditBlob(old_linkedit, sc.dataoff, @intCast(sc.datasize))?;
    let old_symbols = ByteRange{ start: 0, end: 0 };
    const sym_cmd_opt = findCommand(SymtabCmd, macho, parsed, LC.SYMTAB)?;
    if (st := sym_cmd_opt) {
        if (st.nsyms > 0) old_symbols = findLinkeditBlob(old_linkedit, st.symoff, SYMBOL_SIZE * @as(usize, @intCast(st.nsyms)))?;
    }
    let fixups = FixupByteBuf.init();
    let old_fixups_range = ByteRange{ start: macho.len, end: macho.len };
    if (old_f := old_fixups) {
        old_fixups_range = old_f;
        fixups = rebuildFixups(macho[old_f.start..old_f.end], parsed, pieces.slice())?;
    }
    const map = FileOffsetMap{
        removed: move removed, old_linkedit: old_linkedit,
        old_fixups_end: @intCast(old_fixups_range.end), growth: @intCast(fixups.len() - old_fixups_range.len()),
    };
    const signature = planSignature(map, old_signature, use_of_old_signature)?;
    let linkedit_group = pieces.sliceMut()[parsed.linkedit].sliceMut();
    linkedit_group[0].command.filesize = @as(u64, @intCast(signature.end)) - linkedit_group[0].command.fileoff;
    linkedit_group[0].command.vmsize = alignUpU64(linkedit_group[0].command.filesize, CUT_ALIGNMENT);
    const headers = writeHeaders(macho, parsed, pieces.slice(), map, signature.len())?;
    return Plan{
        map: move map, old_symbols: old_symbols, new_ordinals: move new_ordinals,
        fixups: move fixups, signature: signature, old_signature: use_of_old_signature, headers: move headers,
    };
}

fn findLinkeditBlob(linkedit: U64Range, offset: u32, size: usize): ByteRange!MachoRangeErr {
    const start_u64: u64 = @intCast(offset);
    const end_u64 = start_u64 + @as(u64, @intCast(size));
    if (start_u64 < linkedit.start || end_u64 > linkedit.end) return error.MalformedHeaders;
    return ByteRange{ start: @intCast(offset), end: @intCast(end_u64) };
}

fn computeSignatureSize(sig_off: u64): usize {
    const n_code_slots: usize = @intCast((sig_off + SIG_PAGE_SIZE - 1) / SIG_PAGE_SIZE);
    const cd_size = @sizeOf(macho_types.CodeDirectory) + SIG_IDENT_LEN + n_code_slots * SIG_HASH_SIZE;
    return @sizeOf(macho_types.SuperBlob) + @sizeOf(macho_types.BlobIndex) + cd_size;
}

fn planSignature(map: FileOffsetMap, old_signature: ByteRange?, use_of_old_signature: OldSignature): ByteRange!MachoRangeErr {
    const old_file_size = map.old_linkedit.end;
    if (old_sig := old_signature) {
        if (@as(u64, @intCast(old_sig.end)) != old_file_size) return error.MalformedHeaders;
        const start = map.moveLinkeditOffset(@as(u64, @intCast(old_sig.start)))?;
        const size: usize = switch (use_of_old_signature) {
            .Kept => old_sig.len(),
            .Replaced => computeSignatureSize(start),
        };
        const start_usize: usize = @intCast(start);
        return ByteRange{ start: start_usize, end: start_usize + size };
    } else {
        const new_file_size: usize = @intCast(map.moveLinkeditOffset(old_file_size)?);
        return ByteRange{ start: new_file_size, end: new_file_size };
    }
}

fn findRemovedFileRanges(parsed: Parsed, cuts: []const AddressRange): RemovedFileRanges!MachoRangeErr {
    let ranges = PodList<U64Range>.initCapacity(cuts.len);
    const segs = parsed.segments.slice()[0..parsed.linkedit];
    for (cut of cuts) {
        let found_cmd: SegmentCmd64? = null;
        for (seg of segs) {
            if (fileBackedAddresses(seg.command).contains(cut)) { found_cmd = seg.command; break; }
        }
        const cmd = found_cmd ?? return error.CutNotFileBacked;
        if ((cut.start -| parsed.image_base) < @as(u64, @intCast(parsed.header_room_end))) return error.CutHoldsHeaders;
        const start = cmd.fileoff + (cut.start - cmd.vmaddr);
        ranges.push(U64Range{ start: start, end: start + cut.len() });
    }
    return RemovedFileRanges.init(move ranges);
}

fn splitSegment(segment: Segment, cuts: []const AddressRange, removed: RemovedFileRanges): NewSegmentList!MachoRangeErr {
    const old = segment.command;
    const addresses = vmAddresses(old);
    for (sect of segment.sections.slice()) { checkSectionRemoval(sect, cuts)?; }
    let pieces = subtractCuts(addresses, cuts);
    if (addresses.isEmpty()) pieces.push(addresses);
    let new_segments = NewSegmentList.init();
    for (piece of pieces.slice()) {
        const sections = splitSections(segment, piece, removed)?;
        const offset_in_segment = piece.start - old.vmaddr;
        const remaining_file_size = old.filesize -| offset_in_segment;
        let command = old;
        command.cmdsize = @intCast(SEGMENT_COMMAND_SIZE + SECTION_SIZE * sections.len());
        command.nsects = @intCast(sections.len());
        command.vmaddr = piece.start;
        command.vmsize = piece.len();
        if (!addresses.isEmpty()) command.filesize = @min(remaining_file_size, piece.len());
        command.fileoff = removed.movedFloor(old.fileoff + @min(offset_in_segment, old.filesize));
        const name_len = macho_types.nameLen16(old.segname);
        command.segname = createPieceName(old.segname[0..name_len], new_segments.len());
        new_segments.push(NewSegment{ command: command, sections: move sections });
    }
    return new_segments;
}

fn checkSectionRemoval(section: Section64, cuts: []const AddressRange): void!MachoRangeErr {
    if (section.reloff != 0 || section.nreloc != 0) return error.MalformedHeaders;
    const addresses = sectionAddresses(section);
    let is_whole = addresses.isEmpty();
    if (!is_whole) {
        const remaining = subtractCuts(addresses, cuts);
        const rs = remaining.slice();
        is_whole = rs.len == 1 && rs[0].start == addresses.start && rs[0].end == addresses.end;
    }
    if (!is_whole && !canSplit(section)) return error.SectionCannotBeSplit;
}

fn splitSections(segment: Segment, piece: AddressRange, removed: RemovedFileRanges): PodList<OrdinalSection>!MachoRangeErr {
    let sections = PodList<OrdinalSection>.init();
    const old_sects = segment.sections.slice();
    let index: usize = 0;
    while (index < old_sects.len) : (index += 1) {
        const old = old_sects[index];
        const start = @max(old.addr, piece.start);
        const end = @min(sectionAddresses(old).end, piece.end);
        if (start > end || (start == end && old.size > 0)) continue;
        const old_offset = @as(u64, old.offset) +| (start - old.addr);
        let section = old;
        section.addr = start;
        section.size = end - start;
        section.offset = toU32(removed.movedFloor(old_offset))?;
        sections.push(OrdinalSection{ old_ordinal: segment.first_ordinal + index, section: section });
    }
    return sections;
}

fn numberSections(ordinal_end: usize, pieces: []const NewSegmentList): OrdinalTable!MachoRangeErr {
    let new_sections = PodList<OrdinalPart>.init();
    let new_ordinals = OrdinalTable.init();
    let k: usize = 0;
    while (k < ordinal_end) : (k += 1) { new_ordinals.push(OrdinalPartList.init()); }
    for (group of pieces) {
        for (piece of group.slice()) {
            for (os of piece.sections.slice()) {
                if (new_sections.len() == MAX_SECTIONS) return error.HeaderRoomExhausted;
                const part = OrdinalPart{ addr: os.section.addr, ordinal: @intCast(new_sections.len() + 1) };
                new_ordinals.sliceMut()[os.old_ordinal].push(part);
                new_sections.push(part);
            }
        }
    }
    for (*parts of new_ordinals.sliceMut()) {
        if (parts.len() == 0) parts.cloneFrom(new_sections.slice());
    }
    return new_ordinals;
}

fn rebuildFixups(old: []const u8, parsed: Parsed, pieces: []const NewSegmentList): FixupByteBuf!MachoRangeErr {
    let old_segments = PodList<AddressRange>.initCapacity(parsed.segments.len());
    for (seg of parsed.segments.slice()) { old_segments.push(vmAddresses(seg.command)); }
    let new_segments = PodList<SegmentPiece>.init();
    let old_index: usize = 0;
    while (old_index < pieces.len) : (old_index += 1) {
        const old_end = old_segments.slice()[old_index].end;
        for (piece of pieces[old_index].slice()) {
            const addrs = vmAddresses(piece.command);
            new_segments.push(SegmentPiece{
                old_index: old_index,
                addresses: AddressRange{ start: addrs.start, end: @min(addrs.end, old_end) },
            });
        }
    }
    let rebuilt = macho_fixups.rebuildChainedFixups(old, parsed.image_base, old_segments.slice(), new_segments.slice()) catch e => {
        if (e == error.CutNotAligned) return error.CutNotAligned;
        if (e == error.MalformedHeaders) return error.MalformedHeaders;
        return error.UnsupportedFixups;
    };
    const excess: u64 = @intCast(rebuilt.len() -| old.len);
    const growth: usize = @intCast(alignUpU64(excess, FIXUPS_GROWTH_ALIGNMENT));
    rebuilt.resize(old.len + growth, 0);
    return rebuilt;
}

fn writeHeaders(macho: []const u8, parsed: Parsed, pieces: []const NewSegmentList, map: FileOffsetMap, signature_size: usize): MachoImageBuf!MachoRangeErr {
    let header = parsed.header;
    header.ncmds = 0;
    let headers = MachoImageBuf.initCapacity(parsed.header_room_end);
    headers.resize(HEADER_SIZE, 0);
    let seg_cursor: usize = 0;
    for (entry of parsed.commands.slice()) {
        if (entry.kind == .Segment) {
            if (seg_cursor < pieces.len) {
                for (piece of pieces[seg_cursor].slice()) { appendSegment(*headers, piece); header.ncmds += 1; }
                seg_cursor += 1;
            }
            continue;
        }
        const start = headers.len();
        headers.extendFromSlice(macho[entry.range.start..entry.range.end]);
        remapCommand(entry.kind, headers.sliceMut()[start..], map, signature_size)?;
        header.ncmds += 1;
    }
    if (headers.len() > parsed.header_room_end) return error.HeaderRoomExhausted;
    header.sizeofcmds = @intCast(headers.len() - HEADER_SIZE);
    writePodAt(MachHeader64, headers.sliceMut(), 0, header);
    return headers;
}

fn appendSegment(headers: *MachoImageBuf, segment: NewSegment) {
    const start = headers.len();
    headers.resize(start + @as(usize, @intCast(segment.command.cmdsize)), 0);
    const dst = headers.sliceMut();
    writePodAt(SegmentCmd64, dst, start, segment.command);
    const sects = segment.sections.slice();
    let i: usize = 0;
    while (i < sects.len) : (i += 1) {
        writePodAt(Section64, dst, start + SEGMENT_COMMAND_SIZE + i * SECTION_SIZE, sects[i].section);
    }
}

fn createPieceName(segment_name: []const u8, piece_number: usize): [SEGMENT_NAME_SIZE]u8 {
    let suffix_buf: [24]u8 = undefined;
    let suffix_len: usize = 0;
    if (piece_number != 0) {
        suffix_buf[0] = '.';
        let digits: [20]u8 = undefined;
        let dlen: usize = 0;
        let n = piece_number;
        while (n > 0) { digits[dlen] = @as(u8, @intCast(n % 10)) + '0'; dlen += 1; n /= 10; }
        let k: usize = 0;
        while (k < dlen) : (k += 1) { suffix_buf[1 + k] = digits[dlen - 1 - k]; }
        suffix_len = 1 + dlen;
    }
    const max_retained = if (SEGMENT_NAME_SIZE > suffix_len) SEGMENT_NAME_SIZE - suffix_len else 0;
    const retained = @min(segment_name.len, max_retained);
    let name: [SEGMENT_NAME_SIZE]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    if (retained > 0) @memcpy(name[0..retained], segment_name[0..retained]);
    const copy_suf = @min(suffix_len, SEGMENT_NAME_SIZE - retained);
    if (copy_suf > 0) @memcpy(name[retained..retained + copy_suf], suffix_buf[0..copy_suf]);
    return name;
}

fn remapCommand(kind: CommandKind, command: []u8, map: FileOffsetMap, signature_size: usize): void!MachoRangeErr {
    switch (kind) {
        .SymbolTable => {
            let table = readPodAt(SymtabCmd, command, 0) ?? return error.MalformedHeaders;
            table.symoff = map.remap(table.symoff)?;
            table.stroff = map.remap(table.stroff)?;
            writePodAt(SymtabCmd, command, 0, table);
        },
        .DynamicSymbolTable => {
            let table = readPodAt(DysymtabCmd, command, 0) ?? return error.MalformedHeaders;
            table.tocoff = map.remap(table.tocoff)?;
            table.modtaboff = map.remap(table.modtaboff)?;
            table.extrefsymoff = map.remap(table.extrefsymoff)?;
            table.indirectsymoff = map.remap(table.indirectsymoff)?;
            table.extreloff = map.remap(table.extreloff)?;
            table.locreloff = map.remap(table.locreloff)?;
            writePodAt(DysymtabCmd, command, 0, table);
        },
        .LinkeditData => {
            let data = readPodAt(LinkeditDataCmd, command, 0) ?? return error.MalformedHeaders;
            data.dataoff = map.remap(data.dataoff)?;
            if (data.cmd == LC.DYLD_CHAINED_FIXUPS) {
                data.datasize = toU32(@as(u64, data.datasize) + map.growth)?;
            } else if (data.cmd == LC.CODE_SIGNATURE) {
                data.datasize = toU32(@as(u64, @intCast(signature_size)))?;
            }
            writePodAt(LinkeditDataCmd, command, 0, data);
        },
        .Segment, .NoFileOffsets => {},
        .DyldInfo => { return error.UnsupportedFixups; },
        .Unknown => { return error.UnknownLoadCommand; },
    }
}

fn applyPlan(macho: *MachoImageBuf, header_room_end: usize, plan: Plan) {
    renumberSymbols(macho.sliceMut()[plan.old_symbols.start..plan.old_symbols.end], plan.new_ordinals.slice());
    plan.map.removed.compact(macho);
    const compacted_size = macho.len();
    const growth: usize = @intCast(plan.map.growth);
    const fixups_end: usize = @as(usize, @intCast(plan.map.removed.movedFloor(plan.map.old_fixups_end))) + growth;
    macho.grow(compacted_size + growth);
    macho.copyWithin(fixups_end - growth, compacted_size, fixups_end);
    const fixup_bytes = plan.fixups.slice();
    if (fixup_bytes.len > 0) @memcpy(macho.sliceMut()[fixups_end - fixup_bytes.len..fixups_end], fixup_bytes);
    if (plan.old_signature == .Replaced) {
        macho.truncate(plan.signature.start);
        macho.grow(plan.signature.end);
    }
    const hdr_bytes = plan.headers.slice();
    let dst = macho.sliceMut();
    @memcpy(dst[0..hdr_bytes.len], hdr_bytes);
    if (header_room_end > hdr_bytes.len) @memset(dst[hdr_bytes.len..header_room_end], 0);
}

fn renumberSymbols(symbols: []u8, new_ordinals: []const OrdinalPartList) {
    let off: usize = 0;
    while (off + SYMBOL_SIZE <= symbols.len) : (off += SYMBOL_SIZE) {
        let symbol = readPodAt(Nlist64, symbols, off) ?? continue;
        const is_in_section = (symbol.n_type & macho_types.N_STAB) == 0 && (symbol.n_type & macho_types.N_TYPE) == macho_types.N_SECT;
        const sect_idx: usize = @intCast(symbol.n_sect);
        if (!is_in_section || symbol.n_sect == 0 || sect_idx >= new_ordinals.len) continue;
        const parts = new_ordinals[sect_idx].slice();
        if (parts.len == 0) continue;
        let chosen: u8 = parts[0].ordinal;
        let pi: usize = parts.len;
        while (pi > 0) {
            pi -= 1;
            if (parts[pi].addr <= symbol.n_value) { chosen = parts[pi].ordinal; break; }
        }
        symbol.n_sect = chosen;
        writePodAt(Nlist64, symbols, off, symbol);
    }
}

fn addressRangeFromSize(start: u64, size: u64): AddressRange!MachoRangeErr {
    const sum = @addWithOverflow(start, size);
    if (sum[1] != 0) return error.MalformedHeaders;
    return AddressRange{ start: start, end: sum[0] };
}

fn mergeRanges(move input: PodList<AddressRange>): PodList<AddressRange> {
    let list = move input;
    let items = list.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].start > key.start) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
    let merged = PodList<AddressRange>.initCapacity(items.len);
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

fn subtractCuts(range: AddressRange, cuts: []const AddressRange): PodList<AddressRange> {
    let out = PodList<AddressRange>.init();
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

fn alignUpU64(value: u64, alignment: u64): u64 { return (value + alignment - 1) & ~(alignment - 1); }
fn segNameEql(seg: SegmentCmd64, expected: []const u8): bool {
    const len = macho_types.nameLen16(seg.segname);
    return std.mem.eql(u8, seg.segname[0..len], expected);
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
