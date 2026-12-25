// Source: bun-v1.5.0 src/sys/windows_format/crt_descriptors.rs | Eco: standalone
//! The `lpReserved2` block that passes file descriptors to a child's CRT:
//! a `u32` count, a flags byte each, and a handle each.

/// Maximum number of CRT descriptors that can be encoded.
pub const MAX_COUNT: usize = 255;

/// CRT flag indicating an open descriptor.
pub const FOPEN: u8 = 0x01;

/// CRT flag indicating a pipe descriptor.
pub const FPIPE: u8 = 0x08;

/// CRT flag indicating a character device descriptor.
pub const FDEV: u8 = 0x40;

/// Byte size of a platform handle (`usize`).
pub const HANDLE_SIZE: usize = @sizeOf(usize);

/// Sentinel handle written for closed descriptors (`INVALID_HANDLE_VALUE` as `usize`).
pub const INVALID_HANDLE: usize = std.math.maxInt(usize);

/// An open CRT file descriptor entry `(flags, handle)`.
pub struct Descriptor {
    flags: u8,
    handle: usize,
}

/// Owned RAII byte buffer holding an encoded `lpReserved2` block, freed via `~init()`.
pub struct EncodedBlock {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): EncodedBlock {
        return EncodedBlock{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): EncodedBlock {
        let block = EncodedBlock.init();
        if (cap > 0) {
            block.reserve(cap);
        }
        return block;
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) {
            return "";
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn reserve(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @max(new_cap * 2, needed);
        }
        unsafe {
            const mem = if (_.cap_val == 0)
                std.heap.c_allocator.alloc(u8, new_cap) catch @panic("out of memory")
            else
                std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("out of memory");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }

    fn push(*_, byte: u8) {
        _.reserve(_.len_val + 1);
        unsafe {
            _.ptr[_.len_val] = byte;
        }
        _.len_val += 1;
    }

    fn appendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        _.reserve(_.len_val + bytes.len);
        unsafe {
            @memcpy(_.ptr[_.len_val.._.len_val + bytes.len], bytes);
        }
        _.len_val += bytes.len;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                std.heap.c_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Encodes CRT descriptors into an owned `lpReserved2` block.
///
/// Each element is `Descriptor` if open, or `null` if the descriptor is closed.
pub fn encode(descriptors: []const Descriptor?): EncodedBlock {
    const capacity = 4 + descriptors.len * (1 + HANDLE_SIZE);
    let block = EncodedBlock.initCapacity(capacity);

    let count_bytes: [4]u8 = undefined;
    const count_u32: u32 = @truncate(descriptors.len);
    std.mem.writeInt(u32, &count_bytes, count_u32, .little);
    block.appendSlice(count_bytes[0..]);

    for (entry of descriptors) {
        const flags: u8 = if (desc := entry) desc.flags else 0;
        block.push(flags);
    }

    for (entry of descriptors) {
        const handle: usize = if (desc := entry) desc.handle else INVALID_HANDLE;
        let handle_bytes: [HANDLE_SIZE]u8 = undefined;
        std.mem.writeInt(usize, &handle_bytes, handle, .little);
        block.appendSlice(handle_bytes[0..]);
    }

    return block;
}

/// Borrowed view of the flags and raw handle bytes decoded from an `lpReserved2` block.
pub struct DecodedBlock {
    flags: []const u8,
    handles_bytes: []const u8,
    count: usize,
}

/// Returns the flags slice and raw handle bytes. Both are empty if `block` is incomplete.
fn decode(block: []const u8): DecodedBlock {
    if (block.len < 4) {
        return DecodedBlock{ flags: "", handles_bytes: "", count: 0 };
    }
    const count: usize = @intCast(std.mem.readInt(u32, block[0..4], .little));
    const rest = block[4..];
    if (count > rest.len) {
        return DecodedBlock{ flags: "", handles_bytes: "", count: 0 };
    }
    const flags = rest[0..count];
    const handles_rest = rest[count..];
    if (count > handles_rest.len / HANDLE_SIZE) {
        return DecodedBlock{ flags: "", handles_bytes: "", count: 0 };
    }
    const handles_byte_len = count * HANDLE_SIZE;
    return DecodedBlock{
        flags: flags,
        handles_bytes: handles_rest[0..handles_byte_len],
        count: count,
    };
}

/// Iterator over the decoded little-endian handles in an `lpReserved2` block.
pub struct HandleIter {
    handles_bytes: []const u8,
    index: usize = 0,
    total: usize = 0,

    fn next(*_): usize? {
        if (_.index >= _.total) {
            return null;
        }
        const start = _.index * HANDLE_SIZE;
        const val = std.mem.readInt(usize, _.handles_bytes[start..][0..HANDLE_SIZE], .little);
        _.index += 1;
        return val;
    }

    fn count(): usize {
        return _.total - _.index;
    }
}

/// Iterator over the `FOPEN` boolean state of each descriptor in an `lpReserved2` block.
pub struct OpenStateIter {
    flags: []const u8,
    index: usize = 0,

    fn next(*_): bool? {
        if (_.index >= _.flags.len) {
            return null;
        }
        const is_open = (_.flags[_.index] & FOPEN) != 0;
        _.index += 1;
        return is_open;
    }

    fn count(): usize {
        return _.flags.len - _.index;
    }
}

/// Iterates over the decoded handles in `block`. Yields nothing if `block` is incomplete.
pub fn handles(block: []const u8): HandleIter {
    const decoded = decode(block);
    return HandleIter{
        handles_bytes: decoded.handles_bytes,
        index: 0,
        total: decoded.count,
    };
}

/// Iterates over whether each descriptor in `block` has `FOPEN` set. Yields nothing if `block` is incomplete.
pub fn openStates(block: []const u8): OpenStateIter {
    const decoded = decode(block);
    return OpenStateIter{
        flags: decoded.flags,
        index: 0,
    };
}
