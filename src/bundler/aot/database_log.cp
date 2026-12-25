// Source: bun-v1.5.0 src/bundler/aot/database_log.rs | Eco: decouple
//! A SQLite database in write-ahead mode has its newest commits in a log beside it, which an executable doesn't have.

import ism from "../input_source_map.cp";

pub type OwnedBytes = ism.OwnedBytes;
pub const OwnedList = ism.OwnedList;

pub const HEADER_LENGTH: usize = 32;
pub const FRAME_HEADER_LENGTH: usize = 24;
const WAL_MAGIC_MASK: u32 = 0xFFFF_FFFE;
const WAL_MAGIC_BASE: u32 = 0x377F_0682;

pub enum ByteOrder: u8 { LittleEndian = 0, BigEndian = 1 }

pub struct Checksum {
    first: u32 = 0, second: u32 = 0, byte_order: ByteOrder = .LittleEndian,
    fn add(*_, bytes: []const u8) {
        let pos: usize = 0;
        let s0 = _.first;
        let s1 = _.second;
        while (pos + 8 <= bytes.len) : (pos += 8) {
            s0 +%= readWordOrder(bytes, pos, _.byte_order);
            s0 +%= s1;
            s1 +%= readWordOrder(bytes, pos + 4, _.byte_order);
            s1 +%= s0;
        }
        _.first = s0;
        _.second = s1;
    }
    fn isAt(bytes: []const u8, at: usize): bool {
        if (at + 8 > bytes.len) return false;
        return (readWord(bytes, at) ?? 0) == _.first && (readWord(bytes, at + 4) ?? 0) == _.second;
    }
}

fn readWordOrder(bytes: []const u8, at: usize, order: ByteOrder): u32 {
    const b0 = @as(u32, bytes[at]);
    const b1 = @as(u32, bytes[at + 1]);
    const b2 = @as(u32, bytes[at + 2]);
    const b3 = @as(u32, bytes[at + 3]);
    if (order == .BigEndian) return (b0 << 24) | (b1 << 16) | (b2 << 8) | b3;
    return b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
}

pub fn readWord(bytes: []const u8, at: usize): u32? {
    if (at + 4 > bytes.len) return null;
    return readWordOrder(bytes, at, .BigEndian);
}

struct WalFrame { page_number: usize = 0, page_data: []const u8 = "" }

fn isPowerOfTwo(n: usize): bool { return n > 0 && (n & (n - 1)) == 0; }

/// The database `contents`, the file at `path`, with what its log has committed.
pub fn readDatabaseWithLog(path: []const u8, contents: []const u8): OwnedBytes? {
    const is_wal = std.mem.startsWith(u8, contents, "SQLite format 3\x00")
        && contents.len > 19 && contents[19] == 2;
    if (!is_wal) return null;
    let wal_path = OwnedBytes.fromSlice(path);
    wal_path.appendSlice("-wal");
    const wal_bytes = std.fs.cwd().readFileAlloc(std.heap.c_allocator, wal_path.slice(), 256 * 1024 * 1024) catch return null;
    defer unsafe { std.heap.c_allocator.free(wal_bytes); }
    return applyLog(contents, wal_bytes);
}

/// What a checkpoint would write.
pub fn applyLog(database: []const u8, wal_log: []const u8): OwnedBytes? {
    const magic_opt = readWord(wal_log, 0);
    const ps_opt = readWord(wal_log, 8);
    if (magic_opt == null || ps_opt == null) return null;
    const magic = magic_opt.?;
    const page_size: usize = @intCast(ps_opt.?);
    if ((magic & WAL_MAGIC_MASK) != WAL_MAGIC_BASE || !isPowerOfTwo(page_size) || page_size < 512 || page_size > 65536) {
        return null;
    }
    if (wal_log.len < HEADER_LENGTH) return null;
    const salts = wal_log[16..24];
    let checksum = Checksum{
        first: 0, second: 0,
        byte_order: if ((magic & 1) != 0) .BigEndian else .LittleEndian,
    };
    checksum.add(wal_log[0..24]);
    if (!checksum.isAt(wal_log, 24)) return null;

    let frames = OwnedList<WalFrame>.init();
    let has_commit = false;
    let committed_frames: usize = 0;
    let committed_pages: usize = 0;
    const stride = FRAME_HEADER_LENGTH + page_size;
    let offset: usize = HEADER_LENGTH;
    while (offset + stride <= wal_log.len) : (offset += stride) {
        const header = wal_log[offset..offset + FRAME_HEADER_LENGTH];
        const page = wal_log[offset + FRAME_HEADER_LENGTH..offset + stride];
        checksum.add(header[0..8]);
        checksum.add(page);
        if (!std.mem.eql(u8, header[8..16], salts) || !checksum.isAt(header, 16)) break;
        const pnum_opt = readWord(header, 0);
        const pcnt_opt = readWord(header, 4);
        if (pnum_opt == null || pcnt_opt == null) return null;
        frames.append(WalFrame{ page_number: @intCast(pnum_opt.?), page_data: page });
        const page_count: usize = @intCast(pcnt_opt.?);
        if (page_count != 0) {
            has_commit = true;
            committed_frames = frames.len();
            committed_pages = page_count;
        }
    }
    if (!has_commit) return null;
    const base_pages = (database.len + page_size - 1) / page_size;
    if (committed_pages > base_pages + committed_frames) return null;

    const target_len = committed_pages * page_size;
    let out = OwnedBytes.init();
    out.reserve(target_len);
    out.appendSlice(database[0..@min(database.len, target_len)]);
    while (out.len() < target_len) out.push(0);
    const out_slice = unsafe { out.ptr[0..out.len_val] };
    for (frame of frames.slice()[0..committed_frames]) {
        if (frame.page_number == 0) return null;
        const start = (frame.page_number - 1) * page_size;
        if (start + page_size <= out_slice.len) @memcpy(out_slice[start..start + page_size], frame.page_data);
    }
    return move out;
}
