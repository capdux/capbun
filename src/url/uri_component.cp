// Source: bun-v1.5.0 src/url/uri_component.rs | Eco: standalone
// Percent-encoding of JavaScript strings (`encodeURIComponent` / `decodeURIComponent`).

pub struct UriBuf {
    ptr: [*]u8!? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn init(): UriBuf { return UriBuf{}; }

    ~init() {
        if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; }
    }

    fn slice(): []const u8 { if (p := _.ptr) return unsafe { p[0.._.len] }; return ""; }

    fn ensure(*_, extra: usize)! {
        const needed = _.len + extra;
        if (needed <= _.cap) return;
        let next_cap = if (_.cap == 0) @as(usize, 64) else _.cap * 2;
        while (next_cap < needed) next_cap *= 2;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, next_cap)?;
            if (p := _.ptr) { if (_.len > 0) @memcpy(mem[0.._.len], p[0.._.len]); std.heap.c_allocator.free(p[0.._.cap]); }
            _.ptr = mem.ptr; _.cap = next_cap;
        }
    }

    fn append(*_, data: []const u8)! {
        if (data.len == 0) return;
        _.ensure(data.len)?;
        if (p := _.ptr) { unsafe { @memcpy(p[_.len .. _.len + data.len], data); } _.len += data.len; }
    }
}

pub struct ByteRange { start: u8, end: u8 }

pub struct ByteSet {
    bits: [4]u64 = [0, 0, 0, 0],

    static fn init(ranges: []const ByteRange): ByteSet {
        let bits: [4]u64 = [0, 0, 0, 0];
        for (r of ranges) {
            let b: u16 = r.start;
            while (b <= r.end) : (b += 1) {
                bits[b >> 6] |= @as(u64, 1) << @as(u6, @intCast(b & 63));
            }
        }
        return ByteSet{ bits: bits };
    }

    @inline fn contains(b: u8): bool {
        return (_.bits[b >> 6] & (@as(u64, 1) << @as(u6, @intCast(b & 63)))) != 0;
    }

    fn prefixLen(data: []const u8): usize {
        let i: usize = 0;
        while (i < data.len && _.contains(data[i])) : (i += 1) {}
        return i;
    }
}

fn hexUpper(n: u8): u8 { return if (n < 10) '0' + n else 'A' + (n - 10); }

fn hexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    return null;
}

const MAX_ESCAPED_LENGTH: usize = 4 * 3;

fn escapeCodepoint(cp: u21, to: []u8): usize {
    let utf8: [4]u8 = undefined;
    const n = std.unicode.utf8Encode(cp, &utf8) catch 0;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const b = utf8[i];
        to[i * 3] = '%';
        to[i * 3 + 1] = hexUpper(b >> 4);
        to[i * 3 + 2] = hexUpper(b & 0x0F);
    }
    return n * 3;
}

/// An unpaired surrogate is taken for U+FFFD.
pub struct PercentEncoding {
    encodes_to_itself: ByteSet,
    as_one_byte: [256]u8,
    latin1_lengths: [256]u8,

    static fn keeping(ranges: []const ByteRange): PercentEncoding {
        @setEvalBranchQuota(20000);
        const set = ByteSet.init(ranges);
        let one: [256]u8 = undefined;
        let lens: [256]u8 = undefined;
        let b: u16 = 0;
        while (b < 256) : (b += 1) {
            one[b] = 0;
            lens[b] = 6;
            if (b < 0x80) {
                lens[b] = 3;
                if (set.contains(@intCast(b))) {
                    one[b] = @intCast(b);
                    lens[b] = 1;
                }
            }
        }
        return PercentEncoding{ encodes_to_itself: set, as_one_byte: one, latin1_lengths: lens };
    }

    fn withPlusForSpace(): PercentEncoding {
        let copy = _;
        copy.as_one_byte[' '] = '+';
        copy.latin1_lengths[' '] = 1;
        return copy;
    }

    @inline fn asOneByte(unit: u16): u8 { return _.as_one_byte[@min(unit, 0xff)]; }

    fn encodedLengthLatin1(latin1: []const u8): usize {
        const run = _.encodes_to_itself.prefixLen(latin1);
        let total: usize = run;
        let i: usize = run;
        while (i < latin1.len) : (i += 1) { total += _.latin1_lengths[latin1[i]]; }
        return total;
    }

