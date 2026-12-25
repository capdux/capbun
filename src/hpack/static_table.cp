// Source: bun-v1.5.0 src/hpack/static_table.rs | Eco: standalone
//! RFC 7541 Appendix A.

pub const LEN: usize = 61;

pub struct Entry {
    name: []const u8,
    value: []const u8,
}

pub struct Slot {
    first: u8,
    count: u8,
}

pub struct Range {
    start: u8,
    end: u8,
}

/// From index 1 on.
const ENTRIES: [LEN]Entry = [
    Entry{ name: ":authority", value: "" },
    Entry{ name: ":method", value: "GET" },
    Entry{ name: ":method", value: "POST" },
    Entry{ name: ":path", value: "/" },
    Entry{ name: ":path", value: "/index.html" },
    Entry{ name: ":scheme", value: "http" },
    Entry{ name: ":scheme", value: "https" },
    Entry{ name: ":status", value: "200" },
    Entry{ name: ":status", value: "204" },
    Entry{ name: ":status", value: "206" },
    Entry{ name: ":status", value: "304" },
    Entry{ name: ":status", value: "400" },
    Entry{ name: ":status", value: "404" },
    Entry{ name: ":status", value: "500" },
    Entry{ name: "accept-charset", value: "" },
    Entry{ name: "accept-encoding", value: "gzip, deflate" },
    Entry{ name: "accept-language", value: "" },
    Entry{ name: "accept-ranges", value: "" },
    Entry{ name: "accept", value: "" },
    Entry{ name: "access-control-allow-origin", value: "" },
    Entry{ name: "age", value: "" },
    Entry{ name: "allow", value: "" },
    Entry{ name: "authorization", value: "" },
    Entry{ name: "cache-control", value: "" },
    Entry{ name: "content-disposition", value: "" },
    Entry{ name: "content-encoding", value: "" },
    Entry{ name: "content-language", value: "" },
    Entry{ name: "content-length", value: "" },
    Entry{ name: "content-location", value: "" },
    Entry{ name: "content-range", value: "" },
    Entry{ name: "content-type", value: "" },
    Entry{ name: "cookie", value: "" },
    Entry{ name: "date", value: "" },
    Entry{ name: "etag", value: "" },
    Entry{ name: "expect", value: "" },
    Entry{ name: "expires", value: "" },
    Entry{ name: "from", value: "" },
    Entry{ name: "host", value: "" },
    Entry{ name: "if-match", value: "" },
    Entry{ name: "if-modified-since", value: "" },
    Entry{ name: "if-none-match", value: "" },
    Entry{ name: "if-range", value: "" },
    Entry{ name: "if-unmodified-since", value: "" },
    Entry{ name: "last-modified", value: "" },
    Entry{ name: "link", value: "" },
    Entry{ name: "location", value: "" },
    Entry{ name: "max-forwards", value: "" },
    Entry{ name: "proxy-authenticate", value: "" },
    Entry{ name: "proxy-authorization", value: "" },
    Entry{ name: "range", value: "" },
    Entry{ name: "referer", value: "" },
    Entry{ name: "refresh", value: "" },
    Entry{ name: "retry-after", value: "" },
    Entry{ name: "server", value: "" },
    Entry{ name: "set-cookie", value: "" },
    Entry{ name: "strict-transport-security", value: "" },
    Entry{ name: "transfer-encoding", value: "" },
    Entry{ name: "user-agent", value: "" },
    Entry{ name: "vary", value: "" },
    Entry{ name: "via", value: "" },
    Entry{ name: "www-authenticate", value: "" },
];

/// By index. The others are empty.
const BY_INDEX: [64]Entry = buildByIndex();

fn buildByIndex(): [64]Entry {
    let table: [64]Entry = [Entry{ name: "", value: "" }; 64];
    let at: usize = 0;
    while (at < LEN) : (at += 1) {
        table[at + 1] = ENTRIES[at];
    }
    return table;
}

const SLOTS: usize = 128;

/// Differs for all names of the table.
fn slot(name_bytes: []const u8): usize {
    if (name_bytes.len == 0) return 0;
    const first: u32 = u32(name_bytes[0]);
    const last: u32 = u32(name_bytes[name_bytes.len - 1]);
    const len_u8: u8 = @truncate(name_bytes.len);
    const key: u32 = (first << 16) | (last << 8) | u32(len_u8);
    return usize((key *% 0xdc58_fbb5) >> (32 - 7));
}

/// The first index of a name and how many entries have it, or zeros.
const BY_SLOT: [SLOTS]Slot = buildBySlot();

fn buildBySlot(): [SLOTS]Slot {
    @setEvalBranchQuota(10000);
    let table: [SLOTS]Slot = [Slot{ first: 0, count: 0 }; SLOTS];
    let at: usize = 0;
    while (at < LEN) : (at += 1) {
        const idx = slot(ENTRIES[at].name);
        if (table[idx].count == 0) {
            table[idx].first = @intCast(at + 1);
        }
        std.debug.assert(usize(table[idx].first) + usize(table[idx].count) == at + 1);
        table[idx].count += 1;
    }
    return table;
}

/// For a static index other than 0.
pub fn name(index: u8): []const u8 {
    return BY_INDEX[usize(index) & 63].name;
}

pub fn value(index: u8): []const u8 {
    return BY_INDEX[usize(index) & 63].value;
}

/// The indexes of the entries with this name.
pub fn find(wanted: []const u8): Range {
    const s = BY_SLOT[slot(wanted) & (SLOTS - 1)];
    if (std.mem.eql(u8, name(s.first), wanted)) {
        return Range{ start: s.first, end: s.first + s.count };
    }
    return Range{ start: 0, end: 0 };
}
