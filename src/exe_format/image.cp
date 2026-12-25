// Source: bun-v1.5.0 src/exe_format/image.rs | Eco: standalone
//! Format-agnostic executable image editor (`ImageEditor`), address range algebra,
//! file compaction (`RemovedFileRanges`), and `ImageBytesHandle` trait abstraction.

import bun from "bun";
import cut_model from "./cut_model.cp";
import elf from "./elf.cp";
import elf_program_headers from "./elf_program_headers.cp";
import elf_ranges from "./elf_ranges.cp";
import elf_relocations from "./elf_relocations.cp";
import macho_types from "./macho_types.cp";
import section from "./section.cp";

pub const AddressRange = cut_model.AddressRange;
pub const ExecutableFormat = cut_model.ExecutableFormat;
pub const CutModel = cut_model.CutModel;
pub const CutCapacity = cut_model.CutCapacity;
pub const Contents = cut_model.Contents;
pub const Fill = cut_model.Fill;
pub const RemovableBytes = cut_model.RemovableBytes;
pub const SlotCosts = cut_model.SlotCosts;
pub const EndSavings = cut_model.EndSavings;

pub const Architecture = elf_ranges.Architecture;
pub const MappedSpan = elf_ranges.MappedSpan;
pub const ImageErr = elf_ranges.ImageErr;

pub const KnownSection = section.KnownSection;
pub const SectionNames = section.SectionNames;
pub const SectionLocation = section.SectionLocation;

pub const MAGIC_SIZE: usize = 4;
const PE_MACHINE_X86_64: u16 = 0x8664;
const PE_MACHINE_AARCH64: u16 = 0xaa64;

/// Structured error enum mirroring Rust's `ImageError`.
pub enum ImageError: u8 {
    UnrecognizedExecutable = 0,
    MalformedHeaders = 1,
    CutsNotSorted = 2,
    CutNotAligned = 3,
    TooManyCuts = 4,
    CutNotFileBacked = 5,
    CutInWritableSegment = 6,
    CutHoldsHeaders = 7,
    SectionCannotBeSplit = 8,
    UnknownLoadCommand = 9,
    UnsupportedFixups = 10,
    HeaderRoomExhausted = 11,

    fn errName(): []const u8 {
        return switch (_) {
            .UnrecognizedExecutable => "UnrecognizedExecutable",
            .MalformedHeaders => "MalformedHeaders",
            .CutsNotSorted => "CutsNotSorted",
            .CutNotAligned => "CutNotAligned",
            .TooManyCuts => "TooManyCuts",
            .CutNotFileBacked => "CutNotFileBacked",
            .CutInWritableSegment => "CutInWritableSegment",
            .CutHoldsHeaders => "CutHoldsHeaders",
            .SectionCannotBeSplit => "SectionCannotBeSplit",
            .UnknownLoadCommand => "UnknownLoadCommand",
            .UnsupportedFixups => "UnsupportedFixups",
            .HeaderRoomExhausted => "HeaderRoomExhausted",
        };
    }

    fn toErr(): ImageErr {
        return switch (_) {
            .UnrecognizedExecutable => error.UnrecognizedExecutable,
            .MalformedHeaders => error.MalformedHeaders,
            .CutsNotSorted => error.CutsNotSorted,
            .CutNotAligned => error.CutNotAligned,
            .TooManyCuts => error.TooManyCuts,
            .CutNotFileBacked => error.CutNotFileBacked,
            .CutInWritableSegment => error.CutInWritableSegment,
            .CutHoldsHeaders => error.CutHoldsHeaders,
            .SectionCannotBeSplit => error.SectionCannotBeSplit,
            .UnknownLoadCommand => error.UnknownLoadCommand,
            .UnsupportedFixups => error.UnsupportedFixups,
            .HeaderRoomExhausted => error.HeaderRoomExhausted,
        };
    }
}

/// Owned RAII growable list isolating allocator operations in `unsafe {}` and `~init()`.
pub struct ImageList<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ImageList<T> {
        return ImageList<T>{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): ImageList<T> {
        let list = ImageList<T>.init();
        if (cap > 0) list.reserve(cap);
        return list;
    }

