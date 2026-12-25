// Source: bun-v1.5.0 src/aot/ir/packed_body.rs | Eco: standalone

import gen from "./generated.cp";

pub const Body = gen.Body;

const PACKED: u32 = std.math.maxInt(u32);
const WORDS_PER_CONTROL: usize = 4;
const LENGTHS: [4]usize = [ 0, 1, 2, 4 ];
const MASKS: [4]u32 = [ 0, 0xFF, 0xFFFF, std.math.maxInt(u32) ];
const BYTES_OF_FULL_GROUP: usize = WORDS_PER_CONTROL * 4;

struct Group {
    masks: [4]u32,
    second: u8,
    third: u8,
    fourth: u8,
    bytes: u8,
}

fn buildGroups(): [256]Group {
    @setEvalBranchQuota(20000);
    let groups: [256]Group = undefined;
    let control: usize = 0;
    while (control < 256) : (control += 1) {
        const c0 = control & 3;
        const c1 = (control >> 2) & 3;
        const c2 = (control >> 4) & 3;
        const c3 = control >> 6;
        const total = LENGTHS[c0] + LENGTHS[c1] + LENGTHS[c2] + LENGTHS[c3];
        groups[control] = Group{
            masks: [ MASKS[c0], MASKS[c1], MASKS[c2], MASKS[c3] ],
            second: @intCast(LENGTHS[c0] * 8),
            third: @intCast(LENGTHS[c0] + LENGTHS[c1]),
            fourth: @intCast(LENGTHS[c2] * 8),
            bytes: @intCast(total),
        };
    }
    return groups;
}

const GROUPS: [256]Group = comptime buildGroups();

fn eightBytes(bytes: [BYTES_OF_FULL_GROUP]u8, at: usize): u64 {
    const start = @min(at, BYTES_OF_FULL_GROUP - 8);
    let buf: [8]u8 = undefined;
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        buf[i] = bytes[start + i];
    }
    return std.mem.readInt(u64, &buf, .little);
}

fn foldSign(word: u32): u32 {
    const sign_mask = @as(u32, 0) -% (word >> 31);
    return (word << 1) ^ sign_mask;
}

fn unfoldSign(folded: u32): u32 {
    const sign_mask = @as(u32, 0) -% (folded & 1);
    return (folded >> 1) ^ sign_mask;
}

fn codeOf(folded: u32): u8 {
    const raw = (32 + 7 - @clz(folded)) / 8;
    return @intCast(@min(raw, 3));
}

fn unpackGroup(group: Group, bytes: [BYTES_OF_FULL_GROUP]u8): [4]u32 {
    const first = eightBytes(bytes, 0);
    const third = eightBytes(bytes, @as(usize, group.third));
    const s1: u6 = @intCast(group.second);
    const s3: u6 = @intCast(group.fourth);
    const out: [4]u32 = [
        unfoldSign(@as(u32, @truncate(first)) & group.masks[0]),
        unfoldSign(@as(u32, @truncate(first >> s1)) & group.masks[1]),
        unfoldSign(@as(u32, @truncate(third)) & group.masks[2]),
        unfoldSign(@as(u32, @truncate(third >> s3)) & group.masks[3]),
    ];
    return out;
}

fn padded(last_bytes: []const u8): [BYTES_OF_FULL_GROUP]u8 {
    let out: [BYTES_OF_FULL_GROUP]u8 = undefined;
    @memset(&out, 0);
    const count = @min(last_bytes.len, BYTES_OF_FULL_GROUP);
    @memcpy(out[0..count], last_bytes[0..count]);
    return out;
}

struct PackGroupOut {
    control: u8,
    next_at: usize,
}

