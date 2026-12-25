// Source: bun-v1.5.0 src/exe_format/mapped_file.rs | Eco: standalone
//! A private, writable mapping of a file. Writes stay in memory.
//! Owns its virtual memory mapping (`MmapRegion`) and file descriptor (`OwnedFd`)
//! with deterministic RAII `~init()` teardown and `ReadOnce` page reclamation.

import bun from "bun";
import builtin from "builtin";
import image from "./image.cp";

pub const UsizeRange = image.UsizeRange;
pub const ImageBytesBuf = image.ImageBytesBuf;
pub const ImageBytesHandle = image.ImageBytesHandle;
pub const ImageBytesVTable = image.ImageBytesVTable;

pub type RoomCalcFn = *const fn (*!?, usize) usize;

const MOST_BYTES_AT_ONCE: usize = 4 << 20;

/// Raw pointer/length pair returned when disarming an `MmapRegion` via `intoRaw`.
pub struct RawMmap {
    ptr: [*]u8!,
    size: usize,
}

/// RAII owner of a virtual memory mapping.
/// Every page of `pages` stays mapped until `~init()` so another thread cannot reuse the range.
pub struct MmapRegion {
    ptr: [*]u8! = undefined,
    size_val: usize = 0,
    mapped: bool = false,

    static fn fromRaw(raw: RawMmap): MmapRegion {
        return MmapRegion{
            ptr: raw.ptr,
            size_val: raw.size,
            mapped: raw.size > 0,
        };
    }

    fn asPtr(): [*]u8! {
        return _.ptr;
    }

    fn size(): usize {
        return _.size_val;
    }

    /// Disarm RAII unmap and transfer ownership of the raw mapping to the caller.
    fn intoRaw(move _): RawMmap {
        let region = move _;
        const raw = RawMmap{ ptr: region.ptr, size: region.size_val };
        region.mapped = false;
        region.size_val = 0;
        return raw;
    }

    ~init() {
        if (_.mapped && _.size_val > 0) {
            if (builtin.os.tag != .windows) {
                unsafe {
                    const aligned_ptr: [*]align(std.heap.page_size_min) u8! = @ptrCast(@alignCast(_.ptr));
                    std.posix.munmap(aligned_ptr[0.._.size_val]);
                }
            }
            _.mapped = false;
            _.size_val = 0;
        }
    }
}

/// RAII owner of a POSIX file descriptor.
pub struct OwnedFd {
    fd: std.posix.fd_t = undefined,
    valid: bool = false,

    static fn fromNative(fd: std.posix.fd_t): OwnedFd {
        return OwnedFd{ fd: fd, valid: fd >= 0 };
    }

    fn handle(): std.posix.fd_t {
        return _.fd;
    }

    ~init() {
        if (_.valid && _.fd >= 0) {
            if (builtin.os.tag != .windows) {
                unsafe {
                    std.posix.close(_.fd);
                }
            }
            _.valid = false;
            _.fd = @as(std.posix.fd_t, -1);
        }
    }
}

pub struct BytesAndFile {
    bytes: []u8,
    fd: std.posix.fd_t,
}

pub struct SplitReadOnceResult {
    first: ReadOnce,
    others: []u8,
}

fn zeroRoomFn(ctx: *!?, size: usize): usize {
    * = ctx;
    * = size;
    return 0;
}

fn nextMultipleOfUsize(value: usize, align_val: usize): usize? {
    if (align_val == 0) return value;
    const rem = value % align_val;
    if (rem == 0) return value;
    return std.math.add(usize, value, align_val - rem) catch null;
}

fn mmapAnonPrivate(size: usize): MmapRegion? {
    if (builtin.os.tag == .windows || size == 0) return null;
    const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
    const flags = std.posix.MAP{ .TYPE = .PRIVATE, .ANONYMOUS = true };
    const mapped = unsafe {
        std.posix.mmap(null, size, prot, flags, -1, 0) catch return null
    };
    return MmapRegion.fromRaw(RawMmap{
        ptr: unsafe { @ptrCast(mapped.ptr) },
        size: size,
    });
}