    static fn fromSlice(items: []const T): ImageList<T> {
        let list = ImageList<T>.initCapacity(items.len);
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

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) {
            _.len_val = new_len;
        }
    }

    fn clone(): ImageList<T> {
        return ImageList<T>.fromSlice(_.slice());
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

pub struct UsizeRange {
    start: usize,
    end: usize,

    fn len(): usize {
        return if (_.end > _.start) _.end - _.start else 0;
    }

    fn isEmpty(): bool {
        return _.len() == 0;
    }
}

pub struct FileRangeU64 {
    start: u64,
    end: u64,
}

pub fn addressRangeFromSize(start: u64, size: u64): AddressRange!ImageErr {
    const end = std.math.add(u64, start, size) catch return error.MalformedHeaders;
    return AddressRange{ start: start, end: end };
}

pub fn formatFromMagic(magic: []const u8): ExecutableFormat? {
    if (magic.len >= 4 && std.mem.eql(u8, magic[0..4], "\x7fELF")) {
        return .Elf;
    }
    let mh_bytes: [4]u8 = [0, 0, 0, 0];
    std.mem.writeInt(u32, mh_bytes[0..4], macho_types.MH_MAGIC_64, .little);
    if (magic.len >= 4 && std.mem.eql(u8, magic[0..4], mh_bytes[0..4])) {
        return .MachO;
    }
    if (magic.len >= 2 && magic[0] == 'M' && magic[1] == 'Z') {
        return .Pe;
    }
    return null;
}

pub fn mergeRanges(move input: ImageList<AddressRange>): ImageList<AddressRange> {
    let ranges = move input;
    // Filter out empty ranges in-place.
    let items = ranges.sliceMut();
    let keep: usize = 0;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        if (!items[i].isEmpty()) {
            items[keep] = items[i];
            keep += 1;
        }
    }
    ranges.len_val = keep;
    if (keep > 1) {
        // Sort ascending by `start`.
        let active = ranges.sliceMut();
        let a: usize = 1;
        while (a < active.len) : (a += 1) {
            const key = active[a];
            let b: usize = a;
            while (b > 0 && active[b - 1].start > key.start) {
                active[b] = active[b - 1];
                b -= 1;
            }
            active[b] = key;
        }

        // Deduplicate overlapping or adjacent ranges.
        let out_len: usize = 1;
        i = 1;
        while (i < active.len) : (i += 1) {
            const next = active[i];
            if (next.start <= active[out_len - 1].end) {
                if (next.end > active[out_len - 1].end) {
                    active[out_len - 1].end = next.end;
                }
            } else {
                active[out_len] = next;
                out_len += 1;
            }
        }
        ranges.len_val = out_len;
    }
    return move ranges;
}

