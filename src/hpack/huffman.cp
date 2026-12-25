// Source: bun-v1.5.0 src/hpack/huffman.rs | Eco: standalone
//! The Huffman code of string literals (RFC 7541 §5.2).

import * as err_mod from "./error.cp";

pub type HpackError = err_mod.Error;

/// How far both directions may write past their result.
pub const SLACK: usize = 8;

const SHORTEST: usize = 5;
const LONGEST: usize = 30;
const EOS: usize = 256;

/// Appendix B. The code is canonical, so the rest follows from these.
const LENGTHS: [257]u8 = @as([257]u8, [
    13, 23, 28, 28, 28, 28, 28, 28, 28, 24, 30, 28, 28, 30, 28, 28,
    28, 28, 28, 28, 28, 28, 30, 28, 28, 28, 28, 28, 28, 28, 28, 28,
     6, 10, 10, 12, 13,  6,  8, 11, 10, 10,  8, 11,  8,  6,  6,  6,
     5,  5,  5,  6,  6,  6,  6,  6,  6,  6,  7,  8, 15,  6, 12, 10,
    13,  6,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,  7,
     7,  7,  7,  7,  7,  7,  7,  7,  8,  7,  8, 13, 19, 13, 14,  6,
    15,  5,  6,  5,  6,  5,  6,  6,  6,  5,  7,  7,  6,  6,  6,  5,
     6,  7,  6,  5,  5,  6,  7,  7,  7,  7,  7, 15, 11, 14, 13, 28,
    20, 22, 20, 20, 22, 22, 22, 23, 22, 23, 23, 23, 23, 23, 24, 23,
    24, 24, 22, 23, 24, 23, 23, 23, 23, 21, 22, 23, 22, 23, 23, 24,
    22, 21, 20, 22, 22, 23, 23, 21, 23, 22, 22, 24, 21, 22, 23, 23,
    21, 21, 22, 21, 23, 22, 23, 23, 20, 22, 22, 22, 23, 22, 22, 23,
    26, 26, 20, 19, 22, 23, 22, 25, 26, 26, 26, 27, 27, 26, 24, 25,
    19, 21, 26, 27, 27, 26, 27, 24, 21, 21, 26, 26, 28, 27, 27, 27,
    20, 24, 20, 21, 22, 21, 21, 23, 22, 22, 25, 25, 24, 24, 26, 23,
    26, 27, 26, 26, 27, 27, 27, 27, 27, 28, 27, 27, 27, 27, 27, 26,
    30,
]);

/// The codes of one length. They are in the highest bits, like all codes here.
struct Group {
    last_code: u64,
    last_position: u8,
}

struct Canonical {
    codes: [EOS]u64,
    symbols: [EOS]u8,
    groups: [32]Group,
}

fn buildCanonical(): Canonical {
    @setEvalBranchQuota(50000);
    const empty = Group{ last_code: 0, last_position: 0 };
    let canonical = Canonical{
        codes: [@as(u64, 0); EOS],
        symbols: [@as(u8, 0); EOS],
        groups: [empty; 32],
    };
    let code: u64 = 0;
    let position: usize = 0;
    let length: usize = SHORTEST;
    while (length <= LONGEST) : (length += 1) {
        let symbol: usize = 0;
        while (symbol < EOS) : (symbol += 1) {
            if (usize(LENGTHS[symbol]) == length) {
                canonical.codes[symbol] = code;
                canonical.symbols[position] = @intCast(symbol);
                code += @as(u64, 1) << @as(u6, @intCast(64 - length));
                position += 1;
            }
        }
        canonical.groups[length] = Group{
            last_code: code - 1,
            last_position: @intCast(position - 1),
        };
    }
    return canonical;
}

const CANONICAL: Canonical = buildCanonical();
const SYMBOLS: [EOS]u8 = CANONICAL.symbols;
const GROUPS: [32]Group = CANONICAL.groups;

const LENGTH_BITS: u6 = 5;

