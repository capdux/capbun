// Source: bun-v1.5.0 src/sys/windows_format/icon.rs | Eco: standalone
//! The directory of an `.ico` file, and the `RT_GROUP_ICON` for it. Derived from rcedit (`windows/rescle.rs`).

/// `.ico` file directory header (`ICONDIR`, 6 bytes).
@c pub struct Header {
    reserved: u16 = 0,
    kind: u16 = 0,
    count: u16 = 0,

    /// Returns `true` if this header identifies an icon directory (`reserved == 0 && kind == 1`).
    fn isIcon(): bool {
        return _.reserved == 0 && _.kind == 1;
    }
}

/// `.ico` file directory entry (`ICONDIRENTRY`, 16 bytes).
@c pub struct Entry {
    width: u8 = 0,
    height: u8 = 0,
    color_count: u8 = 0,
    reserved: u8 = 0,
    planes: u16 = 0,
    bit_count: u16 = 0,
    bytes_in_res: u32 = 0,
    image_offset: u32 = 0,
}

/// Byte size of an `.ico` `Header`.
pub const HEADER_SIZE: usize = @sizeOf(Header);

/// Byte offset of `image_offset` inside `Entry` (prefix copied into `GRPICONDIRENTRY`).
pub const ENTRY_PREFIX_LEN: usize = @offsetOf(Entry, "image_offset");

/// Byte size of each `GRPICONDIRENTRY` (`ENTRY_PREFIX_LEN + @sizeOf(u16)` = 14 bytes).
pub const GROUP_ENTRY_SIZE: usize = ENTRY_PREFIX_LEN + @sizeOf(u16);

/// Maximum number of `RT_ICON` resource IDs (`1..=u16::MAX`).
pub const MAX_IMAGE_ID: u32 = std.math.maxInt(u16);

/// Parses a `Header` from the leading 6 bytes of `bytes`, or `null` if too short.
pub fn readHeader(bytes: []const u8): Header? {
    if (bytes.len < HEADER_SIZE) {
        return null;
    }
    return std.mem.bytesToValue(Header, bytes[0..HEADER_SIZE]);
}

/// Iterator yielding the `RT_ICON` resource IDs `1..=65535`.
pub struct ImageIdIter {
    next_id: u32 = 1,

    fn next(*_): u16? {
        if (_.next_id > MAX_IMAGE_ID) {
            return null;
        }
        const id: u16 = @intCast(_.next_id);
        _.next_id += 1;
        return id;
    }
}

/// Returns an iterator over the IDs of the images (`RT_ICON` resources: `1..=u16::MAX`).
pub fn imageIds(): ImageIdIter {
    return ImageIdIter{ next_id: 1 };
}

/// Owned RAII byte buffer holding an encoded `RT_GROUP_ICON` directory, freed via `~init()`.
pub struct GroupBytes {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): GroupBytes {
        return GroupBytes{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn initCapacity(cap: usize): GroupBytes {
        let buf = GroupBytes.init();
        if (cap > 0) {
            buf.reserve(cap);
        }
        return buf;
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
        let new_cap: usize = if (_.cap_val == 0) 32 else _.cap_val;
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

/// Encodes the `RT_GROUP_ICON` directory: the header followed by each entry's fields
/// before `image_offset` paired with its 1-based `u16` `RT_ICON` resource ID.
pub fn encodeGroup(header: Header, entries: []const Entry): GroupBytes {
    const entry_count = @min(entries.len, MAX_IMAGE_ID);
    const capacity = HEADER_SIZE + entry_count * GROUP_ENTRY_SIZE;
    let group = GroupBytes.initCapacity(capacity);

    let header_copy = header;
    group.appendSlice(std.mem.asBytes(&header_copy));

    let ids = imageIds();
    for (entry of entries) {
        const id = ids.next() ?? break;
        let entry_copy = entry;
        const entry_bytes = std.mem.asBytes(&entry_copy);
        group.appendSlice(entry_bytes[0..ENTRY_PREFIX_LEN]);
        let id_copy = id;
        group.appendSlice(std.mem.asBytes(&id_copy));
    }

    return group;
}