fn partitionPointAddressEndLe(cuts: []const AddressRange, target: u64): usize {
    let lo: usize = 0;
    let hi: usize = cuts.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (cuts[mid].end <= target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return lo;
}

pub fn subtractCuts(range: AddressRange, cuts: []const AddressRange): ImageList<AddressRange> {
    let parts = ImageList<AddressRange>.init();
    let start = range.start;
    const first_cut = partitionPointAddressEndLe(cuts, range.start);
    let i: usize = first_cut;
    while (i < cuts.len) : (i += 1) {
        const cut = cuts[i];
        if (cut.start >= range.end) break;
        if (start < cut.start) {
            parts.push(AddressRange{ start: start, end: cut.start });
        }
        start = cut.end;
    }
    if (start < range.end) {
        parts.push(AddressRange{ start: start, end: range.end });
    }
    return parts;
}

// --- ImageBytes trait abstraction (vtable + owned buffer implementation) ---

pub type SliceFn = *const fn (*!) []const u8;
pub type SliceMutFn = *const fn (*!) []u8;
pub type MoveDownFn = *const fn (*!, UsizeRange, usize) void;
pub type TruncateFn = *const fn (*!, usize) void;
pub type GrowFn = *const fn (*!, usize) void;
pub type AsBufFn = *const fn (*!) (*ImageBytesBuf!)?;

pub struct ImageBytesVTable {
    slice_fn: SliceFn,
    slice_mut_fn: SliceMutFn,
    move_down_fn: MoveDownFn,
    truncate_fn: TruncateFn,
    grow_fn: GrowFn,
    as_buf_fn: AsBufFn,
}

/// Type-erased mutable handle matching Rust's `&mut dyn ImageBytes`.
pub struct ImageBytesHandle {
    ctx: *!,
    vtable: *const ImageBytesVTable!,

    fn slice(): []const u8 {
        return unsafe { _.vtable.slice_fn(_.ctx) };
    }

    fn sliceMut(*_): []u8 {
        return unsafe { _.vtable.slice_mut_fn(_.ctx) };
    }

    fn len(): usize {
        return _.slice().len;
    }

    fn moveDown(*_, source: UsizeRange, target: usize) {
        unsafe {
            _.vtable.move_down_fn(_.ctx, source, target);
        }
    }

    fn truncate(*_, new_len: usize) {
        unsafe {
            _.vtable.truncate_fn(_.ctx, new_len);
        }
    }

    fn grow(*_, new_len: usize) {
        unsafe {
            _.vtable.grow_fn(_.ctx, new_len);
        }
    }

    fn asBuf(*_): (*ImageBytesBuf!)? {
        return unsafe { _.vtable.as_buf_fn(_.ctx) };
    }
}

/// Owned byte buffer implementing `ImageBytes` (equivalent to Rust's `impl ImageBytes for Vec<u8>`).
pub struct ImageBytesBuf {
    data: ImageList<u8>,

    static fn init(): ImageBytesBuf {
        return ImageBytesBuf{ data: ImageList<u8>.init() };
    }

    static fn initCapacity(cap: usize): ImageBytesBuf {
        return ImageBytesBuf{ data: ImageList<u8>.initCapacity(cap) };
    }

    static fn fromSlice(src: []const u8): ImageBytesBuf {
        return ImageBytesBuf{ data: ImageList<u8>.fromSlice(src) };
    }

    fn len(): usize {
        return _.data.len();
    }

    fn slice(): []const u8 {
        return _.data.slice();
    }

    fn sliceMut(*_): []u8 {
        return _.data.sliceMut();
    }

    fn moveDown(*_, source: UsizeRange, target: usize) {
        const count = source.len();
        if (count == 0 || source.start == target) return;
        const buf = _.data.sliceMut();
        std.mem.copyForwards(u8, buf[target..target + count], buf[source.start..source.end]);
    }

    fn truncate(*_, new_len: usize) {
        _.data.truncate(new_len);
    }

    fn grow(*_, new_len: usize) {
        _.data.resize(new_len, 0);
    }

    fn appendSlice(*_, items: []const u8) {
        _.data.appendSlice(items);
    }

    fn clone(): ImageBytesBuf {
        return ImageBytesBuf{ data: _.data.clone() };
    }

    fn asHandle(*_): ImageBytesHandle {
        return ImageBytesHandle{
            ctx: unsafe { @ptrCast(_) },
            vtable: unsafe { &IMAGE_BYTES_BUF_VTABLE },
        };
    }
}

fn bufSliceFn(raw: *!): []const u8 {
    const self_ptr = unsafe { @as(*const ImageBytesBuf!, @ptrCast(raw)) };
    return self_ptr.slice();
}

fn bufSliceMutFn(raw: *!): []u8 {
    const self_ptr = unsafe { @as(*ImageBytesBuf!, @ptrCast(raw)) };
    return self_ptr.sliceMut();
}

fn bufMoveDownFn(raw: *!, source: UsizeRange, target: usize) {
    const self_ptr = unsafe { @as(*ImageBytesBuf!, @ptrCast(raw)) };
    self_ptr.moveDown(source, target);
}

fn bufTruncateFn(raw: *!, new_len: usize) {
    const self_ptr = unsafe { @as(*ImageBytesBuf!, @ptrCast(raw)) };
    self_ptr.truncate(new_len);
}

fn bufGrowFn(raw: *!, new_len: usize) {
    const self_ptr = unsafe { @as(*ImageBytesBuf!, @ptrCast(raw)) };
    self_ptr.grow(new_len);
}

fn bufAsBufFn(raw: *!): (*ImageBytesBuf!)? {
    return unsafe { @as(*ImageBytesBuf!, @ptrCast(raw)) };
}

const IMAGE_BYTES_BUF_VTABLE = ImageBytesVTable{
    slice_fn: &bufSliceFn,
    slice_mut_fn: &bufSliceMutFn,
    move_down_fn: &bufMoveDownFn,
    truncate_fn: &bufTruncateFn,
    grow_fn: &bufGrowFn,
    as_buf_fn: &bufAsBufFn,
};

/// Ordered disjoint file-offset ranges removed during executable compaction.
pub struct RemovedFileRanges {
    ranges: ImageList<FileRangeU64>,
    removed_before: ImageList<u64>,

    static fn init(move ranges: ImageList<FileRangeU64>): RemovedFileRanges!ImageErr {
        let removed_before = ImageList<u64>.initCapacity(ranges.len() + 1);
        let removed: u64 = 0;
        let previous_end: u64 = 0;
        for (r of ranges.slice()) {
            if (r.start < previous_end || r.start >= r.end) {
                return error.MalformedHeaders;
            }
            removed_before.push(removed);
            removed += r.end - r.start;
            previous_end = r.end;
        }
        removed_before.push(removed);
        return RemovedFileRanges{
            ranges: move ranges,
            removed_before: move removed_before,
        };
    }

    fn moved(offset: u64): u64? {
        const index = _.firstRangeEndingAfter(offset);
        const items = _.ranges.slice();
        if (index < items.len && items[index].start <= offset) {
            return null;
        }
        return offset - _.removed_before.slice()[index];
    }

    fn movedFloor(offset: u64): u64 {
        const index = _.firstRangeEndingAfter(offset);
        const items = _.ranges.slice();
        const retained_offset = if (index < items.len) @min(offset, items[index].start) else offset;
        return retained_offset - _.removed_before.slice()[index];
    }

    fn intersects(start: u64, end: u64): bool {
        const index = _.firstRangeEndingAfter(start);
        const items = _.ranges.slice();
        if (index < items.len) {
            return start < end && items[index].start < end;
        }
        return false;
    }

    fn compact(bytes: *ImageBytesHandle) {
        const items = _.ranges.slice();
        if (items.len == 0) return;
        const total_len = bytes.len();
        const total_u64 = u64(total_len);
        let write_offset = usize(@min(items[0].start, total_u64));
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const retained_start = usize(@min(items[i].end, total_u64));
            const retained_end = if (i + 1 < items.len)
                usize(@min(items[i + 1].start, total_u64))
            else
                total_len;
            if (retained_end > retained_start) {
                const retained_len = retained_end - retained_start;
                bytes.moveDown(UsizeRange{ start: retained_start, end: retained_end }, write_offset);
                write_offset += retained_len;
            }
        }
        bytes.truncate(write_offset);
    }

    fn firstRangeEndingAfter(offset: u64): usize {
        const items = _.ranges.slice();
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].end <= offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return lo;
    }
}

