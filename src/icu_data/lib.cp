// Source: bun-v1.5.0 src/icu_data/lib.rs | Eco: standalone
//! Decompresses the items of ICU's data, for the hooks that include `icu_data.h`.

pub const ZSTD_MAGIC: u32 = 0xFD2FB528;
pub const ZSTD_DICT_MAGIC: u32 = 0xEC30A437;

pub enum ContentSize { known: u64, unknown, invalid }
pub enum FrameLen { complete: usize, at_least: usize }

/// Parsed zstd dictionary owned on the heap or static slice.
pub struct Dictionary {
    bytes: []const u8,
    dict_id: u32,
    owned: bool,

    static fn parse(bytes: []const u8): Dictionary? {
        if (bytes.len >= 4 && readU32LE(bytes, 0) == ZSTD_DICT_MAGIC) {
            if (bytes.len < 8) return null;
            return Dictionary{ bytes: bytes, dict_id: readU32LE(bytes, 4), owned: false };
        }
        return Dictionary{ bytes: bytes, dict_id: 0, owned: false };
    }

    ~init() {
        if (_.owned && _.bytes.len > 0) {
            unsafe { std.heap.c_allocator.free(_.bytes); }
            _.owned = false;
        }
    }
}

struct FrameHeader { header_len: usize, has_checksum: bool, content_size: ContentSize }

fn readU32LE(bytes: []const u8, at: usize): u32 {
    return @as(u32, bytes[at]) | (@as(u32, bytes[at + 1]) << 8) |
        (@as(u32, bytes[at + 2]) << 16) | (@as(u32, bytes[at + 3]) << 24);
}

fn readU64LE(bytes: []const u8, at: usize): u64 {
    return @as(u64, readU32LE(bytes, at)) | (@as(u64, readU32LE(bytes, at + 4)) << 32);
}

fn parseHeader(prefix: []const u8): FrameHeader? {
    if (prefix.len < 5 || readU32LE(prefix, 0) != ZSTD_MAGIC) return null;
    const fhd = prefix[4];
    const single_segment = (fhd & 0x20) != 0;
    const has_checksum = (fhd & 0x04) != 0;
    const fcs_flag = (fhd >> 6) & 0x03;
    const did_size: usize = switch (fhd & 0x03) { 0 => 0, 1 => 1, 2 => 2, else => 4 };
    const window_size: usize = if (single_segment) 0 else 1;
    const fcs_size: usize = switch (fcs_flag) {
        0 => if (single_segment) 1 else 0,
        1 => 2,
        2 => 4,
        else => 8,
    };
    const fcs_off = 5 + window_size + did_size;
    const header_len = fcs_off + fcs_size;
    if (prefix.len < header_len) {
        return FrameHeader{ header_len: header_len, has_checksum: has_checksum, content_size: .invalid };
    }
    if (fcs_size == 0) {
        return FrameHeader{ header_len: header_len, has_checksum: has_checksum, content_size: .unknown };
    }
    const val: u64 = switch (fcs_size) {
        1 => @as(u64, prefix[fcs_off]),
        2 => (@as(u64, prefix[fcs_off]) | (@as(u64, prefix[fcs_off + 1]) << 8)) + 256,
        4 => @as(u64, readU32LE(prefix, fcs_off)),
        else => readU64LE(prefix, fcs_off),
    };
    return FrameHeader{ header_len: header_len, has_checksum: has_checksum, content_size: ContentSize{ known: val } };
}

/// Parses the zstd frame header to determine the decompressed content size.
pub fn frameContentSize(prefix: []const u8): ContentSize {
    if (hdr := parseHeader(prefix)) return hdr.content_size;
    return .invalid;
}

