// Source: bun-v1.5.0 src/sys/private_copy.rs
//! Maps a writable, copy-on-write copy of read-only bytes of this process's executable.
import std from "std";
import bun from "bun";

/// Smaller files are copied.
pub const MIN_MAPPED_BYTES: usize = 1 << 20;
/// What an allocator gives a buffer. `Atomics` on a typed array over the bytes needs it.
pub const ALIGNMENT: usize = 16;

type MappedSlice = []align(std.heap.page_size_min) u8;

struct CloseOnDrop { fd: bun.FD, ~init() { _.fd.close(); } }
struct PathBufGuard { buf: *bun.PathBuffer!, ~init() { bun.path_buffer_pool.put(_.buf); } }
struct OwnedBytes { bytes: []u8, ~init() { unsafe { bun.default_allocator.free(_.bytes); } } }

/// Readable and writable, and what is written stays in this process.
pub struct PrivateCopy {
    mapped: MappedSlice,
    active: bool = true,

    /// Transfers ownership of the raw mapping without unmapping it on drop.
    fn intoRaw(*_): MappedSlice { _.active = false; return _.mapped; }

    fn asSlice(): []const u8 {
        // SAFETY: `map` maps a readable range of the running executable.
        return _.mapped;
    }

    ~init() { if (_.active) { * = bun.sys.munmap(_.mapped); _.active = false; } }
}

/// `null` if the bytes have to be copied instead.
pub fn map(bytes: []const u8): PrivateCopy? {
    if (comptime !bun.Environment.isLinux) return null;
    // The writer aligns a file of `MIN_MAPPED_BYTES`. Another writer or an older layout may not have.
    const offset_opt = offsetInExecutable(bytes);
    if (offset_opt == null) return null;
    const offset = offset_opt.?;
    if (offset % ALIGNMENT != 0) return null;
    const exe_fd = switch (bun.sys.open("/proc/self/exe", bun.O.RDONLY | bun.O.CLOEXEC, 0)) { .result fd => fd, .err => return null };
    const executable = CloseOnDrop{ fd: exe_fd };
    const prot: u32 = std.posix.PROT.READ | std.posix.PROT.WRITE;
    return switch (bun.sys.mmap(null, bytes.len, prot, .{ .TYPE = .PRIVATE }, executable.fd, @intCast(offset))) { .result slice => PrivateCopy{ mapped: slice }, .err => null };
}

/// A read-only mapping of the executable.
struct Mapping {
    low: usize,
    high: usize,
    /// Where the byte at `low` lies in the file.
    offset: usize,
}

let mapping_lock: bun.Mutex = .{};
let cached_mapping: Mapping? = null;

/// The offset of the bytes in the executable, if a single read-only mapping contains them.
fn offsetInExecutable(bytes: []const u8): usize? {
    // What an executable embeds lies in one section, so the mapping around the first bytes serves the process.
    mapping_lock.lock();
    let found = cached_mapping;
    mapping_lock.unlock();
    if (found == null) {
        const discovered = findMappingAround(bytes);
        if (discovered == null) return null;
        mapping_lock.lock();
        if (cached_mapping == null) cached_mapping = discovered;
        found = cached_mapping;
        mapping_lock.unlock();
    }
    if (found == null) return null;
    const mapping = found.?;
    const begin = unsafe { @intFromPtr(bytes.ptr) };
    if (mapping.low <= begin && begin + bytes.len <= mapping.high) {
        return mapping.offset + (begin - mapping.low);
    }
    return null;
}

fn findMappingAround(bytes: []const u8): Mapping? {
    const path_guard = PathBufGuard{ buf: bun.path_buffer_pool.get() };
    const executable = switch (bun.sys.readlink("/proc/self/exe", path_guard.buf)) {
        .result s => s,
        .err => return null,
    };
    const begin = unsafe { @intFromPtr(bytes.ptr) };
    const end = begin + bytes.len;
    const maps_raw = switch (bun.sys.File.readFrom(bun.FD.cwd(), "/proc/self/maps", bun.default_allocator)) {
        .result b => b,
        .err => return null,
    };
    const maps = OwnedBytes{ bytes: maps_raw };
    let lines = std.mem.splitScalar(u8, maps.bytes, '\n');
    while (line := lines.next()) {
        let fields = std.mem.splitScalar(u8, line, ' ');
        const range_str = fields.next() ?? continue;
        const dash = std.mem.indexOfScalar(u8, range_str, '-') ?? continue;
        const low = parseHex(range_str[0..dash]) ?? continue;
        const high = parseHex(range_str[dash + 1..]) ?? continue;
        const protection = fields.next() ?? continue;
        const offset = parseHex(fields.next() ?? continue) ?? continue;
        * = fields.next() ?? continue;
        * = fields.next() ?? continue;
        const file = std.mem.trimLeft(u8, fields.rest(), " \t");
        if (low <= begin && end <= high && std.mem.eql(u8, protection, "r--p") && std.mem.eql(u8, file, executable)) {
            return Mapping{ low: low, high: high, offset: offset };
        }
    }
    return null;
}

fn parseHex(digits: []const u8): usize? { return std.fmt.parseInt(usize, digits, 16) catch null; }