pub fn readBytesAt(bytes: []const u8, offset: usize, out: []u8): bool {
    if (offset > bytes.len || out.len > bytes.len - offset) return false;
    @memcpy(out, bytes[offset..offset + out.len]);
    return true;
}

pub fn checkSpans(spans: []const MappedSpan, file_size: usize): void!ImageErr {
    let previous_end: u64 = 0;
    for (span of spans) {
        const start = span.addresses.start;
        const end = span.addresses.end;
        const file_end = std.math.add(u64, span.file_offset, span.addresses.len()) catch return error.MalformedHeaders;
        if (start < previous_end || start > end || file_end > u64(file_size)) {
            return error.MalformedHeaders;
        }
        previous_end = end;
    }
}

fn readMachoArchitecture(bytes: []const u8): Architecture!ImageErr {
    if (bytes.len < 8) return error.UnrecognizedExecutable;
    const cpu_type = std.mem.readInt(i32, bytes[4..8], .little);
    if (cpu_type == macho_types.CPU_TYPE_X86_64) return .X86_64;
    if (cpu_type == macho_types.CPU_TYPE_ARM64) return .Aarch64;
    return error.UnrecognizedExecutable;
}

fn readPeArchitecture(bytes: []const u8): Architecture!ImageErr {
    if (bytes.len < 0x40 || bytes[0] != 'M' || bytes[1] != 'Z') return error.UnrecognizedExecutable;
    const pe_off = usize(std.mem.readInt(u32, bytes[0x3c..0x40], .little));
    if (pe_off + 6 > bytes.len) return error.MalformedHeaders;
    if (std.mem.readInt(u32, bytes[pe_off..pe_off + 4][0..4], .little) != section.PE_SIGNATURE) {
        return error.UnrecognizedExecutable;
    }
    const machine = std.mem.readInt(u16, bytes[pe_off + 4..pe_off + 6][0..2], .little);
    if (machine == PE_MACHINE_X86_64) return .X86_64;
    if (machine == PE_MACHINE_AARCH64) return .Aarch64;
    return error.UnrecognizedExecutable;
}

