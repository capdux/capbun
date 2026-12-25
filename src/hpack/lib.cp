// Source: bun-v1.5.0 src/hpack/lib.rs | Eco: standalone
//! HPACK, the header compression of HTTP/2 (RFC 7541). Parts derive from ls-hpack (LICENSE.md).

import * as decoder_mod from "./decoder.cp";
import * as dynamic_table_mod from "./dynamic_table.cp";
import * as encoder_mod from "./encoder.cp";
import * as error_mod from "./error.cp";
import * as huffman_mod from "./huffman.cp";
import * as integer_mod from "./integer.cp";
import * as static_table_mod from "./static_table.cp";

pub const decoder = decoder_mod;
pub const dynamic_table = dynamic_table_mod;
pub const encoder = encoder_mod;
pub const error_types = error_mod;
pub const huffman = huffman_mod;
pub const integer = integer_mod;
pub const static_table = static_table_mod;

pub type Decoder = decoder_mod.Decoder;
pub type Field = decoder_mod.Field;
pub type Fields = decoder_mod.Fields;
pub type Block = encoder_mod.Block;
pub type Encoder = encoder_mod.Encoder;
pub type Indexing = encoder_mod.Indexing;
pub type HpackError = error_mod.Error;
pub const staticName = static_table_mod.name;

/// The initial value of `SETTINGS_HEADER_TABLE_SIZE` (RFC 9113 §6.5.2).
pub const DEFAULT_TABLE_SIZE: usize = 4096;

/// Of a name and its value together, for a `Decoder`.
pub const MAX_FIELD_LEN: usize = 65536;

inline fn endsEqual(comptime N: usize, a: []const u8, b: []const u8): bool {
    const a_first = a[0..N];
    const b_first = b[0..N];
    const a_last = a[a.len - N ..];
    const b_last = b[b.len - N ..];
    return std.mem.eql(u8, a_first, b_first) && std.mem.eql(u8, a_last, b_last);
}

/// `a == b` without a call for what is short.
pub inline fn equal(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    const len = a.len;
    if (len == 0) return true;
    if (len == 1) return endsEqual(1, a, b);
    if (len < 4) return endsEqual(2, a, b);
    if (len < 8) return endsEqual(4, a, b);
    if (len < 16) return endsEqual(8, a, b);
    if (len <= 32) return endsEqual(16, a, b);
    return std.mem.eql(u8, a, b);
}

/// `table[index % N]`, which the compiler knows to be in bounds.
pub inline fn wrapped(comptime T: type, comptime N: usize, table: *const [N]T, index: usize): T {
    comptime {
        std.debug.assert(N > 0 && (N & (N - 1)) == 0);
    }
    return table.*[index % N];
}

pub inline fn wrappedMut(comptime T: type, comptime N: usize, table: *[N]T, index: usize): *T {
    comptime {
        std.debug.assert(N > 0 && (N & (N - 1)) == 0);
    }
    return &table.*[index % N];
}

fn testEqualLooksAtEveryByte(): bool {
    let buf_a: [72]u8 = undefined;
    let buf_b: [72]u8 = undefined;
    @memset(buf_a[0..72], 0);
    @memset(buf_b[0..72], 0);
    let len: usize = 0;
    while (len < 70) : (len += 1) {
        if (!equal(buf_a[0..len], buf_b[0..len])) return false;
        if (equal(buf_a[0..len], buf_b[0 .. len + 1])) return false;
        let at: usize = 0;
        while (at < len) : (at += 1) {
            buf_b[at] = 1;
            const eq = equal(buf_a[0..len], buf_b[0..len]);
            buf_b[at] = 0;
            if (eq) return false;
        }
    }
    return true;
}