fn mmapFilePrivate(size: usize, fd: std.posix.fd_t): MmapRegion? {
    if (builtin.os.tag == .windows || size == 0) return null;
    const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
    const flags = std.posix.MAP{ .TYPE = .PRIVATE };
    const mapped = unsafe {
        std.posix.mmap(null, size, prot, flags, fd, 0) catch return null
    };
    return MmapRegion.fromRaw(RawMmap{
        ptr: unsafe { @ptrCast(mapped.ptr) },
        size: size,
    });
}

/// Every page of `pages` stays mapped until `~init()`. The kernel can give
/// an address that is unmapped, even briefly, to another thread, and `~init()` would unmap that thread's memory.
pub struct MappedFile {
    pages: MmapRegion,
    file: OwnedFd,
    length: usize,
    /// `moveDown` moves pages of this size whole: a multiple of the system's.
    page: usize,

    static fn pageSize(): usize {
        if (builtin.os.tag == .windows) return 4096;
        return std.heap.pageSize();
    }

    static fn open(path: [:0]const u8): MappedFile? {
        return MappedFile.openWithRoom(path, null, &zeroRoomFn);
    }

    /// `room_fn` is told the size of the file and says how many bytes `grow` can add behind its end.
    static fn openWithRoom(path: [:0]const u8, ctx: *!?, room_fn: RoomCalcFn): MappedFile? {
        if (builtin.os.tag == .windows) return null;
        const fd_raw = unsafe {
            std.posix.openZ(path, .{ .ACCMODE = .RDONLY, .CLOEXEC = true }, 0) catch return null
        };
        let file = OwnedFd.fromNative(fd_raw);
        const stat = unsafe {
            std.posix.fstat(file.handle()) catch return null
        };
        if (stat.size <= 0) return null;
        const length = usize(stat.size);
        const room = room_fn(ctx, length);
        const page = MappedFile.pageSize();

        if (room == 0) {
            let pages = mmapFilePrivate(length, file.handle()) ?? return null;
            return MappedFile{
                pages: move pages,
                file: move file,
                length: length,
                page: page,
            };
        } else {
            const aligned_len = nextMultipleOfUsize(length, page) ?? return null;
            const total_size = std.math.add(usize, aligned_len, room) catch return null;
            let anon_pages = mmapAnonPrivate(total_size) ?? return null;
            // An error leaks them: it can leave a gap where the file was to be mapped.
            const raw = anon_pages.intoRaw();
            const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
            const fixed_flags = std.posix.MAP{ .TYPE = .PRIVATE, .FIXED = true };
            unsafe {
                const aligned_start: [*]align(std.heap.page_size_min) u8! = @ptrCast(@alignCast(raw.ptr));
                * = std.posix.mmap(aligned_start, length, prot, fixed_flags, file.handle(), 0) catch return null;
            }
            return MappedFile{
                pages: MmapRegion.fromRaw(raw),
                file: move file,
                length: length,
                page: page,
            };
        }
    }

    /// The longest that `grow` can make it.
    fn capacity(): usize {
        return _.pages.size();
    }

    fn len(): usize {
        return _.length;
    }

    fn addresses(): UsizeRange {
        const base = unsafe { @intFromPtr(_.pages.asPtr()) };
        return UsizeRange{ start: base, end: base + _.length };
    }