fn sortMappedSpans(spans: *ImageList<MappedSpan>) {
    let items = spans.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].addresses.start > key.addresses.start) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn readMachoMappedSpans(bytes: []const u8): ImageList<MappedSpan>!ImageErr {
    if (bytes.len < 32) return error.MalformedHeaders;
    const ncmds = std.mem.readInt(u32, bytes[16..20], .little);
    const sizeofcmds = usize(std.mem.readInt(u32, bytes[20..24], .little));
    if (32 + sizeofcmds > bytes.len) return error.MalformedHeaders;
    let spans = ImageList<MappedSpan>.init();
    let off: usize = 32;
    const end_cmds = 32 + sizeofcmds;
    let i: u32 = 0;
    while (i < ncmds) : (i += 1) {
        if (off + 8 > end_cmds) return error.MalformedHeaders;
        const cmd = std.mem.readInt(u32, bytes[off..off + 4][0..4], .little);
        const cmdsize = usize(std.mem.readInt(u32, bytes[off + 4..off + 8][0..4], .little));
        if (cmdsize < 8 || off + cmdsize > end_cmds) return error.MalformedHeaders;
        if (cmd == macho_types.LC_SEGMENT_64 && cmdsize >= 72) {
            const vmaddr = std.mem.readInt(u64, bytes[off + 24..off + 32][0..8], .little);
            const vmsize = std.mem.readInt(u64, bytes[off + 32..off + 40][0..8], .little);
            const fileoff = std.mem.readInt(u64, bytes[off + 40..off + 48][0..8], .little);
            const filesize = std.mem.readInt(u64, bytes[off + 48..off + 56][0..8], .little);
            const mapped_len = @min(vmsize, filesize);
            if (mapped_len > 0) {
                const addrs = addressRangeFromSize(vmaddr, mapped_len)?;
                spans.push(MappedSpan{ addresses: addrs, file_offset: fileoff });
            }
        }
        off += cmdsize;
    }
    sortMappedSpans(&spans);
    return move spans;
}

fn readPeMappedSpans(bytes: []const u8): ImageList<MappedSpan>!ImageErr {
    if (bytes.len < 0x40) return error.MalformedHeaders;
    const pe_off = usize(std.mem.readInt(u32, bytes[0x3c..0x40], .little));
    if (pe_off + 24 > bytes.len) return error.MalformedHeaders;
    const num_sections = usize(std.mem.readInt(u16, bytes[pe_off + 6..pe_off + 8][0..2], .little));
    const opt_hdr_size = usize(std.mem.readInt(u16, bytes[pe_off + 20..pe_off + 22][0..2], .little));
    const opt_off = pe_off + 24;
    if (opt_off + 32 > bytes.len) return error.MalformedHeaders;
    const image_base = std.mem.readInt(u64, bytes[opt_off + 24..opt_off + 32][0..8], .little);
    const sec_table_off = opt_off + opt_hdr_size;
    if (sec_table_off + num_sections * 40 > bytes.len) return error.MalformedHeaders;
    let spans = ImageList<MappedSpan>.initCapacity(num_sections);
    let i: usize = 0;
    while (i < num_sections) : (i += 1) {
        const s = sec_table_off + i * 40;
        const virt_size = u64(std.mem.readInt(u32, bytes[s + 8..s + 12][0..4], .little));
        const virt_addr = u64(std.mem.readInt(u32, bytes[s + 12..s + 16][0..4], .little));
        const raw_size = u64(std.mem.readInt(u32, bytes[s + 16..s + 20][0..4], .little));
        const raw_ptr = u64(std.mem.readInt(u32, bytes[s + 20..s + 24][0..4], .little));
        const mapped_len = @min(virt_size, raw_size);
        if (mapped_len > 0) {
            const start_addr = std.math.add(u64, image_base, virt_addr) catch return error.MalformedHeaders;
            const addrs = addressRangeFromSize(start_addr, mapped_len)?;
            spans.push(MappedSpan{ addresses: addrs, file_offset: raw_ptr });
        }
    }
    sortMappedSpans(&spans);
    return move spans;
}

fn readMappedSpans(format: ExecutableFormat, bytes: []const u8): ImageList<MappedSpan>!ImageErr {
    let spans = ImageList<MappedSpan>.init();
    switch (format) {
        .Elf => {
            const elf_spans = elf_ranges.mappedSpans(bytes)?;
            spans.appendSlice(elf_spans.slice());
        },
        .MachO => {
            let macho_spans = readMachoMappedSpans(bytes)?;
            spans = move macho_spans;
        },
        .Pe => {
            let pe_spans = readPeMappedSpans(bytes)?;
            spans = move pe_spans;
        },
    }
    checkSpans(spans.slice(), bytes.len)?;
    return move spans;
}

pub fn findSpan(spans: []const MappedSpan, range: AddressRange): MappedSpan? {
    if (range.start > range.end) return null;
    let lo: usize = 0;
    let hi: usize = spans.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (spans[mid].addresses.end <= range.start) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo >= spans.len) return null;
    const span = spans[lo];
    if (span.addresses.contains(range)) return span;
    return null;
}

/// Format-agnostic executable image editor operating on a mutable `ImageBytesHandle`.
pub struct ImageEditor {
    bytes: ImageBytesHandle,
    fmt: ExecutableFormat,
    arch: Architecture,
    spans: ImageList<MappedSpan>,
    kept_slots: usize = 0,