fn packGroup(words: [4]u32, bytes: []u8, at: usize): PackGroupOut {
    const f0 = foldSign(words[0]);
    const f1 = foldSign(words[1]);
    const f2 = foldSign(words[2]);
    const f3 = foldSign(words[3]);
    const control: u8 = codeOf(f0) | (codeOf(f1) << 2) | (codeOf(f2) << 4) | (codeOf(f3) << 6);
    const group = GROUPS[@as(usize, control)];
    const s1: u6 = @intCast(group.second);
    const s3: u6 = @intCast(group.fourth);
    const half0 = @as(u64, f0) | (@as(u64, f1) << s1);
    let le0: [8]u8 = undefined;
    std.mem.writeInt(u64, &le0, half0, .little);
    @memcpy(bytes[at..(at + 8)], &le0);
    const middle = at + @as(usize, group.third);
    const half1 = @as(u64, f2) | (@as(u64, f3) << s3);
    let le1: [8]u8 = undefined;
    std.mem.writeInt(u64, &le1, half1, .little);
    @memcpy(bytes[middle..(middle + 8)], &le1);
    return PackGroupOut{
        control: control,
        next_at: at + @as(usize, group.bytes),
    };
}

pub fn packWords(
    allocator: std.mem.Allocator,
    before: []const u32,
    words: []const u32,
    scratch: *std.array_list.Managed(u8),
): (std.array_list.Managed(u32))! {
    const control_bytes = (words.len + WORDS_PER_CONTROL - 1) / WORDS_PER_CONTROL;
    const most = control_bytes * (1 + BYTES_OF_FULL_GROUP) + 8;
    if (scratch.items.len < most) {
        scratch.resize(most)?;
        @memset(scratch.items, 0);
    }
    let buf = scratch.items;
    const full_groups = words.len / WORDS_PER_CONTROL;
    let at = control_bytes;
    let g: usize = 0;
    while (g < full_groups) : (g += 1) {
        const base = g * WORDS_PER_CONTROL;
        const grp: [4]u32 = [ words[base], words[base + 1], words[base + 2], words[base + 3] ];
        const res = packGroup(grp, buf, at);
        buf[g] = res.control;
        at = res.next_at;
    }
    const rem = words.len % WORDS_PER_CONTROL;
    if (rem > 0) {
        let last: [4]u32 = [ 0, 0, 0, 0 ];
        const base = full_groups * WORDS_PER_CONTROL;
        let i: usize = 0;
        while (i < rem) : (i += 1) {
            last[i] = words[base + i];
        }
        const res = packGroup(last, buf, at);
        buf[full_groups] = res.control;
        at = res.next_at;
    }
    const end = (at + 3) & ~@as(usize, 3);
    @memset(buf[at..end], 0);
    let packed = std.array_list.Managed(u32).init(allocator);
    errdefer packed.deinit();
    packed.ensureTotalCapacity(before.len + 1 + end / 4)?;
    packed.appendSlice(before)?;
    std.debug.assert(words.len <= std.math.maxInt(u32));
    packed.append(@intCast(words.len))?;
    let pos: usize = 0;
    while (pos < end) : (pos += 4) {
        let four: [4]u8 = [ buf[pos], buf[pos + 1], buf[pos + 2], buf[pos + 3] ];
        packed.append(std.mem.readInt(u32, &four, .little))?;
    }
    return move packed;
}

pub fn unpackedCount(packed: []const u32): usize {
    return @as(usize, packed[0]);
}