fn buildCodes(): [EOS]u64 {
    let codes: [EOS]u64 = CANONICAL.codes;
    let symbol: usize = 0;
    while (symbol < EOS) : (symbol += 1) {
        codes[symbol] |= u64(LENGTHS[symbol]);
    }
    return codes;
}

/// With their lengths in the lowest `LENGTH_BITS` bits.
const CODES: [EOS]u64 = buildCodes();

struct BitsCount {
    bits: u64,
    count: u8,
}

/// Bits on their way to `out`.
struct Writer {
    out: []u8,
    bits: u64,
    count: u8,

    fn with(symbols: []const u8): BitsCount {
        let count: u64 = if (symbols.len > 0) CODES[usize(symbols[0])] else 0;
        let bits: u64 = (count >> LENGTH_BITS) << LENGTH_BITS;
        let i: usize = 1;
        while (i < symbols.len) : (i += 1) {
            const code = CODES[usize(symbols[i])];
            bits |= code >> @as(u6, @truncate(count));
            count = count +% code;
        }
        return BitsCount{
            bits: _.bits | (bits >> @as(u6, @truncate(_.count))),
            count: @as(u8, @truncate(count)) + _.count,
        };
    }

    /// Stays where it is if there are too many bits, or too little room.
    fn store(*_, bc: BitsCount): bool {
        if (_.out.len < 8) return false;
        std.mem.writeInt(u64, _.out[0..8], bc.bits, .big);
        const whole_bytes = bc.count / 8;
        if (whole_bytes >= 8) return false;
        _.out = _.out[usize(whole_bytes)..];
        _.bits = bc.bits << @as(u6, @intCast(8 * whole_bytes));
        _.count = bc.count % 8;
        return true;
    }

    /// Takes `group_len` symbols at a time off `text` for as long as they fit.
    fn storeGroups(*_, comptime group_len: usize, text_in: []const u8): []const u8 {
        let text = text_in;
        while (text.len >= group_len) {
            const group = text[0..group_len];
            if (!_.store(_.with(group))) break;
            text = text[group_len..];
        }
        return text;
    }
}

/// Returns the length of the result, or `null` if that is longer than `out` without its `SLACK`.
pub fn encode(text_in: []const u8, out: []u8): usize? {
    const PLAIN_GROUP_LEN: usize = 7;
    const GROUP_LEN: usize = 5;
    let text = text_in;
    const out_len = out.len;
    let writer = Writer{
        out: out,
        bits: 0,
        count: 0,
    };
    text = writer.storeGroups(PLAIN_GROUP_LEN, text);
    while (text.len > 0) {
        text = writer.storeGroups(GROUP_LEN, text);
        if (writer.out.len < text.len * SHORTEST / 8 + SLACK) return null;
        const take_n = @min(GROUP_LEN, text.len);
        let i: usize = 0;
        while (i < take_n) : (i += 1) {
            if (!writer.store(writer.with(text[i .. i + 1]))) return null;
        }
        text = text[take_n..];
    }
    const max_u64: u64 = std.math.maxInt(u64);
    const padded = writer.bits | (max_u64 >> @as(u6, @truncate(writer.count)));
    const aligned_count: u8 = (writer.count + 7) & ~@as(u8, 7);
    if (!writer.store(BitsCount{ bits: padded, count: aligned_count })) return null;
    const left = writer.out.len;
    if (left >= SLACK) return out_len - left;
    return null;
}

/// The most that `len` bytes decode to.
pub fn maxDecodedLen(len: usize): usize {
    return len * 8 / SHORTEST;
}

const LOOKUP_BITS: usize = 12;
const LOOKUPS_PER_STEP: usize = 4;

comptime {
    std.debug.assert(LOOKUP_BITS * (LOOKUPS_PER_STEP + 1) <= 64 && 2 * LOOKUPS_PER_STEP <= SLACK);
}