    static fn open(bytes: ImageBytesHandle): ImageEditor!ImageErr {
        const raw = bytes.slice();
        if (raw.len < MAGIC_SIZE) return error.UnrecognizedExecutable;
        const fmt = formatFromMagic(raw) ?? return error.UnrecognizedExecutable;
        const arch = switch (fmt) {
            .Elf => elf_ranges.architecture(elf_program_headers.readHeader(raw)?)?,
            .MachO => readMachoArchitecture(raw)?,
            .Pe => readPeArchitecture(raw)?,
        };
        let spans = readMappedSpans(fmt, raw)?;
        return ImageEditor{
            bytes: bytes,
            fmt: fmt,
            arch: arch,
            spans: move spans,
            kept_slots: 0,
        };
    }

    /// Cuts leave the slots free that the sections of a payload with compiled code take.
    fn keepRoomForCode(*_) {
        _.kept_slots = switch (_.fmt) {
            .Elf => 0,
            .MachO => 2,
            .Pe => 2,
        };
    }

    fn format(): ExecutableFormat {
        return _.fmt;
    }

    fn architecture(): Architecture {
        return _.arch;
    }

    fn findSection(sec: KnownSection): SectionLocation? {
        return section.findKnownSectionInBytes(_.bytes.slice(), sec) catch null;
    }

    fn bytesAtMut(*_, range: AddressRange): ([]u8)? {
        const span = findSpan(_.spans.slice(), range) ?? return null;
        const file_start = span.file_offset + (range.start - span.addresses.start);
        const file_end = file_start + range.len();
        const slice = _.bytes.sliceMut();
        if (file_end > u64(slice.len)) return null;
        return slice[usize(file_start)..usize(file_end)];
    }

    /// What an earlier cut has left of `range`, ascending.
    fn fileBackedParts(range: AddressRange): ImageList<AddressRange> {
        let parts = ImageList<AddressRange>.init();
        for (span of _.spans.slice()) {
            const start = @max(range.start, span.addresses.start);
            const end = @min(range.end, span.addresses.end);
            if (start < end) {
                parts.push(AddressRange{ start: start, end: end });
            }
        }
        return parts;
    }

    fn cutModel(): CutModel {
        const raw = _.bytes.slice();
        const model = switch (_.fmt) {
            .Elf => elf_ranges.cutModel(raw),
            .MachO => CutModel{
                format: .MachO,
                alignment: 0x4000,
                capacity: CutCapacity{ NoCuts: .HeadersUnreadable },
                slot_costs: SlotCosts{ middle: 1, end: 0, whole: -1 },
                end_savings: EndSavings{ start: false, end: true },
                min_kept_bytes: 0,
                keeps_trailing_bytes: false,
            },
            .Pe => CutModel{
                format: .Pe,
                alignment: 0x1000,
                capacity: CutCapacity{ NoCuts: .HeadersUnreadable },
                slot_costs: SlotCosts{ middle: 1, end: 0, whole: -1 },
                end_savings: EndSavings{ start: false, end: true },
                min_kept_bytes: 0,
                keeps_trailing_bytes: false,
            },
        };
        return model.keepSlots(_.kept_slots);
    }

    /// Returns the number of bytes that the file has grown by (PE only).
    fn giveBackCuts(*_, stay_cut: []const AddressRange): u64!ImageErr {
        * = stay_cut;
        if (_.fmt != .Pe) return 0;
        const old_len = _.bytes.len();
        let new_spans = readMappedSpans(_.fmt, _.bytes.slice())?;
        _.spans = move new_spans;
        const cur_len = _.bytes.len();
        return if (cur_len > old_len) u64(cur_len - old_len) else 0;
    }

    /// Drops the load-time relocations whose target is in `ranges`. Returns the number dropped.
    fn removeRelocationsIn(*_, ranges: []const AddressRange): u64!ImageErr {
        if (_.fmt != .Elf) return 0;
        const merged = mergeRanges(ImageList<AddressRange>.fromSlice(ranges));
        return elf_relocations.removeRelativeRelocations(_.bytes.sliceMut(), merged.slice());
    }