pub fn unpackWords(packed: []const u32, to: []u32): []const u32 {
    std.debug.assert(to.len == unpackedCount(packed));
    const bytes = std.mem.sliceAsBytes(packed[1..]);
    const control_bytes = (to.len + WORDS_PER_CONTROL - 1) / WORDS_PER_CONTROL;
    const controls = bytes[0..control_bytes];
    let data = bytes[control_bytes..];
    const full_groups = to.len / WORDS_PER_CONTROL;
    let g: usize = 0;
    while (g < full_groups) : (g += 1) {
        const group = GROUPS[@as(usize, controls[g])];
        let chunk: [BYTES_OF_FULL_GROUP]u8 = undefined;
        if (data.len >= BYTES_OF_FULL_GROUP) {
            @memcpy(&chunk, data[0..BYTES_OF_FULL_GROUP]);
        } else {
            chunk = padded(data);
        }
        const unpacked = unpackGroup(group, chunk);
        const base = g * WORDS_PER_CONTROL;
        to[base] = unpacked[0];
        to[base + 1] = unpacked[1];
        to[base + 2] = unpacked[2];
        to[base + 3] = unpacked[3];
        data = data[@as(usize, group.bytes)..];
    }
    const rem = to.len % WORDS_PER_CONTROL;
    if (rem > 0) {
        const control = controls[full_groups];
        const unpacked = unpackGroup(GROUPS[@as(usize, control)], padded(data));
        const base = full_groups * WORDS_PER_CONTROL;
        let i: usize = 0;
        while (i < rem) : (i += 1) {
            to[base + i] = unpacked[i];
        }
    }
    return to;
}

fn packedWords(code: []const u32): ([]const u32)? {
    if (code.len >= 1 && code[0] == PACKED) {
        return code[1..];
    }
    return null;
}

pub fn bodyWordCount(body: Body): usize {
    if (p := packedWords(body.code.items)) {
        return unpackedCount(p);
    }
    return body.code.items.len;
}

pub fn packBody(allocator: std.mem.Allocator, body: *Body, scratch: *std.array_list.Managed(u8))! {
    std.debug.assert(packedWords(body.code.items) == null);
    const prefix: [1]u32 = [ PACKED ];
    let packed = packWords(allocator, &prefix, body.code.items, scratch)?;
    if (packed.items.len < body.code.items.len) {
        body.code.deinit();
        body.code = move packed;
    } else {
        packed.deinit();
    }
}

pub fn unpackBody(allocator: std.mem.Allocator, body: *Body)! {
    if (packedWords(body.code.items) == null) return;
    const count = bodyWordCount(body.*);
    let words = std.array_list.Managed(u32).init(allocator);
    errdefer words.deinit();
    words.resize(count)?;
    * = unpackBodyInto(body.*, words.items);
    body.code.deinit();
    body.code = move words;
}

pub fn unpackBodyInto(body: Body, to: []u32): []const u32 {
    std.debug.assert(to.len == bodyWordCount(body));
    const packed_opt = packedWords(body.code.items);
    if (packed_opt != null) {
        return unpackWords(packed_opt.?, to);
    }
    @memcpy(to, body.code.items);
    return to;
}

pub fn runPackedBodySelfTests(allocator: std.mem.Allocator)! {
    const u32_max = std.math.maxInt(u32);
    const edges: [21]u32 = [
        0, 1, 2, 0x7E, 0x7F, 0x80, 0xFF, 0x100,
        0x7FFE, 0x7FFF, 0x8000, 0xFFFF, 0x1_0000, 0xFF_FFFF,
        0x100_0000, 0x7FFF_FFFF, 0x8000_0000,
        u32_max - 0x8000, u32_max - 0x7F, u32_max - 1, u32_max,
    ];
    let scratch = std.array_list.Managed(u8).init(allocator);
    defer scratch.deinit();
    let length: usize = 1;
    while (length < 40) : (length += 1) {
        let first: usize = 0;
        while (first < edges.len) : (first += 1) {
            let words = std.array_list.Managed(u32).init(allocator);
            defer words.deinit();
            words.append(5)?;
            let at: usize = 0;
            while (at < length) : (at += 1) {
                words.append(edges[(first + at * 7) % edges.len])?;
            }
            let copy = std.array_list.Managed(u32).init(allocator);
            copy.appendSlice(words.items)?;
            let body = Body{ code: copy, block_count: 1, value_count: 2 };
            defer body.code.deinit();
            packBody(allocator, &body, &scratch)?;
            std.debug.assert(bodyWordCount(body) == words.items.len);
            unpackBody(allocator, &body)?;
            std.debug.assert(std.mem.eql(u32, body.code.items, words.items));
        }
    }
}
