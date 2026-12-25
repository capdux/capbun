// Source: bun-v1.5.0 src/sema/import_sites/encoders.rs | Eco: standalone
//! Constant-folding encoders for `encodeURIComponent` and `btoa` at import sites.

/// RAII owned byte buffer returned by import-site encoders.
pub struct ByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf {
        return ByteBuf{};
    }

    static fn withCapacity(cap: usize): ByteBuf {
        if (cap == 0) return ByteBuf{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, cap) catch @panic("OOM");
            return ByteBuf{
                ptr: mem.ptr,
                len_val: 0,
                cap_val: mem.len,
            };
        }
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) {
            return "";
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn push(*_, byte: u8) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0)
                    std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM")
                else
                    std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe {
            _.ptr[_.len_val] = byte;
        }
        _.len_val += 1;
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

pub const EncoderFn = *const fn ([]const u8) ByteBuf?;

pub struct EncoderEntry {
    name: []const u8,
    encode: EncoderFn,
}

/// Supported built-in string encoders folded at import sites.
pub const ENCODERS: [2]EncoderEntry = [
    EncoderEntry{ name: "encodeURIComponent", encode: encodeUriComponent },
    EncoderEntry{ name: "btoa", encode: encodeBase64 },
];

/// Looks up an encoder function by its JS global identifier name.
pub fn findEncoder(name: []const u8): EncoderFn? {
    let i: usize = 0;
    while (i < ENCODERS.len) : (i += 1) {
        if (std.mem.eql(u8, ENCODERS[i].name, name)) {
            return ENCODERS[i].encode;
        }
    }
    return null;
}

/// Validates that `text` is well-formed UTF-8 (RFC 3629, rejecting surrogates and overlongs).
pub fn isValidUtf8(text: []const u8): bool {
    let i: usize = 0;
    while (i < text.len) {
        const b0 = text[i];
        if (b0 < 0x80) {
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xDF) {
            if (i + 1 >= text.len) return false;
            if ((text[i + 1] & 0xC0) != 0x80) return false;
            i += 2;
        } else if (b0 >= 0xE0 && b0 <= 0xEF) {
            if (i + 2 >= text.len) return false;
            const b1 = text[i + 1];
            const b2 = text[i + 2];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80) return false;
            if (b0 == 0xE0 && b1 < 0xA0) return false;
            if (b0 == 0xED && b1 >= 0xA0) return false;
            i += 3;
        } else if (b0 >= 0xF0 && b0 <= 0xF4) {
            if (i + 3 >= text.len) return false;
            const b1 = text[i + 1];
            const b2 = text[i + 2];
            const b3 = text[i + 3];
            if ((b1 & 0xC0) != 0x80 || (b2 & 0xC0) != 0x80 || (b3 & 0xC0) != 0x80) return false;
            if (b0 == 0xF0 && b1 < 0x90) return false;
            if (b0 == 0xF4 && b1 >= 0x90) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

const HEX_UPPER: []const u8 = "0123456789ABCDEF";
const BASE64_DIGITS: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn isAsciiAlnum(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z');
}

fn isUriMark(b: u8): bool {
    return switch (b) {
        '-', '_', '.', '!', '~', '*', '\'', '(', ')' => true,
        else => false,
    };
}

/// Implements JS `encodeURIComponent` over UTF-8 bytes; returns `null` for invalid UTF-8.
pub fn encodeUriComponent(text: []const u8): ByteBuf? {
    if (!isValidUtf8(text)) {
        return null;
    }
    let encoded = ByteBuf.withCapacity(text.len);
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const b = text[i];
        if (isAsciiAlnum(b) || isUriMark(b)) {
            encoded.push(b);
        } else {
            encoded.push('%');
            encoded.push(HEX_UPPER[b >> 4]);
            encoded.push(HEX_UPPER[b & 0x0F]);
        }
    }
    return move encoded;
}

/// Implements JS `btoa` over UTF-8 bytes; returns `null` if invalid UTF-8 or any codepoint > 0xFF.
pub fn encodeBase64(text: []const u8): ByteBuf? {
    if (!isValidUtf8(text)) {
        return null;
    }
    let latin1 = ByteBuf.withCapacity(text.len);
    let i: usize = 0;
    while (i < text.len) {
        const b0 = text[i];
        if (b0 < 0x80) {
            latin1.push(b0);
            i += 1;
        } else if (b0 >= 0xC2 && b0 <= 0xC3) {
            const b1 = text[i + 1];
            const cp: u8 = ((b0 & 0x1F) << 6) | (b1 & 0x3F);
            latin1.push(cp);
            i += 2;
        } else {
            return null;
        }
    }
    const bytes = latin1.slice();
    const groups = (bytes.len + 2) / 3;
    let encoded = ByteBuf.withCapacity(groups * 4);
    let pos: usize = 0;
    while (pos < bytes.len) {
        const rem = bytes.len - pos;
        const group_len: usize = if (rem >= 3) 3 else rem;
        let joined: u32 = 0;
        let k: usize = 0;
        while (k < group_len) : (k += 1) {
            joined = (joined << 8) | @as(u32, bytes[pos + k]);
        }
        const shift_amt: u5 = @intCast(8 * (3 - group_len));
        const word = joined << shift_amt;
        let place: usize = 0;
        while (place < 4) : (place += 1) {
            if (place <= group_len) {
                const s: u5 = @intCast(18 - 6 * place);
                const idx: usize = @intCast((word >> s) & 63);
                encoded.push(BASE64_DIGITS[idx]);
            } else {
                encoded.push('=');
            }
        }
        pos += group_len;
    }
    return move encoded;
}