    /// Takes `cuts` out of the file. Returns the number of bytes that the file has shrunk by.
    fn removeRanges(*_, cuts: []const AddressRange, fills: []const Fill): u64!ImageErr {
        * = fills;
        if (cuts.len == 0) return 0;
        _.checkCuts(cuts)?;
        const old_len = _.bytes.len();
        switch (_.fmt) {
            .Elf => {
                let tmp = elf_ranges.ImageBuf.fromSlice(_.bytes.slice());
                elf_ranges.removeRanges(&tmp, cuts)?;
                const updated = tmp.slice();
                if (updated.len > _.bytes.len()) {
                    _.bytes.grow(updated.len);
                }
                @memcpy(_.bytes.sliceMut()[0..updated.len], updated);
                _.bytes.truncate(updated.len);
            },
            .MachO => return error.MalformedHeaders,
            .Pe => return error.MalformedHeaders,
        }
        let new_spans = readMappedSpans(_.fmt, _.bytes.slice())?;
        _.spans = move new_spans;
        const cur_len = _.bytes.len();
        return if (old_len > cur_len) u64(old_len - cur_len) else 0;
    }

    fn checkCuts(cuts: []const AddressRange): void!ImageErr {
        let i: usize = 0;
        while (i < cuts.len) : (i += 1) {
            if (cuts[i].start >= cuts[i].end) return error.CutsNotSorted;
            if (i > 0 && cuts[i - 1].end > cuts[i].start) return error.CutsNotSorted;
        }
        const model = _.cutModel();
        let total_slots: isize = 0;
        for (cut of cuts) {
            if (model.alignment == 0 || cut.start % model.alignment != 0 || cut.end % model.alignment != 0) {
                return error.CutNotAligned;
            }
            total_slots += model.slotsFor(cut);
        }
        if (total_slots > model.freeSlots()) {
            return error.TooManyCuts;
        }
        for (cut of cuts) {
            if (findSpan(_.spans.slice(), cut) == null) {
                return error.CutNotFileBacked;
            }
        }
    }
}

// --- Test fixtures & standalone verification (1:1 port of Rust #[cfg(test)] mod tests) ---

fn makeRange(start: u64, end: u64): AddressRange {
    return AddressRange{ start: start, end: end };
}

fn verifyAddressRangeLenAndContains(): bool {
    if (makeRange(8, 24).len() != 16) return false;
    if (makeRange(24, 8).len() != 0) return false;
    if (!makeRange(8, 8).isEmpty() || !makeRange(24, 8).isEmpty() || makeRange(8, 9).isEmpty()) return false;
    if (!makeRange(8, 24).contains(makeRange(8, 24))) return false;
    if (!makeRange(8, 24).contains(makeRange(16, 16))) return false;
    if (makeRange(8, 24).contains(makeRange(7, 24))) return false;
    if (makeRange(8, 24).contains(makeRange(8, 25))) return false;
    const ok = addressRangeFromSize(8, 16) catch return false;
    if (ok.start != 8 || ok.end != 24) return false;
    const max_ok = addressRangeFromSize(std.math.maxInt(u64), 0) catch return false;
    if (max_ok.start != std.math.maxInt(u64) || max_ok.end != std.math.maxInt(u64)) return false;
    const ov = addressRangeFromSize(std.math.maxInt(u64), 1) catch |e| {
        return e == error.MalformedHeaders;
    };
    * = ov;
    return false;
}

fn verifyMergeRangesSortsAndJoins(): bool {
    const init_merged = mergeRanges(ImageList<AddressRange>.init());
    if (!init_merged.isEmpty()) return false;
    let empties = ImageList<AddressRange>.init();
    empties.push(makeRange(8, 8));
    empties.push(makeRange(24, 16));
    const empty_merged = mergeRanges(move empties);
    if (!empty_merged.isEmpty()) return false;

    let unsorted = ImageList<AddressRange>.init();
    unsorted.push(makeRange(20, 32));
    unsorted.push(makeRange(8, 12));
    unsorted.push(makeRange(16, 24));
    unsorted.push(makeRange(0, 8));
    const merged = mergeRanges(move unsorted);
    if (merged.len() != 2) return false;
    const ms = merged.slice();
    return ms[0].start == 0 && ms[0].end == 12 && ms[1].start == 16 && ms[1].end == 32;
}

fn verifySubtractCuts(): bool {
    const whole = makeRange(100, 200);
    const empty_cuts: [0]AddressRange = undefined;
    const unchanged = subtractCuts(whole, empty_cuts[0..0]);
    if (unchanged.len() != 1 || unchanged.slice()[0].start != 100 || unchanged.slice()[0].end != 200) return false;

    const mid_cuts: [1]AddressRange = [ makeRange(120, 140) ];
    const split = subtractCuts(whole, mid_cuts[0..1]);
    if (split.len() != 2) return false;
    if (split.slice()[0].start != 100 || split.slice()[0].end != 120) return false;
    if (split.slice()[1].start != 140 || split.slice()[1].end != 200) return false;

    const cover_cuts: [1]AddressRange = [ makeRange(0, 300) ];
    if (!subtractCuts(whole, cover_cuts[0..1]).isEmpty()) return false;
    return true;
}