/// What a lookup takes of a code that is too long for it. The next one goes by the tail.
const HEAD_BITS: usize = 3;
/// Such a code starts with ten ones.
const TAILS: usize = @as(usize, 1) << (LOOKUP_BITS - (10 - HEAD_BITS));

/// Set if a new code follows. Also how many bytes of `LOOKUP` to skip then.
const ENDS_CODE: u32 = @intCast(TAILS * @sizeOf(u32));
/// Out of reach of the sum of three `ENDS_CODE`.
const SYMBOL_BITS_AT: u5 = @intCast(std.math.log2_int(u32, ENDS_CODE) + 2);

comptime {
    std.debug.assert(64 <= ENDS_CODE && (@as(u32, 64) << SYMBOL_BITS_AT) <= std.math.maxInt(u16));
}

/// From the lowest bit: code bits, `ENDS_CODE`, symbol bits, and up to two symbols.
fn entry(symbols: usize, count: usize, length: usize): u32 {
    const val: u32 = @intCast((symbols << 16) | ((8 * count) << SYMBOL_BITS_AT) | length);
    return val | ENDS_CODE;
}

fn buildLookup(): [TAILS + (1 << LOOKUP_BITS)]u32 {
    @setEvalBranchQuota(600_000);
    const total: usize = TAILS + (@as(usize, 1) << LOOKUP_BITS);
    const mask: usize = (@as(usize, 1) << LOOKUP_BITS) - 1;
    let lookup: [total]u32 = [@as(u32, 0); total];
    let count: usize = 1;
    while (count <= 2) : (count += 1) {
        const limit: usize = @as(usize, 1) << @as(u6, @intCast(8 * count));
        let symbols: usize = 0;
        while (symbols < limit) : (symbols += 1) {
            const first = symbols % EOS;
            const second = symbols / EOS;
            let code: u64 = CANONICAL.codes[first];
            let length: usize = usize(LENGTHS[first]);
            if (count == 2) {
                code |= CANONICAL.codes[second] >> @as(u6, @intCast(length));
                length += usize(LENGTHS[second]);
            }
            let row: usize = TAILS;
            if (count == 1 && length > LOOKUP_BITS) {
                const idx: usize = @intCast((~code) >> (64 - LOOKUP_BITS));
                lookup[row + idx] = @intCast(HEAD_BITS);
                code <<= HEAD_BITS;
                length -= HEAD_BITS;
                row = 0;
            }
            if (length <= LOOKUP_BITS) {
                let index: usize = @intCast(code >> (64 - LOOKUP_BITS));
                const end = index + (@as(usize, 1) << @as(u6, @intCast(LOOKUP_BITS - length)));
                while (index < end) : (index += 1) {
                    const at = row + ((~index) & mask);
                    std.debug.assert((at < TAILS) == (row < TAILS));
                    lookup[at] = entry(symbols, count, length);
                }
            }
        }
    }
    return lookup;
}

/// By the next `LOOKUP_BITS` bits of a `Reader`, first for tails: an `entry`, or else bits to take.
const LOOKUP: [TAILS + (1 << LOOKUP_BITS)]u32 = buildLookup();

struct Reader {
    out: []u8,
    written: usize,
    /// The next bit is the highest. All are inverted, which makes padding of shifted zeros.
    bits: u64,
    /// How many of `bits` are from bytes that the caller has moved past.
    count: u32,
    /// As wide as the address that it goes into.
    last_entry: u64,

    /// Makes all of `bits` valid. `next` is what follows those that are counted.
    fn fill(*_, next: u64) {
        _.bits |= next >> @as(u6, @truncate(_.count));
    }

    fn lookUp(*_): u32 {
        const offset: usize = @intCast((_.last_entry & u64(ENDS_CODE)) / @sizeOf(u32));
        const idx: usize = @intCast(_.bits >> (64 - LOOKUP_BITS));
        const ent = LOOKUP[offset + idx];
        _.last_entry = u64(ent);
        return ent;
    }

