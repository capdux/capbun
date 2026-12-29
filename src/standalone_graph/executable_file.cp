// Source: bun-v1.5.0 src/standalone_graph/executable_file.rs | Eco: decouple
//! Reads and writes an executable file without holding a second copy of it in memory.

import builtin from "builtin";
import builtins_mod from "../exe_format/builtins.cp";
import elf_mod from "../exe_format/elf.cp";
import elf_payload from "../exe_format/elf_payload.cp";
import elf_ranges from "../exe_format/elf_ranges.cp";
import elf_symbols from "../exe_format/elf_symbols.cp";
import exe_mod from "../exe_format/mod.cp";
import mapped_file from "../exe_format/mapped_file.cp";

pub const MappedFile = mapped_file.MappedFile;
pub const TemplateBytes = mapped_file.TemplateBytes;
pub const ReadOnce = mapped_file.ReadOnce;
pub const OwnedFd = mapped_file.OwnedFd;
pub const MmapRegion = mapped_file.MmapRegion;
pub const RawMmap = mapped_file.RawMmap;
pub const UsizeRange = mapped_file.UsizeRange;
pub const ByteRangeU64 = exe_mod.ByteRangeU64;
pub const Piece = elf_payload.Piece;
pub const PieceList = elf_payload.PieceList;
pub const ImageReader = builtins_mod.ImageReader;

pub type RelocateImageFn = *const fn ([]u8, u64) void;
pub type LogPartFn = *const fn ([]const u8) void;
pub type UseImageFn = *const fn (*!?, *ImageReader) bool;

/// `ImageHeader::address`, whose offset AOTImageFormat.h asserts.
const OFFSET_OF_ADDRESS: usize = 56;
const BLOCK_SIZE: usize = 64 * 1024;
const FILL_FEWEST_BYTES: usize = 32 << 20;
const FILL_BLOCK_BYTES: usize = 1 << 20;
const PAGEMAP_PRESENT: u64 = @as(u64, 1) << 63;
const PAGEMAP_SWAPPED: u64 = @as(u64, 1) << 62;
const PAGEMAP_FILE_PAGE: u64 = @as(u64, 1) << 61;

pub struct ImageSymbols {
    table: []const u8,
    /// From the start of the payload.
    image_offset: u64,
}

/// Where the image of the compiled program lies in the payload.
pub struct ImageRange {
    offset: u32,
    length: u32,
}

/// Up to 3 contiguous slices forming a payload without heap allocation.
pub struct PayloadSlices {
    items: [3][]const u8 = [ "", "", "" ],
    count: usize = 0,

    fn len(): usize {
        return _.count;
    }

    fn slice(): []const []const u8 {
        return _.items[0.._.count];
    }
}

/// The payload of an executable: the graph, and in it the image of the compiled program.
/// The image can lie outside the graph, where the engine left it. Its range of `graph` holds nothing then.
pub struct PayloadParts {
    graph: []u8,
    image: ImageRange? = null,
    image_outside_graph: ([]u8)? = null,

    static fn init(
        graph: []u8,
        image: ImageRange?,
        image_outside_graph: ([]u8)?,
    ): PayloadParts {
        if (outside := image_outside_graph) {
            if (range := image) {
                std.debug.assert(outside.len == @as(usize, range.length));
            } else {
                std.debug.assert(false);
            }
        }
        return PayloadParts{
            graph: graph,
            image: image,
            image_outside_graph: image_outside_graph,
        };
    }

    fn len(): usize {
        return _.graph.len;
    }

    fn imageRange(): ImageRange? {
        return _.image;
    }

    /// One behind the other they are the payload.
    fn slices(): PayloadSlices {
        if (range := _.image) {
            if (outside := _.image_outside_graph) {
                const off: usize = @as(usize, range.offset);
                const end: usize = off + @as(usize, range.length);
                return PayloadSlices{
                    items: [ _.graph[0..off], outside, _.graph[end..] ],
                    count: 3,
                };
            }
        }
        return PayloadSlices{
            items: [ _.graph, "", "" ],
            count: 1,
        };
    }

    /// For a writer that takes the payload in one piece.
    fn joined(): []const u8 {
        std.debug.assert(_.image_outside_graph == null);
        return _.graph;
    }

    fn imageBytes(): ([]const u8)? {
        const range = _.image ?? return null;
        if (outside := _.image_outside_graph) {
            return outside;
        }
        const off: usize = @as(usize, range.offset);
        const end: usize = off + @as(usize, range.length);
        if (end > _.graph.len) return null;
        return _.graph[off..end];
    }