    fn encodeLatin1(latin1: []const u8, to: *UriBuf)! {
        let rest = latin1;
        let staged: [128]u8 = undefined;
        while (rest.len > 0) {
            const run = _.encodes_to_itself.prefixLen(rest);
            to.append(rest[0..run])?;
            rest = rest[run..];
            if (rest.len == 0) return;
            const chunk_len = @min(rest.len, 64);
            let slen: usize = 0;
            let idx: usize = 0;
            while (idx < chunk_len) : (idx += 1) {
                if (slen > staged.len - MAX_ESCAPED_LENGTH) { to.append(staged[0..slen])?; slen = 0; }
                const b = rest[idx];
                const mapped = _.asOneByte(b);
                if (mapped != 0) { staged[slen] = mapped; slen += 1; }
                else { slen += escapeCodepoint(@as(u21, b), staged[slen..]); }
            }
            to.append(staged[0..slen])?;
            rest = rest[chunk_len..];
        }
    }

    fn encodeUtf16(utf16: []const u16, to: *UriBuf)! {
        let staged: [128]u8 = undefined;
        let slen: usize = 0;
        let idx: usize = 0;
        while (idx < utf16.len) {
            if (slen > staged.len - MAX_ESCAPED_LENGTH) { to.append(staged[0..slen])?; slen = 0; }
            const u = utf16[idx];
            const mapped = _.asOneByte(u);
            if (mapped != 0) { staged[slen] = mapped; slen += 1; idx += 1; continue; }
            let cp: u21 = 0xFFFD;
            if (u >= 0xD800 && u <= 0xDBFF && idx + 1 < utf16.len && utf16[idx + 1] >= 0xDC00 && utf16[idx + 1] <= 0xDFFF) {
                cp = 0x10000 + (@as(u21, u - 0xD800) << 10) + @as(u21, utf16[idx + 1] - 0xDC00);
                idx += 2;
            } else if (u < 0xD800 || u > 0xDFFF) {
                cp = @as(u21, u);
                idx += 1;
            } else {
                idx += 1;
            }
            slen += escapeCodepoint(cp, staged[slen..]);
        }
        to.append(staged[0..slen])?;
    }
}

pub const URI_COMPONENT_RANGES: [8]ByteRange = [
    ByteRange{ start: '!', end: '!' }, ByteRange{ start: '\'', end: '*' },
    ByteRange{ start: '-', end: '.' }, ByteRange{ start: '0', end: '9' },
    ByteRange{ start: 'A', end: 'Z' }, ByteRange{ start: '_', end: '_' },
    ByteRange{ start: 'a', end: 'z' }, ByteRange{ start: '~', end: '~' },
];

pub const URI_COMPONENT: PercentEncoding = comptime PercentEncoding.keeping(&URI_COMPONENT_RANGES);

pub struct EscapedByte { byte: u8, rest: []const u8 }

pub fn takeEscapedByte(input: []const u8): EscapedByte? {
    if (input.len < 3 || input[0] != '%') return null;
    const hi = hexVal(input[1]) ?? return null;
    const lo = hexVal(input[2]) ?? return null;
    return EscapedByte{ byte: (hi << 4) | lo, rest: input[3..] };
}

pub struct DecodedUri {
    buf: UriBuf,
    is_latin1: bool,

    ~init() { _.buf.~init(); }
    fn slice(): []const u8 { return _.buf.slice(); }
}

/// `decodeURIComponent()`, keeping invalid `%` sequences and turning invalid UTF-8 escapes into U+FFFD.
pub fn decode(utf8: []const u8): DecodedUri! {
    let out = UriBuf.init();
    out.ensure(utf8.len)?;
    if (start := std.mem.indexOfScalar(u8, utf8, '%')) {
        out.append(utf8[0..start])?;
        let rest = utf8[start..];
        while (rest.len > 0) {
            if (esc := takeEscapedByte(rest)) {
                rest = esc.rest;
                const lead = esc.byte;
                if (lead < 0x80) { const b: [1]u8 = [lead]; out.append(&b)?; continue; }
                const count: usize = if (lead < 0xF8) @clz(~lead) else 1;
                const z: u8 = 0;
                let seq: [4]u8 = [lead, z, z, z];
                let filled: usize = 1;
                while (filled < count) : (filled += 1) {
                    if (nxt := takeEscapedByte(rest)) {
                        if (nxt.byte >= 0x80 && nxt.byte <= 0xBF) { seq[filled] = nxt.byte; rest = nxt.rest; continue; }
                    }
                    break;
                }
                if (count > 1 && filled == count && std.unicode.utf8ValidateSlice(seq[0..count])) {
                    out.append(seq[0..count])?;
                } else {
                    out.append("\xEF\xBF\xBD")?;
                }
            } else {
                const first: [1]u8 = [rest[0]];
                out.append(&first)?;
                rest = rest[1..];
            }
        }
    } else {
        out.append(utf8)?;
    }
    return DecodedUri{ buf: move out, is_latin1: false };
}