    /// Returns how many bytes of `next` are counted now.
    fn step(*_, next: u64): u32!HpackError {
        let sum: u32 = _.lookUp();
        _.fill(next);
        const taken: u32 = ((@as(u32, 63) - _.count) / 8) % 8;
        let lookups_left: usize = LOOKUPS_PER_STEP - 1;
        if (sum == 0 || (_.bits >> (64 - HEAD_BITS - LOOKUP_BITS)) == 0) {
            const head_bits: u32 = @as(u32, @intCast(HEAD_BITS)) - sum;
            const lc = longCode(~(_.bits >> @as(u6, @truncate(head_bits))));
            if (v := lc) {
                _.last_entry = v;
            } else {
                return error.Malformed;
            }
            sum = @as(u32, @truncate(_.last_entry)) - head_bits;
            lookups_left = 0;
        }
        let symbols: u64 = u64(sum >> 16);
        _.bits = _.bits << @as(u6, @truncate(sum));
        let i: usize = 0;
        while (i < lookups_left) : (i += 1) {
            const ent = _.lookUp();
            symbols |= u64(ent >> 16) << @as(u6, @truncate(sum >> SYMBOL_BITS_AT));
            _.bits = _.bits << @as(u6, @truncate(ent));
            sum = sum +% ent;
        }
        if (_.written + 8 > _.out.len) return error.FieldTooLong;
        std.mem.writeInt(u64, _.out[_.written..][0..8], symbols, .little);
        _.written += usize(@as(u16, @truncate(sum)) >> SYMBOL_BITS_AT) / 8;
        _.count = (_.count | 56) - (sum % 64);
        return taken;
    }
}

/// An `entry` for the code that `bits` starts with, too long for two lookups, unless EOS.
fn longCode(bits: u64): u64? {
    let length: usize = HEAD_BITS + LOOKUP_BITS + 1;
    while (length <= LONGEST) : (length += 1) {
        const group = GROUPS[length & 31];
        if (bits <= group.last_code) {
            const before_last = (group.last_code - bits) >> @as(u6, @intCast(64 - length));
            const position = usize(group.last_position) - usize(before_last);
            return u64(entry(usize(SYMBOLS[position & 255]), 1, length));
        }
    }
    return null;
}

/// `context` ends with `encoded`. Returns decoded length, which may reach into `SLACK` of `out`.
pub fn decode(encoded_in: []const u8, context: []const u8, out: []u8): usize!HpackError {
    let encoded = encoded_in;
    let reader = Reader{
        out: out,
        written: 0,
        bits: 0,
        count: 0,
        last_entry: u64(ENDS_CODE),
    };
    if (encoded.len >= 8) {
        reader.fill(~std.mem.readInt(u64, encoded[0..8], .big));
    }
    while (encoded.len >= 8) {
        const next_val = ~std.mem.readInt(u64, encoded[0..8], .big);
        const taken = reader.step(next_val)?;
        if (usize(taken) <= encoded.len) {
            encoded = encoded[usize(taken)..];
        } else {
            encoded = encoded[encoded.len..];
        }
    }
    let last: u64 = 0;
    if (context.len >= 8) {
        last = std.mem.readInt(u64, context[context.len - 8 ..][0..8], .big);
    } else {
        for (byte of context) {
            last = (last << 8) | u64(byte);
        }
    }
    let next: u64 = ((~last) << 8) << @as(u6, @intCast(56 - 8 * encoded.len));
    let left: i64 = i64(reader.count) + @as(i64, @intCast(8 * encoded.len));
    reader.fill(next);
    while ((reader.bits | next) != 0) {
        const before = reader.count | 56;
        const taken = reader.step(next)?;
        next <<= @as(u6, @intCast(8 * taken));
        left -= i64(before - reader.count);
    }
    if ((reader.last_entry & u64(ENDS_CODE)) == 0) {
        left += @as(i64, @intCast(HEAD_BITS));
    }
    if (left >= 0 && left < 8) return reader.written;
    return error.Malformed;
}