    fn imageBytesMut(*_): ([]u8)? {
        const range = _.image ?? return null;
        if (outside := _.image_outside_graph) {
            return outside;
        }
        const off: usize = @as(usize, range.offset);
        const end: usize = off + @as(usize, range.length);
        if (end > _.graph.len) return null;
        return _.graph[off..end];
    }

    /// Makes the addresses in the image those of an image whose first byte the loader puts at `address`.
    fn relocateImage(*_, address: u64, relocate_fn: RelocateImageFn?) {
        if (img := _.imageBytesMut()) {
            relocateImageImpl(img, address, relocate_fn);
        }
    }

    /// The address that the image outside the graph is made for.
    fn addressOfImageOutsideGraph(): u64? {
        const img = _.image_outside_graph ?? return null;
        return readU64LeAt(img, OFFSET_OF_ADDRESS);
    }
}

pub err ElfWriteErr {
    TemplateError,
    ElfError,
    SeekError,
    WriteError,
    TruncateError,
    OpenError,
}

pub struct ElfWritten {
    has_symbols: bool,
}

pub struct WritePiecesResult {
    size: u64,
    bytes_written: u64,
}

/// RAII owned byte buffer isolating raw allocator calls inside `unsafe {}` and `~init()`.
pub struct OwnedByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedByteBuf {
        return OwnedByteBuf{ ptr: null, len_val: 0, cap_val: 0 };
    }

    static fn allocZeroed(size: usize): OwnedByteBuf {
        if (size == 0) return OwnedByteBuf.init();
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, size) catch @panic("OOM");
            @memset(mem, 0);
            return OwnedByteBuf{ ptr: mem.ptr, len_val: size, cap_val: size };
        }
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        return "";
    }

    fn sliceMut(*_): []u8 {
        if (_.len_val == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const new_mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    @memcpy(new_mem[0.._.len_val], old[0.._.len_val]);
                }
            }
            if (_.cap_val > 0) {
                if (old := _.ptr) {
                    std.heap.c_allocator.free(old[0.._.cap_val]);
                }
            }
            _.ptr = new_mem.ptr;
            _.cap_val = new_cap;
        }
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.reserve(_.len_val + data.len);
        if (p := _.ptr) {
            unsafe {
                @memcpy(p[_.len_val .. _.len_val + data.len], data);
            }
            _.len_val += data.len;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            if (p := _.ptr) {
                unsafe {
                    std.heap.c_allocator.free(p[0.._.cap_val]);
                }
            }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// RAII owned boolean array for page residency tracking.
struct OwnedBoolBuf {
    ptr: ([*]bool!)? = null,
    len_val: usize = 0,

    static fn alloc(len: usize): OwnedBoolBuf {
        if (len == 0) return OwnedBoolBuf{ ptr: null, len_val: 0 };
        unsafe {
            const mem = std.heap.c_allocator.alloc(bool, len) catch @panic("OOM");
            @memset(mem, false);
            return OwnedBoolBuf{ ptr: mem.ptr, len_val: len };
        }
    }

    fn slice(): []const bool {
        if (_.len_val == 0) {
            let empty: [0]bool = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        let empty: [0]bool = undefined;
        return empty[0..0];
    }

    fn sliceMut(*_): []bool {
        if (_.len_val == 0) {
            let empty: [0]bool = undefined;
            return empty[0..0];
        }
        if (p := _.ptr) {
            return unsafe { p[0.._.len_val] };
        }
        let empty: [0]bool = undefined;
        return empty[0..0];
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

fn readU64LeAt(bytes: []const u8, offset: usize): u64? {
    if (offset + 8 > bytes.len) return null;
    return std.mem.readInt(u64, bytes[offset .. offset + 8][0..8], .little);
}

fn divCeilUsize(value: usize, denom: usize): usize {
    if (value == 0) return 0;
    return (value - 1) / denom + 1;
}

fn nextMultipleOfUsize(value: usize, align_val: usize): usize {
    if (align_val == 0) return value;
    const rem = value % align_val;
    if (rem == 0) return value;
    return value + (align_val - rem);
}

fn preadAllFd(fd: std.posix.fd_t, out: []u8, offset: u64): usize!ElfWriteErr {
    if (builtin.os.tag == .windows) return error.WriteError;
    let total: usize = 0;
    while (total < out.len) {
        const n = std.posix.pread(fd, out[total..], offset + @as(u64, total)) catch return error.WriteError;
        if (n == 0) break;
        total += n;
    }
    return total;
}

fn pwriteAllFd(fd: std.posix.fd_t, data: []const u8, offset: u64): void!ElfWriteErr {
    if (builtin.os.tag == .windows) return error.WriteError;
    let total: usize = 0;
    while (total < data.len) {
        const n = std.posix.pwrite(fd, data[total..], offset + @as(u64, total)) catch return error.WriteError;
        if (n == 0) return error.WriteError;
        total += n;
    }
}

fn fileEndPosFd(fd: std.posix.fd_t): u64!ElfWriteErr {
    if (builtin.os.tag == .windows) return error.SeekError;
    const stat = std.posix.fstat(fd) catch return error.SeekError;
    if (stat.size <= 0) return 0;
    return @as(u64, @intCast(stat.size));
}

/// The pages of a private mapping of a whole file that nothing has written to. They hold what the file holds.
pub struct UntouchedPages {
    addresses: UsizeRange,
    page_size: usize,
    is_untouched: OwnedBoolBuf,

    static fn of(addresses: UsizeRange): UntouchedPages? {
        if (builtin.os.tag != .linux) return null;
        const page_size = MappedFile.pageSize();
        if (page_size == 0 || addresses.start % page_size != 0 || addresses.end <= addresses.start) {
            return null;
        }
        const flags = std.posix.O{ .ACCMODE = .RDONLY, .CLOEXEC = true };
        const fd_raw = std.posix.openZ("/proc/self/pagemap", flags, 0) catch return null;
        let page_map = OwnedFd.fromNative(fd_raw);
        const first_page = addresses.start / page_size;
        const page_count = divCeilUsize(addresses.end, page_size) - first_page;
        let entries = OwnedByteBuf.allocZeroed(page_count * 8);
        const read_len = preadAllFd(page_map.handle(), entries.sliceMut(), @as(u64, first_page) * 8) catch return null;
        if (read_len != entries.len()) return null;

        let flags_buf = OwnedBoolBuf.alloc(page_count);
        const raw = entries.slice();
        let dst = flags_buf.sliceMut();
        let i: usize = 0;
        while (i < page_count) : (i += 1) {
            const entry = std.mem.readInt(u64, raw[i * 8 .. i * 8 + 8][0..8], builtin.cpu.arch.endian());
            const status = entry & (PAGEMAP_PRESENT | PAGEMAP_SWAPPED);
            if (status == 0) {
                dst[i] = true;
            } else if (status == PAGEMAP_PRESENT) {
                dst[i] = (entry & PAGEMAP_FILE_PAGE) != 0;
            } else {
                dst[i] = false;
            }
        }
        return UntouchedPages{
            addresses: addresses,
            page_size: page_size,
            is_untouched: move flags_buf,
        };
    }

    /// Whether `bytes` are the part of the mapping that begins at `position` of the file.
    fn areMappedAt(bytes: []const u8, position: u64): bool {
        const start = unsafe { @intFromPtr(bytes.ptr) };
        return start >= _.addresses.start
            && start + bytes.len <= _.addresses.end
            && @as(u64, start - _.addresses.start) == position;
    }

    /// Where in the file `bytes` begin, if they are a part of the mapping.
    fn positionOf(bytes: []const u8): u64? {
        const start = unsafe { @intFromPtr(bytes.ptr) };
        if (start >= _.addresses.start && start + bytes.len <= _.addresses.end) {
            return @as(u64, start - _.addresses.start);
        }
        return null;
    }

    /// `bytes` are a part of the mapping.
    fn hold(bytes: []const u8): bool {
        const start = unsafe { @intFromPtr(bytes.ptr) };
        const offset = start - _.addresses.start;
        const first_page = offset / _.page_size;
        const last_page = divCeilUsize(offset + bytes.len, _.page_size);
        const flags = _.is_untouched.slice();
        if (last_page > flags.len) return false;
        let idx = first_page;
        while (idx < last_page) : (idx += 1) {
            if (!flags[idx]) return false;
        }
        return true;
    }
}

/// Writes `bytes`, which stand elsewhere in `original` or not in it at all.
/// What nothing has written to is read from `original`, a block at a time.
fn writeMovedBlocks(
    file: std.posix.fd_t,
    position: u64,
    bytes: []const u8,
    original: std.posix.fd_t,
    untouched: UntouchedPages,
    block: []u8,
): void!ElfWriteErr {
    const pos_opt = untouched.positionOf(bytes);
    if (pos_opt == null) {
        pwriteAllFd(file, bytes, position)?;
        return;
    }
    const position_in_original = pos_opt.?;
    let start: usize = 0;
    while (start < bytes.len) {
        const end = @min(bytes.len, start + block.len);
        const held = block[0 .. end - start];
        let is_read = false;
        if (untouched.hold(bytes[start..end])) {
            const read_n = preadAllFd(original, held, position_in_original + @as(u64, start))?;
            is_read = read_n == held.len;
        }
        const part: []const u8 = if (is_read) held else bytes[start..end];
        pwriteAllFd(file, part, position + @as(u64, start))?;
        start = end;
    }
}

fn writeChangedBlocks(
    file: std.posix.fd_t,
    position: u64,
    bytes: []const u8,
    original: std.posix.fd_t,
    untouched: (*const UntouchedPages!)?,
    block: []u8,
): u64!ElfWriteErr {
    if (pages := untouched) {
        const mapped_here = unsafe { pages.areMappedAt(bytes, position) };
        if (!mapped_here) {
            writeMovedBlocks(file, position, bytes, original, unsafe { pages.* }, block)?;
            return @as(u64, bytes.len);
        }
    }
    let changed_start: usize = 0;
    let start: usize = 0;
    let bytes_written: u64 = 0;
    while (start < bytes.len) {
        const end = @min(bytes.len, start + block.len);
        let is_held = false;
        if (pages := untouched) {
            is_held = unsafe { pages.hold(bytes[start..end]) };
        }
        if (!is_held) {
            const held = block[0 .. end - start];
            const held_size = preadAllFd(original, held, position + @as(u64, start))?;
            if (held_size == 0) {
                break;
            }
            is_held = held_size == held.len && std.mem.eql(u8, held, bytes[start..end]);
        }
        if (is_held) {
            if (start > changed_start) {
                pwriteAllFd(file, bytes[changed_start..start], position + @as(u64, changed_start))?;
                bytes_written += @as(u64, start - changed_start);
            }
            changed_start = end;
        }
        start = end;
    }
    if (bytes.len > changed_start) {
        pwriteAllFd(file, bytes[changed_start..], position + @as(u64, changed_start))?;
        bytes_written += @as(u64, bytes.len - changed_start);
    }
    return bytes_written;
}

/// Takes the whole pages of `written`, a part of a shared mapping of a file, out of this process.
fn letGoOfWrittenPages(written: []u8) {
    if (builtin.os.tag != .linux || written.len == 0) return;
    const page_size = MappedFile.pageSize();
    const base = unsafe { @intFromPtr(written.ptr) };
    const start = nextMultipleOfUsize(base, page_size);
    const end = (base + written.len) / page_size * page_size;
    if (start < end) {
        unsafe {
            const aligned: [*]align(std.heap.page_size_min) u8! = @ptrFromInt(start);
            std.posix.madvise(aligned, end - start, std.posix.MADV.DONTNEED) catch {};
        }
    }
}

/// Fills `bytes` in at the end of `file` through a shared mapping, letting go of each block once copied.
/// Returns `null` on success, or gives `bytes` back when `pwrite` must write them.
fn fillBehindEnd(
    file: std.posix.fd_t,
    move bytes: ReadOnce,
    position: u64,
): ReadOnce? {
    let ro = move bytes;
    if (builtin.os.tag == .linux && ro.len() >= FILL_FEWEST_BYTES) {
        const total_len = ro.len();
        // Reserve disk blocks up front so touching mapped pages cannot trigger SIGBUS on ENOSPC.
        const rc = std.os.linux.fallocate(file, 0, @as(i64, @intCast(position)), @as(i64, @intCast(total_len)));
        if (std.os.linux.E.init(rc) == .SUCCESS) {
            const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
            const flags = std.posix.MAP{ .TYPE = .SHARED };
            const mapped_opt = unsafe {
                std.posix.mmap(null, total_len, prot, flags, file, position) catch null
            };
            if (mapped_slice := mapped_opt) {
                let region = MmapRegion.fromRaw(RawMmap{ ptr: mapped_slice.ptr, size: total_len });
                const target = unsafe { region.asPtr()[0..total_len] };
                let blocks = ro.blocks(FILL_BLOCK_BYTES);
                let offset: usize = 0;
                while (chunk := blocks.next()) {
                    const src = chunk.slice();
                    const dst = target[offset .. offset + src.len];
                    @memcpy(dst, src);
                    letGoOfWrittenPages(dst);
                    offset += src.len;
                }
                return null;
            }
        }
    }
    return move ro;
}

fn writeBehindEnd(
    file: std.posix.fd_t,
    move bytes: ReadOnce,
    position: u64,
): void!ElfWriteErr {
    if (bytes.len() == 0) return;
    if (fallback := fillBehindEnd(file, move bytes, position)) {
        pwriteAllFd(file, fallback.slice(), position)?;
    }
}

/// What `file` holds already.
pub struct Original {
    fd: std.posix.fd_t,
    /// The addresses of a private mapping of the whole of it, which pieces may be parts of.
    mapping: UsizeRange? = null,
}

/// Makes `pieces` the whole content of `file`. Returns its size and how many bytes were written.
pub fn writePieces(
    file: std.posix.fd_t,
    pieces: *PieceList,
    original: Original?,
): WritePiecesResult!ElfWriteErr {
    let untouched_opt: UntouchedPages? = null;
    if (orig := original) {
        if (range := orig.mapping) {
            untouched_opt = UntouchedPages.of(range);
        }
    }
    const untouched_ptr: (*const UntouchedPages!)? = if (untouched_opt != null) unsafe { &untouched_opt.? } else null;

    let zeros = OwnedByteBuf.allocZeroed(BLOCK_SIZE);
    let block = OwnedByteBuf.allocZeroed(BLOCK_SIZE);
    let size: u64 = 0;
    let bytes_kept: u64 = 0;
    const previous_size = fileEndPosFd(file)?;

    const piece_slice = pieces.slice();
    let idx: usize = 0;
    while (idx < piece_slice.len) : (idx += 1) {
        const piece = piece_slice[idx];
        const piece_size = piece.len();
        switch (piece) {
            .Bytes raw_bytes => {
                let behind = raw_bytes;
                const avail_u64 = if (previous_size > size) previous_size - size else 0;
                const inside_len: usize = @intCast(@min(@as(u64, behind.len()), avail_u64));
                const inside = behind.takeFirst(inside_len);
                if (orig := original) {
                    const written = writeChangedBlocks(
                        file,
                        size,
                        inside.slice(),
                        orig.fd,
                        untouched_ptr,
                        block.sliceMut(),
                    )?;
                    bytes_kept += @as(u64, inside.len()) - written;
                    const end_pos = size + @as(u64, inside.len());
                    let is_moved = false;
                    if (pages := untouched_ptr) {
                        is_moved = unsafe { pages.positionOf(behind.slice()) != null };
                    }
                    if (is_moved) {
                        writeMovedBlocks(file, end_pos, behind.slice(), orig.fd, unsafe { untouched_ptr.?.* }, block.sliceMut())?;
                    } else {
                        writeBehindEnd(file, move behind, end_pos)?;
                    }
                } else {
                    if (inside.len() > 0) {
                        pwriteAllFd(file, inside.slice(), size)?;
                    }
                    writeBehindEnd(file, move behind, size + @as(u64, inside.len()))?;
                }
            },
            .Length length => {
                pwriteAllFd(file, length[0..8], size)?;
            },
            .Zeros count => {
                let written: u64 = 0;
                const zero_slice = zeros.slice();
                while (written < count) {
                    const step: usize = @intCast(@min(count - written, @as(u64, zero_slice.len)));
                    pwriteAllFd(file, zero_slice[0..step], size + written)?;
                    written += @as(u64, step);
                }
            },
        }
        size += piece_size;
    }

    // A file that was truncated is written to disk when it is closed.
    if (previous_size > size && builtin.os.tag != .windows) {
        std.posix.ftruncate(file, size) catch return error.TruncateError;
    }
    return WritePiecesResult{
        size: size,
        bytes_written: size - bytes_kept,
    };
}

struct FdCallbackCtx {
    fd: std.posix.fd_t,
}

fn readFdCallback(raw_ctx: *!?, offset: u64, out: []u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx: *const FdCallbackCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    const n = preadAllFd(unsafe { ctx.fd }, out, offset) catch return false;
    return n == out.len;
}

fn writeFdCallback(raw_ctx: *!?, offset: u64, bytes: []const u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx: *const FdCallbackCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    pwriteAllFd(unsafe { ctx.fd }, bytes, offset) catch return false;
    return true;
}

pub fn appendElfSymbols(file: std.posix.fd_t, size: u64, symbols: ImageSymbols): bool {
    let ctx = FdCallbackCtx{ fd: file };
    const raw_ctx: *!? = unsafe { @ptrCast(&ctx) };
    let tail = elf_symbols.symbolsTail(size, raw_ctx, readFdCallback, symbols.table, symbols.image_offset) ?? return false;
    return tail.write(raw_ctx, writeFdCallback);
}

/// What is executed. The data behind it belongs to the image's code part too, and is only read.
/// Reads `ImageHeader::size`, `ImageHeader::codeOffset` and `ImageHeader::executableSize`, whose offsets AOTImageFormat.h asserts.
pub fn findCodeRange(payload: PayloadParts): ByteRangeU64? {
    const image = payload.imageRange() ?? return null;
    const bytes = payload.imageBytes() ?? return null;
    const img_size = readU64LeAt(bytes, 32) ?? return null;
    const code_offset = readU64LeAt(bytes, 40) ?? return null;
    const executable_size = readU64LeAt(bytes, 64) ?? return null;
    if (code_offset < img_size && img_size <= @as(u64, image.length) && executable_size <= img_size - code_offset) {
        const start = @as(u64, image.offset) + code_offset;
        return ByteRangeU64{ start: start, end: start + executable_size };
    }
    return null;
}

pub fn writeElf(
    file: std.posix.fd_t,
    move template: TemplateBytes,
    original: Original?,
    payload: *PayloadParts,
    symbols: ImageSymbols?,
    relocate_fn: RelocateImageFn?,
    log_fn: LogPartFn?,
): ElfWritten!ElfWriteErr {
    let tmpl = move template;
    if (payload.imageRange() != null) {
        if (log := log_fn) {
            log("behind the engine: the template");
        }
        * = elf_ranges.reservePayloadSegments(tmpl.sliceMut()) catch false;
    }
    let elf_file = elf_payload.ElfPayloadFile.over(move tmpl) catch return error.TemplateError;
    if (parsed_elf := elf_mod.ElfFile.parse(elf_file.data.sliceMut()) catch null) {
        let mut_elf = parsed_elf;
        mut_elf.normalizeInterpreter();
    }

    const made_for = payload.addressOfImageOutsideGraph();
    if (image := payload.imageRange()) {
        // An image that is written for its address shares its pages with the file: nothing is written to them at start.
        const addr_opt = elf_file.payloadAddress(@as(u64, payload.len())) catch return error.ElfError;
        if (address := addr_opt) {
            payload.relocateImage(address + @as(u64, image.offset), relocate_fn);
        }
        if (log := log_fn) {
            log("behind the engine: addresses in the image");
        }
    }

    const code = findCodeRange(payload.*);
    const slices = payload.slices();
    let pieces = elf_file.bunSectionInPieces(slices.slice(), code) catch return error.ElfError;
    const write_res = writePieces(file, &pieces, original);

    // Whoever lent the image has it back as the compiler made it: the next executable is named after the same bytes.
    if (address := made_for) {
        payload.relocateImage(address, relocate_fn);
    }

    const written = write_res?;
    let has_symbols = false;
    if (syms := symbols) {
        has_symbols = appendElfSymbols(file, written.size, syms);
    }
    return ElfWritten{ has_symbols: has_symbols };
}

fn relocateImageImpl(image: []u8, address: u64, relocate_fn: RelocateImageFn?) {
    const img_size = readU64LeAt(image, 32) ?? return;
    if (img_size == @as(u64, image.len)) {
        if (reloc := relocate_fn) {
            reloc(image, address);
        }
    }
}

/// The loader puts the first byte of `image` at `address`. Bytes whose header says another size than they have are no image.
pub fn relocateImage(image: []u8, address: u64, relocate_fn: RelocateImageFn?) {
    relocateImageImpl(image, address, relocate_fn);
}

fn readImageAtCallback(raw_ctx: *!?, offset: usize, out: []u8): bool {
    const ctx_ptr = raw_ctx ?? return false;
    const ctx: *const FdCallbackCtx! = unsafe { @ptrCast(@alignCast(ctx_ptr)) };
    const n = preadAllFd(unsafe { ctx.fd }, out, @as(u64, offset)) catch return false;
    return n == out.len;
}

pub fn withExecutableImage(
    path: [:0]const u8,
    ctx: *!?,
    use_image: UseImageFn,
): bool!ElfWriteErr {
    if (builtin.os.tag == .windows) return error.OpenError;
    // Without `O_NONBLOCK`, opening a named pipe waits for a writer.
    const flags = std.posix.O{ .ACCMODE = .RDONLY, .CLOEXEC = true, .NONBLOCK = true };
    const fd_raw = std.posix.openZ(path, flags, 0) catch return error.OpenError;
    let file = OwnedFd.fromNative(fd_raw);
    const end_pos = fileEndPosFd(file.handle())?;
    let fd_ctx = FdCallbackCtx{ fd: file.handle() };
    let reader = ImageReader{
        len: @as(usize, @intCast(end_pos)),
        ctx: unsafe { @ptrCast(&fd_ctx) },
        read_fn: readImageAtCallback,
    };
    return use_image(ctx, &reader);
}

// --- Self-check verification helpers (mirroring executable_file.rs unit tests) ---

fn writeU64LeAt(bytes: []u8, offset: usize, value: u64) {
    std.mem.writeInt(u64, bytes[offset .. offset + 8][0..8], value, .little);
}

pub fn verifyPayloadParts(): bool {
    let graph_arr: [18]u8 = [
        'f', 'r', 'o', 'n', 't', ' ', 'i', 'm', 'a', 'g', 'e', ' ', 'b', 'e', 'h', 'i', 'n', 'd',
    ];
    const range = ImageRange{ offset: 6, length: 5 };
    const inside = PayloadParts.init(graph_arr[0..18], range, null);
    const s1 = inside.slices();
    if (s1.len() != 1) return false;
    if (!std.mem.eql(u8, inside.joined(), "front image behind")) return false;
    const img1 = inside.imageBytes() ?? return false;
    if (!std.mem.eql(u8, img1, "image")) return false;
    if (inside.addressOfImageOutsideGraph() != null) return false;

    let ext_img: [5]u8 = [ 'I', 'M', 'A', 'G', 'E' ];
    let outside = PayloadParts.init(graph_arr[0..18], range, ext_img[0..5]);
    const s3 = outside.slices();
    if (s3.len() != 3) return false;
    const parts = s3.slice();
    if (!std.mem.eql(u8, parts[0], "front ")) return false;
    if (!std.mem.eql(u8, parts[1], "IMAGE")) return false;
    if (!std.mem.eql(u8, parts[2], " behind")) return false;
    const img2 = outside.imageBytes() ?? return false;
    return std.mem.eql(u8, img2, "IMAGE");
}

pub fn verifyFindCodeRange(): bool {
    const PAGE: u64 = 4096;
    let img = OwnedByteBuf.allocZeroed(4 * @as(usize, @intCast(PAGE)));
    const img_mut = img.sliceMut();
    writeU64LeAt(img_mut, 32, 4 * PAGE);
    writeU64LeAt(img_mut, 40, 2 * PAGE);
    writeU64LeAt(img_mut, 56, 7);
    writeU64LeAt(img_mut, 64, PAGE);

    const range = ImageRange{
        offset: @as(u32, @intCast(PAGE - 8)),
        length: @as(u32, @intCast(img.len())),
    };
    let graph = OwnedByteBuf.allocZeroed(@as(usize, range.offset) + img.len() + 6);
    const graph_mut = graph.sliceMut();
    @memcpy(graph_mut[@as(usize, range.offset) .. @as(usize, range.offset) + img.len()], img.slice());

    const inside = PayloadParts.init(graph_mut, range, null);
    const code1 = findCodeRange(inside) ?? return false;
    const expected_start = @as(u64, range.offset) + 2 * PAGE;
    if (code1.start != expected_start || code1.end != expected_start + PAGE) return false;

    let room = OwnedByteBuf.allocZeroed(graph.len());
    const outside = PayloadParts.init(room.sliceMut(), range, img.sliceMut());
    const code2 = findCodeRange(outside) ?? return false;
    if (code2.start != expected_start || code2.end != expected_start + PAGE) return false;
    const addr = outside.addressOfImageOutsideGraph() ?? return false;
    return addr == 7;
}

pub fn verifyAll(): bool {
    return verifyPayloadParts() && verifyFindCodeRange();
}
