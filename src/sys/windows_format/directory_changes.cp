// Source: bun-v1.5.0 src/sys/windows_format/directory_changes.rs | Eco: standalone
//! Parser for `FILE_NOTIFY_INFORMATION` records.

const NAME_OFFSET: usize = 12;

/// RAII owned UTF-16 buffer with automatic `~init()` cleanup.
pub struct WideBuf {
    ptr: [*]u16! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): WideBuf { return WideBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u16 {
        if (_.len_val == 0) { let empty: [0]u16 = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u16, new_cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
            _.ptr = mem.ptr;
            _.cap_val = mem.len;
        }
    }
    fn push(*_, unit: u16) { _.reserve(1); unsafe { _.ptr[_.len_val] = unit; } _.len_val += 1; }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

fn readU16LE(bytes: []const u8, offset: usize): u16 {
    return u16(bytes[offset]) | (u16(bytes[offset + 1]) << 8);
}

fn readU32LE(bytes: []const u8, offset: usize): u32 {
    return u32(bytes[offset]) | (u32(bytes[offset + 1]) << 8) | (u32(bytes[offset + 2]) << 16) | (u32(bytes[offset + 3]) << 24);
}

pub struct Change {
    action: u32,
    /// Relative to the watched directory.
    name: WideBuf,

    fn eql(other: Change): bool {
        if (_.action != other.action) return false;
        return std.mem.eql(u16, _.name.slice(), other.name.slice());
    }
    ~init() { _.name.~init(); }
}

pub struct InvalidRecord {}

pub union(enum) ParseItem {
    ok: Change,
    invalid: InvalidRecord,
}

struct ParsedRecord {
    change: Change,
    next: ([]const u8)?,
}

fn parseRecord(record: []const u8): ParsedRecord? {
    if (record.len < NAME_OFFSET) return null;
    const next_offset = usize(readU32LE(record, 0));
    const action = readU32LE(record, 4);
    const name_len = usize(readU32LE(record, 8));

    const tail = record[NAME_OFFSET..];
    if (name_len > tail.len || (name_len & 1) != 0) return null;
    const name_bytes = tail[0..name_len];

    let name = WideBuf.init();
    let pos: usize = 0;
    while (pos < name_bytes.len) : (pos += 2) {
        const unit = readU16LE(name_bytes, pos);
        if (unit == 0) break;
        name.push(unit);
    }

    const change = Change{ action: action, name: move name };
    if (next_offset == 0) {
        return ParsedRecord{ change: move change, next: null };
    } else if (next_offset >= NAME_OFFSET + name_bytes.len && next_offset <= record.len) {
        return ParsedRecord{ change: move change, next: record[next_offset..] };
    }
    return null;
}

/// Iterator over `FILE_NOTIFY_INFORMATION` records. Stops after the first invalid record.
pub struct ChangeIter {
    rest: ([]const u8)?,

    static fn init(bytes: []const u8): ChangeIter { return ChangeIter{ rest: bytes }; }
    fn next(*_): ParseItem? {
        const current = _.rest;
        if (current == null) return null;
        _.rest = null;
        if (parsed := parseRecord(current.?)) {
            _.rest = parsed.next;
            return ParseItem{ ok: move parsed.change };
        }
        return ParseItem{ invalid: InvalidRecord{} };
    }
}

/// Stops after the first invalid record.
pub fn parse(bytes: []const u8): ChangeIter { return ChangeIter.init(bytes); }
