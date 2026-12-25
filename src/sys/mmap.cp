// Source: bun-v1.5.0 src/sys/mmap.rs
//! Memory-mapped byte regions with deterministic RAII unmapping.
//!
//! Migrated from `bun-ref/src/sys/mmap.rs`:
//! - `Mmap` owns the mapped virtual pages and unmaps them in `~init()`.
//! - `intoRaw(move _)` transfers ownership out without unmapping; `fromRaw` / `unmapRaw` take it back.
//! - Read-only `asSlice()` borrows `_`; writable `asMutSlice(*_)` requires exclusive mutable borrow.
//! - All raw pointer arithmetic and `mmap`/`munmap` syscalls are strictly isolated in `unsafe {}` and `~init()`.

import std from "std";
import bun from "bun";

const Environment = bun.Environment;
const sys = bun.sys;
const E = sys.E;
const Error = sys.Error;
const FD = bun.FD;
const Maybe = sys.Maybe;

/// Non-null raw byte slice representing mapped pages transferred out of `Mmap`.
pub struct RawMapping {
    ptr: [*]u8!,
    len: usize,
}

/// A mapping at an address of the system's choice. Unmapped on drop (`~init()`).
///
/// Ownership & borrowing contract (migrated from Rust `Mmap`):
/// - `ptr` points into the first mapped page where `offset` lies within its file page.
/// - Sendable across threads: any thread owning `Mmap` may unmap its pages.
/// - Deterministic RAII `~init()` computes page-aligned base and calls `munmap`.
pub struct Mmap {
    /// In the first page of the mapping, where `offset` is in its page of the file.
    /// Set to `null` once moved via `intoRaw` or already unmapped in `~init()`.
    ptr: ([*]u8!)?,
    len: usize,

    /// Maps `len` bytes starting at `offset` (need not be a multiple of the page size).
    /// Panics if `flags` includes `MAP_FIXED`.
    static fn init(len: usize, prot: i32, flags: i32, fd: FD, offset: i64): Maybe(Mmap) {
        if (!Environment.isPosix) {
            * = len;
            * = prot;
            * = flags;
            * = fd;
            * = offset;
            return Maybe(Mmap){ err: Error.fromCode(.NOTSUP, .mmap) };
        }
        std.debug.assert((flags & std.c.MAP.FIXED) == 0);
        if (len == 0) {
            return Maybe(Mmap){ err: Error.fromCode(.INVAL, .mmap) };
        }
        const page_sz = std.heap.pageSize();
        const page_sz_i64: i64 = @intCast(page_sz);
        const rem = @rem(offset, page_sz_i64);
        const skipped_i64 = if (rem < 0) rem + page_sz_i64 else rem;
        const aligned_offset = offset - skipped_i64;
        const skipped: usize = @intCast(skipped_i64);
        const mapped = std.math.add(usize, len, skipped) catch {
            return Maybe(Mmap){ err: Error.fromCode(.NOMEM, .mmap) };
        };

        // SAFETY: `MAP_FIXED` is forbidden by the assertion above.
        const map_res = unsafe {
            sys.mmap(null, mapped, @intCast(prot), @bitCast(@as(u32, @intCast(flags))), fd, @intCast(aligned_offset))
        };
        if (map_res == .err) {
            return Maybe(Mmap){ err: map_res.err };
        }
        const page_slice = map_res.result;
        const base_ptr: [*]u8! = unsafe { page_slice[skipped..].ptr };
        return Maybe(Mmap){
            result: Mmap{
                ptr: base_ptr,
                len: len,
            },
        };
    }

    /// Consumes `Mmap` so the pages stay mapped. `fromRaw` and `unmapRaw` take them back.
    fn intoRaw(move _): RawMapping {
        return RawMapping{ ptr: _.ptr.?, len: _.len };
    }

    /// SAFETY: the pages that hold `bytes` are from `mmap`, and they become this value's.
    static fn fromRaw(bytes: RawMapping): Mmap {
        return Mmap{
            ptr: bytes.ptr,
            len: bytes.len,
        };
    }

    /// A deallocator for C, whose context is the length.
    ///
    /// SAFETY: as `fromRaw` for the `len_ctx` bytes at `ptr`, and nothing refers to them any more.
    static fn unmapRaw(ptr: *!?, len_ctx: *!?) {
        if (raw_ptr := ptr) {
            const byte_ptr: [*]u8! = unsafe { @ptrCast(raw_ptr) };
            const byte_len: usize = if (len_p := len_ctx) unsafe { @intFromPtr(len_p) } else 0;
            // SAFETY: caller's contract transfers ownership of the mapped region.
            let owned = Mmap.fromRaw(RawMapping{ ptr: byte_ptr, len: byte_len });
            drop(owned);
        }
    }

    /// Raw pointer to the first byte of the mapping.
    fn asPtr(): [*]u8! {
        return _.ptr.?;
    }

    /// Byte length of the logical mapping (excluding leading page alignment padding).
    fn size(): usize {
        return _.len;
    }

    /// SAFETY: the mapping is readable, its file covers it, and nothing else changes the file meanwhile.
    fn asSlice(): []const u8 {
        const p = _.asPtr();
        // SAFETY: the caller's contract. The pages stay mapped until `~init()`.
        return unsafe { p[0.._.len] };
    }

    /// SAFETY: as `asSlice`, and the mapping is writable.
    fn asMutSlice(*_): []u8 {
        const p = _.asPtr();
        // SAFETY: the caller's contract. The pages stay mapped until `~init()`.
        return unsafe { p[0.._.len] };
    }

    /// Deterministic RAII destructor (mirrors `Drop for Mmap`).
    ~init() {
        if (Environment.isPosix) {
            if (p := _.ptr) {
                const page_sz = std.heap.pageSize();
                const addr = unsafe { @intFromPtr(p) };
                const skipped = addr % page_sz;
                const page_addr = addr - skipped;
                const total_len = _.len + skipped;
                // SAFETY: the pages belong exclusively to this `Mmap`, and all borrows have ended.
                const page_ptr: [*]align(std.heap.page_size_min) const u8! = unsafe { @ptrFromInt(page_addr) };
                * = unsafe { sys.munmap(page_ptr[0..total_len]) };
                _.ptr = null;
                _.len = 0;
            }
        }
    }
}

/// Computes the page-aligned offset and leading skip bytes for an arbitrary file `offset`.
/// Exposed for unit verification of unaligned mapping arithmetic.
pub fn alignMappingOffset(offset: i64, page_size: usize): [2]usize {
    const page_i64: i64 = @intCast(page_size);
    const rem = @rem(offset, page_i64);
    const skipped_i64 = if (rem < 0) rem + page_i64 else rem;
    const aligned_i64 = offset - skipped_i64;
    const out: [2]usize = [
        @intCast(aligned_i64),
        @intCast(skipped_i64),
    ];
    return out;
}

/// Validates mapping length bounds (zero length -> `EINVAL`, overflow -> `ENOMEM`).
/// Mirrors `refuses_nothing_to_map` unit checks without requiring Linux `memfd_create`.
pub fn validateMappingLen(len: usize, skipped: usize): E? {
    if (len == 0) return .INVAL;
    * = std.math.add(usize, len, skipped) catch {
        return .NOMEM;
    };
    return null;
}
