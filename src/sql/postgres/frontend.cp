// Source: bun-v1.5.0 src/sql/postgres/frontend.rs | Eco: standalone

pub err FrontendErr {
    InvalidMessageLength,
    TooManyParameters,
}

pub const SYNC: [5]u8 = ['S', 0, 0, 0, 0x04];
pub const TERMINATE: [5]u8 = ['X', 0, 0, 0, 0x04];
/// The unnamed portal, with no limit on the rows.
pub const EXECUTE_AND_SYNC: [15]u8 = ['E', 0, 0, 0, 0x09, 0, 0, 0, 0, 0, 'S', 0, 0, 0, 0x04];
pub const SSL_REQUEST: [8]u8 = [0, 0, 0, 8, 0x04, 0xd2, 0x16, 0x2f];

/// RAII growable byte buffer for Postgres frontend wire messages.
pub struct WireBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): WireBuf { return WireBuf{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn sliceMut(*_): []u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u8 = undefined;
        return empty[0..0];
    }

    fn reserve(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap) return;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) { new_cap *= 2; }
        unsafe {
            let mem = std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM");
            if (_.len_val > 0) {
                if (old := _.ptr) {
                    @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                    std.heap.c_allocator.free(old[0.._.cap]);
                }
            }
            _.ptr = mem.ptr;
            _.cap = new_cap;
        }
    }

    fn push(*_, byte: u8) {
        _.reserve(1);
        if (*p := _.ptr) { unsafe { p[_.len_val] = byte; } _.len_val += 1; }
    }

    fn extendFromSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        _.reserve(bytes.len);
        if (*p := _.ptr) { unsafe { @memcpy(p[_.len_val.._.len_val + bytes.len], bytes); } _.len_val += bytes.len; }
    }

    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Where an Int32 length goes once what it counts is written.
pub struct Length {
    at: usize,

    static fn reserve(out: *WireBuf): Length {
        const at = out.len();
        const zeros: [4]u8 = [0, 0, 0, 0];
        out.extendFromSlice(&zeros);
        return Length{ at: at };
    }

    /// Of a message: it counts itself.
    fn endMessage(out: []u8): void!FrontendErr { return _.fill(out, out.len - _.at); }
    fn endValue(out: []u8): void!FrontendErr { return _.fill(out, out.len - _.at - 4); }

    fn fill(out: []u8, length: usize): void!FrontendErr {
        if (length > @as(usize, std.math.maxInt(i32))) return error.InvalidMessageLength;
        const len_i32: i32 = @intCast(length);
        std.mem.writeInt(i32, out[_.at.._.at + 4][0..4], len_i32, .big);
    }
}

pub fn begin(out: *WireBuf, tag: u8): Length {
    out.push(tag);
    return Length.reserve(out);
}

pub fn count(out: *WireBuf, cnt: usize): void!FrontendErr {
    if (cnt > @as(usize, std.math.maxInt(u16))) return error.TooManyParameters;
    let buf: [2]u8 = std.mem.zeroes([2]u8);
    std.mem.writeInt(u16, &buf, @intCast(cnt), .big);
    out.extendFromSlice(&buf);
}

pub fn message(out: *WireBuf, tag: u8, body: []const []const u8): void!FrontendErr {
    const length = begin(out, tag);
    for (part of body) { out.extendFromSlice(part); }
    return length.endMessage(out.sliceMut());
}

pub fn query(out: *WireBuf, text: []const u8): void!FrontendErr { const p: [2][]const u8 = [text, "\x00"]; return message(out, 'Q', &p); }
pub fn describeStatement(out: *WireBuf, name: []const u8): void!FrontendErr { const p: [3][]const u8 = ["S", name, "\x00"]; return message(out, 'D', &p); }
pub fn closeStatement(out: *WireBuf, name: []const u8): void!FrontendErr { const p: [3][]const u8 = ["S", name, "\x00"]; return message(out, 'C', &p); }
pub fn copyData(out: *WireBuf, data: []const u8): void!FrontendErr { const p: [1][]const u8 = [data]; return message(out, 'd', &p); }
pub fn copyFail(out: *WireBuf, reason: []const u8): void!FrontendErr { const p: [2][]const u8 = [reason, "\x00"]; return message(out, 'f', &p); }

pub fn parse(out: *WireBuf, name: []const u8, text: []const u8, types: []const u32): void!FrontendErr {
    const length = begin(out, 'P');
    out.extendFromSlice(name); out.push(0);
    out.extendFromSlice(text); out.push(0);
    count(out, types.len)?;
    let oid_buf: [4]u8 = std.mem.zeroes([4]u8);
    for (oid of types) { std.mem.writeInt(u32, &oid_buf, oid, .big); out.extendFromSlice(&oid_buf); }
    return length.endMessage(out.sliceMut());
}
