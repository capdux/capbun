// Node.js compatible compile cache backed by JSC CachedBytecode + BUNJSC01 trailer.
import bun from "bun";
import CachedBytecode from "./CachedBytecode.cp";

const magic = "BUNJSC01";
const version_subdir = "bun-1.5.0";
const trailer_size: usize = 24;
const min_payload_size: usize = 64;
const min_total_size: usize = min_payload_size + trailer_size;

const fnv_offset: u64 = ((0xcbf29ce4 as u64) << 32) | (0x84222325 as u64);
const fnv_prime: u64 = ((0x00000100 as u64) << 32) | (0x000001b3 as u64);

const max_pending_entries: usize = 4096;

pub struct PendingEntry {
    hash: u64,
    data: []u8,
}

let g_mutex: std.Thread.Mutex = std.Thread.Mutex{};
let g_initialized: bool = false;
let g_enabled: bool = false;
let g_dir_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
let g_dir_len: usize = 0;
let g_pending: std.ArrayListUnmanaged(PendingEntry) = .{};

fn fnv1aUpdate(h_in: u64, bytes: []const u8): u64 {
    let h = h_in;
    for (b of bytes) {
        h ^= b as u64;
        h *%= fnv_prime;
    }
    return h;
}

fn fnv1a64(bytes: []const u8): u64 {
    return fnv1aUpdate(fnv_offset, bytes);
}

fn computeCacheKey(path: []const u8, source: []const u8, is_cjs: bool): u64 {
    let h = fnv_offset;
    const tag: u8 = if (is_cjs) 1 else 0;
    h ^= tag as u64;
    h *%= fnv_prime;
    h = fnv1aUpdate(h, path);
    h ^= 0;
    h *%= fnv_prime;
    h = fnv1aUpdate(h, source);
    return h;
}

fn writeU64LE(dst: []u8, val: u64) {
    dst[0] = @truncate(val);
    dst[1] = @truncate(val >> 8);
    dst[2] = @truncate(val >> 16);
    dst[3] = @truncate(val >> 24);
    dst[4] = @truncate(val >> 32);
    dst[5] = @truncate(val >> 40);
    dst[6] = @truncate(val >> 48);
    dst[7] = @truncate(val >> 56);
}

fn readU64LE(src: []const u8): u64 {
    return (src[0] as u64) |
        ((src[1] as u64) << 8) |
        ((src[2] as u64) << 16) |
        ((src[3] as u64) << 24) |
        ((src[4] as u64) << 32) |
        ((src[5] as u64) << 40) |
        ((src[6] as u64) << 48) |
        ((src[7] as u64) << 56);
}

fn writeTrailer(buf: []u8, payload_len: usize) {
    const hash = fnv1a64(buf[0..payload_len]);
    const trailer = buf[payload_len..payload_len + trailer_size];
    @memcpy(trailer[0..8], magic);
    writeU64LE(trailer[8..16], payload_len as u64);
    writeU64LE(trailer[16..24], hash);
}

fn validateTrailer(bytes: []const u8): bool {
    if (bytes.len < min_total_size) {
        return false;
    }
    const payload_len = bytes.len - trailer_size;
    const trailer = bytes[payload_len..bytes.len];
    if (!std.mem.eql(u8, trailer[0..8], magic)) {
        return false;
    }
    const expected_size = readU64LE(trailer[8..16]);
    if (expected_size != payload_len as u64) {
        return false;
    }
    const expected_hash = readU64LE(trailer[16..24]);
    const actual_hash = fnv1a64(bytes[0..payload_len]);
    return actual_hash == expected_hash;
}

fn ensureInitialized(): bool {
    g_mutex.lock();
    defer g_mutex.unlock();
    if (g_initialized) {
        return g_enabled;
    }
    g_initialized = true;
    if (raw := bun.env_var.NODE_COMPILE_CACHE.get()) {
        if (raw.len > 0 && raw.len < g_dir_buf.len) {
            @memcpy(g_dir_buf[0..raw.len], raw);
            g_dir_len = raw.len;
            g_enabled = true;
        }
    }
    return g_enabled;
}

fn getCacheDir(out_buf: []u8): ([]const u8)? {
    if (!ensureInitialized()) {
        return null;
    }
    g_mutex.lock();
    defer g_mutex.unlock();
    if (!g_enabled || g_dir_len == 0) {
        return null;
    }
    const base = g_dir_buf[0..g_dir_len];
    return std.fmt.bufPrint(out_buf, "{s}/{s}", .{ base, version_subdir }) catch null;
}

fn formatCachePath(out_buf: []u8, dir: []const u8, hash: u64, is_tmp: bool): ([]const u8)? {
    if (is_tmp) {
        return std.fmt.bufPrint(out_buf, "{s}/{x:0>16}.jsc.tmp", .{ dir, hash }) catch null;
    }
    return std.fmt.bufPrint(out_buf, "{s}/{x:0>16}.jsc", .{ dir, hash }) catch null;
}