fn verifyRemovedFileRanges(): bool {
    let bad = ImageList<FileRangeU64>.init();
    bad.push(FileRangeU64{ start: 32, end: 48 });
    bad.push(FileRangeU64{ start: 0, end: 16 });
    const bad_res = RemovedFileRanges.init(move bad) catch |e| {
        if (e != error.MalformedHeaders) return false;
        let good = ImageList<FileRangeU64>.init();
        good.push(FileRangeU64{ start: 16, end: 32 });
        good.push(FileRangeU64{ start: 64, end: 72 });
        good.push(FileRangeU64{ start: 90, end: 100 });
        const removed = RemovedFileRanges.init(move good) catch return false;
        if (removed.moved(15) != 15 || removed.moved(16) != null || removed.moved(32) != 16) return false;
        if (removed.movedFloor(20) != 16 || removed.movedFloor(70) != 48) return false;
        if (!removed.intersects(0, 17) || removed.intersects(0, 16) || removed.intersects(32, 64)) return false;

        let buf = ImageBytesBuf.initCapacity(100);
        let idx: u8 = 0;
        while (idx < 100) : (idx += 1) {
            buf.data.push(idx);
        }
        let handle = buf.asHandle();
        removed.compact(&handle);
        if (buf.len() != 66) return false;
        let off: u64 = 0;
        while (off < 100) : (off += 1) {
            if (m := removed.moved(off)) {
                if (buf.slice()[usize(m)] != u8(off)) return false;
            }
        }
        return true;
    };
    * = bad_res;
    return false;
}

fn verifyCheckSpansAndEditorOpen(): bool {
    const empty_spans: [0]MappedSpan = undefined;
    checkSpans(empty_spans[0..0], 0) catch return false;
    const adjacent: [2]MappedSpan = [
        MappedSpan{ addresses: makeRange(0x1000, 0x2000), file_offset: 0 },
        MappedSpan{ addresses: makeRange(0x2000, 0x2800), file_offset: 0x1000 },
    ];
    checkSpans(adjacent[0..2], 0x1800) catch return false;

    const archs: [2]Architecture = [ .X86_64, .Aarch64 ];
    for (arch of archs) {
        const toy = elf_program_headers.toyElf(arch, true);
        let buf = ImageBytesBuf.fromSlice(toy.slice());
        let editor = ImageEditor.open(buf.asHandle()) catch return false;
        if (editor.format() != .Elf || editor.architecture() != arch) return false;
        if (editor.spans.isEmpty()) return false;

        const first_span = editor.spans.slice()[0];
        const first_byte = editor.bytesAtMut(makeRange(first_span.addresses.start, first_span.addresses.start + 1)) ?? return false;
        if (first_byte[0] != toy.slice()[usize(first_span.file_offset)]) return false;

        const loc = editor.findSection(.BuiltinModules) ?? return false;
        if (loc.size == 0) return false;
        const empty_cuts: [0]AddressRange = undefined;
        const empty_fills: [0]Fill = undefined;
        const saved = editor.removeRanges(empty_cuts[0..0], empty_fills[0..0]) catch return false;
        if (saved != 0) return false;
    }
    return true;
}

fn verifyRejectsInvalidFilesAndCuts(): bool {
    let empty_buf = ImageBytesBuf.init();
    const open_empty = ImageEditor.open(empty_buf.asHandle()) catch |e| {
        if (e != error.UnrecognizedExecutable) return false;
        const toy = elf_program_headers.toyElf(.X86_64, true);
        let buf = ImageBytesBuf.fromSlice(toy.slice());
        let editor = ImageEditor.open(buf.asHandle()) catch return false;
        const page = editor.cutModel().alignment;
        const unsorted_cuts: [2]AddressRange = [
            makeRange(2 * page, 3 * page),
            makeRange(0, page),
        ];
        const empty_fills: [0]Fill = undefined;
        const res = editor.removeRanges(unsorted_cuts[0..2], empty_fills[0..0]) catch |ce| {
            return ce == error.CutsNotSorted;
        };
        * = res;
        return false;
    };
    * = open_empty;
    return false;
}

pub fn verifyAll(): bool {
    return verifyAddressRangeLenAndContains() &&
        verifyMergeRangesSortsAndJoins() &&
        verifySubtractCuts() &&
        verifyRemovedFileRanges() &&
        verifyCheckSpansAndEditorOpen() &&
        verifyRejectsInvalidFilesAndCuts();
}