/// Computes the byte length of a zstd frame prefix, or how many more bytes are needed.
pub fn frameLen(prefix: []const u8): FrameLen? {
    if (prefix.len < 5) return FrameLen{ at_least: 5 };
    const hdr = parseHeader(prefix) ?? return null;
    let pos: usize = hdr.header_len;
    if (prefix.len < pos) return FrameLen{ at_least: pos };

    while (true) {
        if (prefix.len < pos + 3) return FrameLen{ at_least: pos + 3 };
        const bh: u32 = @as(u32, prefix[pos]) | (@as(u32, prefix[pos + 1]) << 8) | (@as(u32, prefix[pos + 2]) << 16);
        const is_last = (bh & 1) != 0;
        const block_type = (bh >> 1) & 3;
        const block_size: usize = @intCast(bh >> 3);
        pos += 3;
        if (block_type == 3) return null;
        pos += if (block_type == 1) 1 else block_size;
        if (prefix.len < pos) return FrameLen{ at_least: pos };
        if (is_last) break;
    }
    if (hdr.has_checksum) {
        pos += 4;
        if (prefix.len < pos) return FrameLen{ at_least: pos };
    }
    return FrameLen{ complete: pos };
}

/// As much of the frame at `item` as it takes for `stop_on_header`, or all of it.
fn readFrame(item: ([*]const u8)?, length: i32, stop_on_header: bool): ([]const u8)? {
    const ptr = item ?? return null;
    let len: usize = if (length > 0) @intCast(length) else 0;
    while (true) {
        const prefix = unsafe { ptr[0..len] };
        if (stop_on_header && frameContentSize(prefix) != .invalid) return prefix;
        const fl = frameLen(prefix) ?? return null;
        switch (fl) {
            .complete => |full| {
                if (full <= prefix.len) return prefix[0..full];
                return null;
            },
            .at_least => |needed| {
                if (length <= 0) { len = needed; } else { return null; }
            },
        }
    }
}

/// Decompresses a raw/rle zstd frame into `out`, returning true on exact fit.
pub fn decompressFrame(frame_bytes: []const u8, out: []u8, dict: Dictionary?): bool {
    * = dict;
    const hdr = parseHeader(frame_bytes) ?? return false;
    switch (hdr.content_size) {
        .known => |expected| { if (expected > out.len) return false; },
        .invalid => return false,
        .unknown => {},
    }
    let pos: usize = hdr.header_len;
    let written: usize = 0;
    while (pos + 3 <= frame_bytes.len) {
        const bh: u32 = @as(u32, frame_bytes[pos]) | (@as(u32, frame_bytes[pos + 1]) << 8) | (@as(u32, frame_bytes[pos + 2]) << 16);
        const is_last = (bh & 1) != 0;
        const block_type = (bh >> 1) & 3;
        const block_size: usize = @intCast(bh >> 3);
        pos += 3;
        if (block_type == 0) {
            if (pos + block_size > frame_bytes.len || written + block_size > out.len) return false;
            @memcpy(out[written..written + block_size], frame_bytes[pos..pos + block_size]);
            pos += block_size;
            written += block_size;
        } else if (block_type == 1) {
            if (pos + 1 > frame_bytes.len || written + block_size > out.len) return false;
            @memset(out[written..written + block_size], frame_bytes[pos]);
            pos += 1;
            written += block_size;
        } else {
            return false;
        }
        if (is_last) return true;
    }
    return false;
}

/// Returns the decompressed size of an ICU item, or -1 if it is not known or does not fit `i32`.
pub export fn Bun__ICUItem__size(item: ([*]const u8)?, length: i32): i32 {
    if (prefix := readFrame(item, length, true)) {
        switch (frameContentSize(prefix)) {
            .known => |sz| {
                if (sz <= @as(u64, std.math.maxInt(i32))) return @intCast(sz);
                return -1;
            },
            else => return -1,
        }
    }
    return -1;
}

/// Decompresses an ICU item into `out[0..size]`, lazily parsing `dictionary` into `parsed`.
pub export fn Bun__ICUItem__decompress(
    item: ([*]const u8)?,
    length: i32,
    dictionary: ([*]const u8)?,
    dictionary_size: usize,
    parsed: *Dictionary?,
    out: ([*]u8)?,
    size: usize,
): bool {
    if (parsed.* == null) {
        if (dict_ptr := dictionary) {
            const dict_bytes = unsafe { dict_ptr[0..dictionary_size] };
            const parsed_dict = Dictionary.parse(dict_bytes) ?? return false;
            parsed.* = parsed_dict;
        }
    }
    const out_ptr = out ?? return false;
    const out_slice = unsafe { out_ptr[0..size] };
    @memset(out_slice, 0);
    if (frame_bytes := readFrame(item, length, false)) {
        return decompressFrame(frame_bytes, out_slice, parsed.*);
    }
    return false;
}