    fn slice(): []const u8 {
        if (_.length == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        return unsafe { _.pages.asPtr()[0.._.length] };
    }

    fn sliceMut(*_): []u8 {
        if (_.length == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        return unsafe { _.pages.asPtr()[0.._.length] };
    }

    fn bytesAndFile(*_): BytesAndFile {
        return BytesAndFile{
            bytes: _.sliceMut(),
            fd: _.file.handle(),
        };
    }

    /// The first `size` bytes, which are read for the last time, and the others.
    fn splitReadOnce(*_, size: usize): SplitReadOnceResult {
        const all = _.sliceMut();
        const first = all[0..size];
        const others = all[size..];
        return SplitReadOnceResult{
            first: ReadOnce.ofMapping(first),
            others: others,
        };
    }

    fn mapZeroPages(*_, start: usize, end: usize) {
        const cap_aligned = nextMultipleOfUsize(_.capacity(), MappedFile.pageSize()) ?? _.capacity();
        std.debug.assert(start < end && end <= cap_aligned);
        unsafe {
            MappedFile.mapZeroPagesAt(_.pages.asPtr() + start, end - start);
        }
    }

    /// # Safety
    /// The pages belong to a `MappedFile`, and the caller has the only reference to their bytes.
    static fn mapZeroPagesAt(pointer: [*]u8!, size: usize) {
        if (builtin.os.tag == .windows || size == 0) return;
        const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
        const flags = std.posix.MAP{ .TYPE = .PRIVATE, .ANONYMOUS = true, .FIXED = true };
        unsafe {
            const aligned_ptr: [*]align(std.heap.page_size_min) u8! = @ptrCast(@alignCast(pointer));
            * = std.posix.mmap(aligned_ptr, size, prot, flags, -1, 0) catch @panic("no memory for the pages of an executable");
        }
    }

    /// Takes pages out of this process. They stay mapped, and no longer hold what was written to them.
    static fn letGoOfPagesAt(pointer: [*]u8!, size: usize) {
        if (builtin.os.tag == .windows || size == 0) return;
        if (builtin.os.tag == .linux) {
            unsafe {
                const aligned_ptr: [*]align(std.heap.page_size_min) u8! = @ptrCast(@alignCast(pointer));
                std.posix.madvise(aligned_ptr, size, std.posix.MADV.DONTNEED) catch {};
            }
        } else {
            MappedFile.mapZeroPagesAt(pointer, size);
        }
    }

    /// Changes the address of whole pages without reading them. False: nothing has changed.
    fn remapPages(*_, source: usize, target: usize, size: usize): bool {
        if (builtin.os.tag == .linux) {
            const src_ptr = unsafe { _.pages.asPtr() + source };
            const dst_ptr = unsafe { _.pages.asPtr() + target };
            // MREMAP_FIXED unmaps the target before it looks at the source, so only a move that can't fail uses it.
            // Linux before 5.13 refuses MREMAP_DONTUNMAP for the pages of a file.
            const dontunmap_flags = std.os.linux.MREMAP{ .MAYMOVE = true, .DONTUNMAP = true };
            const elsewhere = unsafe {
                std.os.linux.mremap(src_ptr, size, size, dontunmap_flags, null)
            };
            if (std.os.linux.E.init(elsewhere) != .SUCCESS) {
                return false;
            }
            const fixed_flags = std.os.linux.MREMAP{ .MAYMOVE = true, .FIXED = true };
            const moved = unsafe {
                std.os.linux.mremap(@ptrFromInt(elsewhere), size, size, fixed_flags, dst_ptr)
            };
            if (std.os.linux.E.init(moved) != .SUCCESS) {
                @panic("no memory for the pages of an executable");
            }
            const clear_start = @max(source, target + size);
            if (clear_start < source + size) {
                _.mapZeroPages(clear_start, source + size);
            }
            return true;
        }
        return false;
    }

    /// `source`, `target` and `length` are multiples of the size of a page.
    fn movePagesDown(*_, source: usize, target: usize, length: usize) {
        if (length == 0 || _.remapPages(source, target, length)) {
            return;
        }
        const distance = source - target;
        let copied: usize = 0;
        while (copied < length) {
            const remaining = length - copied;
            const size = @min(@min(distance, MOST_BYTES_AT_ONCE), remaining);
            _.mapZeroPages(target + copied, target + copied + size);
            unsafe {
                const src = _.pages.asPtr() + (source + copied);
                const dst = _.pages.asPtr() + (target + copied);
                @memcpy(dst[0..size], src[0..size]);
            }
            _.mapZeroPages(source + copied, source + copied + size);
            copied += size;
        }
    }

    // Pages that nothing wrote stay pages of the file.
    fn moveDown(*_, source: UsizeRange, target: usize) {
        const page = _.page;
        const distance = source.start - target;
        if (distance == 0 || source.isEmpty()) return;
        const src_len = source.len();
        if ((source.start % page) != 0 || (target % page) != 0) {
            const buf = _.sliceMut();
            std.mem.copyForwards(u8, buf[target..target + src_len], buf[source.start..source.end]);
            return;
        }
        // What follows `source` in its last page stays where it is.
        const aligned_len = (src_len / page) * page;
        _.movePagesDown(source.start, target, aligned_len);
        const tail_len = src_len - aligned_len;
        if (tail_len > 0) {
            const buf = _.sliceMut();
            const tail_src = source.start + aligned_len;
            const tail_dst = target + aligned_len;
            std.mem.copyForwards(u8, buf[tail_dst..tail_dst + tail_len], buf[tail_src..source.end]);
        }
    }

    fn truncate(*_, new_len: usize) {
        _.length = @min(_.length, new_len);
    }

    fn grow(*_, new_len: usize) {
        const page = MappedFile.pageSize();
        const first_new_page = nextMultipleOfUsize(_.length, page) ?? _.length;
        if (new_len > first_new_page) {
            const end_page = nextMultipleOfUsize(new_len, page) ?? new_len;
            _.mapZeroPages(first_new_page, end_page);
        }
        const old_length = _.length;
        _.length = new_len;
        const zero_end = @min(first_new_page, new_len);
        if (old_length < zero_end) {
            @memset(_.sliceMut()[old_length..zero_end], 0);
        }
    }

    fn asImageBytesHandle(*_): ImageBytesHandle {
        return ImageBytesHandle{
            ctx: unsafe { @ptrCast(_) },
            vtable: unsafe { &MAPPED_FILE_VTABLE },
        };
    }
}

fn mappedSliceFn(raw: *!): []const u8 {
    const self_ptr = unsafe { @as(*const MappedFile!, @ptrCast(raw)) };
    return self_ptr.slice();
}

fn mappedSliceMutFn(raw: *!): []u8 {
    const self_ptr = unsafe { @as(*MappedFile!, @ptrCast(raw)) };
    return self_ptr.sliceMut();
}

fn mappedMoveDownFn(raw: *!, source: UsizeRange, target: usize) {
    const self_ptr = unsafe { @as(*MappedFile!, @ptrCast(raw)) };
    self_ptr.moveDown(source, target);
}

fn mappedTruncateFn(raw: *!, new_len: usize) {
    const self_ptr = unsafe { @as(*MappedFile!, @ptrCast(raw)) };
    self_ptr.truncate(new_len);
}

fn mappedGrowFn(raw: *!, new_len: usize) {
    const self_ptr = unsafe { @as(*MappedFile!, @ptrCast(raw)) };
    self_ptr.grow(new_len);
}

fn mappedAsBufFn(raw: *!): (*ImageBytesBuf!)? {
    * = raw;
    return null;
}

const MAPPED_FILE_VTABLE = ImageBytesVTable{
    slice_fn: &mappedSliceFn,
    slice_mut_fn: &mappedSliceMutFn,
    move_down_fn: &mappedMoveDownFn,
    truncate_fn: &mappedTruncateFn,
    grow_fn: &mappedGrowFn,
    as_buf_fn: &mappedAsBufFn,
};

pub union(enum) Part {
    Kept: []const u8,
    OfMapping: []u8,
}

/// A part of the bytes of a file that is read for the last time. Nothing else refers to it.
/// Where it is a part of a mapping, its whole pages leave this process when `~init()` runs.
pub struct ReadOnce {
    offset_val: usize = 0,
    bytes: Part,

    /// Bytes at the start of a file that stay as they are.
    static fn kept(bytes: []const u8): ReadOnce {
        return ReadOnce{
            offset_val: 0,
            bytes: Part{ Kept: bytes },
        };
    }

    static fn ofMapping(bytes: []u8): ReadOnce {
        return ReadOnce{
            offset_val: 0,
            bytes: Part{ OfMapping: bytes },
        };
    }

    /// Where the first byte is in the file.
    fn offset(): usize {
        return _.offset_val;
    }

    fn len(): usize {
        return _.slice().len;
    }

    fn slice(): []const u8 {
        return switch (_.bytes) {
            .Kept b => b,
            .OfMapping b => b,
        };
    }

    /// One part of `size` bytes after the other. The last one may be shorter.
    fn blocks(move _, size: usize): Blocks {
        std.debug.assert(size > 0);
        return Blocks{
            others: move _,
            size: size,
        };
    }

    /// Takes the first `size` bytes away.
    fn takeFirst(*_, size: usize): ReadOnce {
        const off = _.offset_val;
        _.offset_val += size;
        switch (_.bytes) {
            .Kept b => {
                const first = b[0..size];
                _.bytes = Part{ Kept: b[size..] };
                return ReadOnce{ offset_val: off, bytes: Part{ Kept: first } };
            },
            .OfMapping b => {
                const first = b[0..size];
                _.bytes = Part{ OfMapping: b[size..] };
                return ReadOnce{ offset_val: off, bytes: Part{ OfMapping: first } };
            },
        }
    }

    ~init() {
        if (builtin.os.tag == .windows) return;
        switch (_.bytes) {
            .Kept => {},
            .OfMapping b => {
                if (b.len == 0) return;
                const page = MappedFile.pageSize();
                const start_addr = unsafe { @intFromPtr(b.ptr) };
                const rem = start_addr % page;
                const start = if (rem == 0) 0 else page - rem;
                const end_addr = start_addr + b.len;
                const tail_rem = end_addr % page;
                const end = if (b.len > tail_rem) b.len - tail_rem else 0;
                if (start < end && end <= b.len) {
                    unsafe {
                        MappedFile.letGoOfPagesAt(b.ptr + start, end - start);
                    }
                }
            },
        }
    }
}

pub struct Blocks {
    others: ReadOnce,
    size: usize,

    fn next(*_): ReadOnce? {
        const chunk_size = @min(_.size, _.others.len());
        if (chunk_size == 0) return null;
        return _.others.takeFirst(chunk_size);
    }

    fn remainingCount(): usize {
        const rem = _.others.len();
        if (rem == 0) return 0;
        return (rem + _.size - 1) / _.size;
    }
}

/// The bytes that a file is made from, which nothing else refers to.
pub union(enum) TemplateBytes {
    Kept: []u8,
    /// Whoever reads them is the last to do so.
    ReadOnce: *MappedFile!,

    fn readOnce(move _): ReadOnce {
        return switch (_) {
            .Kept bytes => ReadOnce.kept(bytes),
            .ReadOnce mapping => unsafe { mapping.splitReadOnce(mapping.len()).first },
        };
    }

    fn slice(): []const u8 {
        return switch (_) {
            .Kept bytes => bytes,
            .ReadOnce mapping => unsafe { mapping.slice() },
        };
    }

    fn sliceMut(*_): []u8 {
        return switch (_) {
            .Kept bytes => bytes,
            .ReadOnce mapping => unsafe { mapping.sliceMut() },
        };
    }
}

/// The bytes of a file that is made from a template: a vector, or a private mapping of the template with room behind it.
pub union(enum) FileBytes {
    Vector: ImageBytesBuf,
    Mapping: MappedFile,

    static fn initEmpty(): FileBytes {
        return FileBytes{ Vector: ImageBytesBuf.init() };
    }

    fn isMapping(): bool {
        return switch (_) {
            .Vector => false,
            .Mapping => true,
        };
    }

    fn len(): usize {
        return _.slice().len;
    }

    fn slice(): []const u8 {
        return switch (_) {
            .Vector v => v.slice(),
            .Mapping m => m.slice(),
        };
    }

    fn sliceMut(*_): []u8 {
        return switch (_) {
            .Vector => _.Vector.sliceMut(),
            .Mapping => _.Mapping.sliceMut(),
        };
    }

    /// The bytes that are added are zero.
    fn resize(*_, new_len: usize) {
        if (new_len <= _.len()) {
            _.truncate(new_len);
            return;
        }
        switch (_) {
            .Vector => {},
            .Mapping => {
                if (new_len > _.Mapping.capacity()) {
                    let vector = ImageBytesBuf.initCapacity(new_len);
                    vector.appendSlice(_.Mapping.slice());
                    _.* = FileBytes{ Vector: move vector };
                }
            },
        }
        _.grow(new_len);
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        const start = _.len();
        _.resize(start + bytes.len);
        @memcpy(_.sliceMut()[start..start + bytes.len], bytes);
    }

    /// The first `size` bytes, which are read for the last time, and the others.
    fn splitReadOnce(*_, size: usize): SplitReadOnceResult {
        switch (_) {
            .Vector => {
                const all = _.Vector.sliceMut();
                return SplitReadOnceResult{
                    first: ReadOnce.kept(all[0..size]),
                    others: all[size..],
                };
            },
            .Mapping => {
                return _.Mapping.splitReadOnce(size);
            },
        }
    }

    fn moveDown(*_, source: UsizeRange, target: usize) {
        switch (_) {
            .Vector => _.Vector.moveDown(source, target),
            .Mapping => _.Mapping.moveDown(source, target),
        }
    }

    fn truncate(*_, new_len: usize) {
        switch (_) {
            .Vector => _.Vector.truncate(new_len),
            .Mapping => _.Mapping.truncate(new_len),
        }
    }

    fn grow(*_, new_len: usize) {
        switch (_) {
            .Vector => _.Vector.grow(new_len),
            .Mapping => _.Mapping.grow(new_len),
        }
    }

    fn asImageBytesHandle(*_): ImageBytesHandle {
        return switch (_) {
            .Vector => _.Vector.asHandle(),
            .Mapping => _.Mapping.asImageBytesHandle(),
        };
    }
}

// --- Test fixtures & standalone verification (1:1 port of Rust #[cfg(test)] mod tests) ---

struct TemporaryFile {
    path_buf: [256]u8 = undefined,
    path_len: usize = 0,
    active: bool = false,

    static fn create(name: []const u8, contents: []const u8): TemporaryFile? {
        if (builtin.os.tag == .windows) return null;
        let tmp = TemporaryFile{};
        @memset(tmp.path_buf[0..256], 0);
        const prefix = "/tmp/bun-mapped-file-";
        if (prefix.len + name.len + 1 >= tmp.path_buf.len) return null;
        @memcpy(tmp.path_buf[0..prefix.len], prefix);
        @memcpy(tmp.path_buf[prefix.len..prefix.len + name.len], name);
        tmp.path_len = prefix.len + name.len;
        tmp.path_buf[tmp.path_len] = 0;
        const zpath: [:0]const u8 = tmp.path_buf[0..tmp.path_len :0];
        const fd_raw = unsafe {
            std.posix.openZ(zpath, .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true }, 0o600) catch return null
        };
        const fd = OwnedFd.fromNative(fd_raw);
        let written: usize = 0;
        while (written < contents.len) {
            const n = unsafe {
                std.posix.write(fd.handle(), contents[written..]) catch return null
            };
            if (n == 0) return null;
            written += n;
        }
        tmp.active = true;
        return tmp;
    }

    fn pathZ(): [:0]const u8 {
        return _.path_buf[0.._.path_len :0];
    }

    ~init() {
        if (_.active && builtin.os.tag != .windows) {
            unsafe {
                std.posix.unlinkZ(_.path_buf[0.._.path_len :0]) catch {};
            }
            _.active = false;
        }
    }
}

fn roomPlusPage(ctx: *!?, size: usize): usize {
    * = ctx;
    return size + MappedFile.pageSize();
}

fn verifyWritesStayInMemory(): bool {
    if (builtin.os.tag == .windows) return true;
    const tmp = TemporaryFile.create("writes-cp", "0123456789") ?? return false;
    let mapped = MappedFile.open(tmp.pathZ()) ?? return false;
    mapped.bytesAndFile().bytes[3] = 'x';
    if (!std.mem.eql(u8, mapped.slice(), "012x456789")) return false;
    if (MappedFile.open("/tmp/bun-mapped-file-missing-cp") != null) return false;
    return true;
}

fn verifyBytesGrowIntoRoomAndPastIt(): bool {
    if (builtin.os.tag == .windows) return true;
    const page = MappedFile.pageSize();
    let original = ImageBytesBuf.initCapacity(page + 100);
    let idx: usize = 0;
    while (idx < page + 100) : (idx += 1) {
        original.data.push(u8((idx / 7) & 0xff));
    }
    const tmp = TemporaryFile.create("room-cp", original.slice()) ?? return false;
    const mapped = MappedFile.openWithRoom(tmp.pathZ(), null, &roomPlusPage) ?? return false;
    if (mapped.capacity() != 2 * page + original.len() + page) return false;

    let bytes = FileBytes{ Mapping: move mapped };
    let vector = original.clone();
    const extra: [3]u8 = [ 1, 2, 3 ];
    bytes.extendFromSlice(extra[0..3]);
    vector.appendSlice(extra[0..3]);
    bytes.resize(3 * page + 5);
    vector.grow(3 * page + 5);
    bytes.sliceMut()[3 * page] = 9;
    vector.sliceMut()[3 * page] = 9;
    bytes.resize(page);
    bytes.resize(3 * page + 5);
    vector.truncate(page);
    vector.grow(3 * page + 5);
    if (!bytes.isMapping() || !std.mem.eql(u8, bytes.slice(), vector.slice())) return false;

    bytes.resize(6 * page);
    vector.grow(6 * page);
    return !bytes.isMapping() && std.mem.eql(u8, bytes.slice(), vector.slice());
}

fn verifyReadOnceBlocksAndMoveDown(): bool {
    if (builtin.os.tag == .windows) return true;
    const page = MappedFile.pageSize();
    let original = ImageBytesBuf.initCapacity(4 * page);
    let idx: usize = 0;
    while (idx < 4 * page) : (idx += 1) {
        original.data.push(u8(((idx / 7) & 0xff) | 1));
    }
    const tmp = TemporaryFile.create("read-once-cp", original.slice()) ?? return false;
    const mapped = MappedFile.open(tmp.pathZ()) ?? return false;
    let bytes = FileBytes{ Mapping: move mapped };
    let expected = original.clone();
    const written_offsets: [3]usize = [ usize(5), page, usize(2) * page ];
    for (off of written_offsets) {
        bytes.sliceMut()[off] = 0xEE;
        expected.sliceMut()[off] = 0xEE;
    }
    let split = bytes.splitReadOnce(2 * page + 1);
    if (!std.mem.eql(u8, split.others, expected.slice()[2 * page + 1..])) return false;
    let blocks = split.first.blocks(page + 1);
    if (blocks.remainingCount() != 2) return false;
    while (blk := blocks.next()) {
        const off = blk.offset();
        if (!std.mem.eql(u8, blk.slice(), expected.slice()[off..off + blk.len()])) return false;
    }

    bytes.moveDown(UsizeRange{ start: 2 * page, end: 3 * page }, page);
    expected.moveDown(UsizeRange{ start: 2 * page, end: 3 * page }, page);
    return std.mem.eql(u8, bytes.slice()[page..], expected.slice()[page..]);
}

pub fn verifyAll(): bool {
    return verifyWritesStayInMemory() &&
        verifyBytesGrowIntoRoomAndPastIt() &&
        verifyReadOnceBlocksAndMoveDown();
}