fn hasPendingHashLocked(hash: u64): bool {
    for (entry of g_pending.items) {
        if (entry.hash == hash) {
            return true;
        }
    }
    return false;
}

pub fn isEnabled(): bool {
    return ensureInitialized();
}

pub fn maybeLoad(path: []const u8, source: []const u8, is_cjs: bool): ([]u8)? {
    let dir_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
    const dir = getCacheDir(dir_buf[0..]) ?? return null;
    const key = computeCacheKey(path, source, is_cjs);

    let file_path_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
    const file_path = formatCachePath(file_path_buf[0..], dir, key, false) ?? return null;

    const file = std.fs.cwd().openFile(file_path, .{}) catch return null;
    defer file.close();

    const stat = file.stat() catch return null;
    const file_size: usize = @intCast(stat.size);
    if (file_size < min_total_size) {
        return null;
    }

    if (raw_ptr := bun.mimalloc.mi_malloc(file_size)) {
        const ptr: [*]u8! = unsafe { @ptrCast(raw_ptr) };
        const buf: []u8 = unsafe { ptr[0..file_size] };
        const bytes_read = file.readAll(buf) catch {
            unsafe { bun.mimalloc.mi_free(raw_ptr); }
            return null;
        };
        if (bytes_read != file_size || !validateTrailer(buf)) {
            unsafe { bun.mimalloc.mi_free(raw_ptr); }
            return null;
        }
        return buf;
    }
    return null;
}

pub fn generateAndQueue(path: []const u8, source: []const u8, is_cjs: bool) {
    if (!ensureInitialized()) {
        return;
    }
    const key = computeCacheKey(path, source, is_cjs);

    g_mutex.lock();
    const already_queued = hasPendingHashLocked(key) || g_pending.items.len >= max_pending_entries;
    g_mutex.unlock();
    if (already_queued) {
        return;
    }

    let url_str = bun.String.cloneUTF8(path);
    defer url_str.deref();

    const format: bun.options.Format = if (is_cjs) .cjs else .esm;
    if (res := CachedBytecode.CachedBytecode.generate(format, source, &url_str, null)) {
        const payload = res[0];
        const handle = res[1];
        defer handle.deref();

        if (payload.len < min_payload_size) {
            return;
        }

        const total_len = payload.len + trailer_size;
        const buf = bun.default_allocator.alloc(u8, total_len) catch return;
        @memcpy(buf[0..payload.len], payload);
        writeTrailer(buf, payload.len);

        g_mutex.lock();
        defer g_mutex.unlock();
        if (hasPendingHashLocked(key) || g_pending.items.len >= max_pending_entries) {
            bun.default_allocator.free(buf);
            return;
        }
        g_pending.append(bun.default_allocator, PendingEntry{ hash: key, data: buf }) catch {
            bun.default_allocator.free(buf);
        };
    }
}

fn writeEntryFile(path: []const u8, data: []const u8): bool {
    const file = std.fs.cwd().createFile(path, .{ truncate: true }) catch return false;
    defer file.close();
    file.writeAll(data) catch return false;
    return true;
}

pub fn flush() {
    let local: std.ArrayListUnmanaged(PendingEntry) = .{};
    g_mutex.lock();
    if (g_pending.items.len > 0) {
        local = g_pending;
        g_pending = .{};
    }
    g_mutex.unlock();

    if (local.items.len == 0) {
        return;
    }
    defer local.deinit(bun.default_allocator);

    let dir_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
    const dir = getCacheDir(dir_buf[0..]);
    if (dir == null) {
        for (entry of local.items) {
            bun.default_allocator.free(entry.data);
        }
        return;
    }
    const cache_dir = dir.?;
    std.fs.cwd().makePath(cache_dir) catch {
        for (entry of local.items) {
            bun.default_allocator.free(entry.data);
        }
        return;
    };

    let tmp_path_buf: [bun.MAX_PATH_BYTES]u8 = undefined;
    let final_path_buf: [bun.MAX_PATH_BYTES]u8 = undefined;

    for (entry of local.items) {
        defer bun.default_allocator.free(entry.data);
        const final_opt = formatCachePath(final_path_buf[0..], cache_dir, entry.hash, false);
        if (final_opt == null) {
            continue;
        }
        const final_path = final_opt.?;
        if (tmp_path := formatCachePath(tmp_path_buf[0..], cache_dir, entry.hash, true)) {
            if (writeEntryFile(tmp_path, entry.data)) {
                std.fs.cwd().rename(tmp_path, final_path) catch {
                    * = writeEntryFile(final_path, entry.data);
                    std.fs.cwd().deleteFile(tmp_path) catch {};
                };
                continue;
            }
        }
        * = writeEntryFile(final_path, entry.data);
    }
}
