// Source: bun-v1.5.0 src/runtime/webcore/blob/memfd.rs | Eco: bun-only

//! A large blob lives in a memfd, so that a clone is a copy-on-write `mmap` instead of a copy.

pub type MappingPtr = *!?;
pub type BlobBytesPtr = *!?;

pub const SMOL_MEMFD_THRESHOLD: usize = 1024 * 1024;
pub const DEFAULT_MEMFD_THRESHOLD: usize = 1024 * 1024 * 8;

/// Linux `memfd_create` flags matching `bun_sys::MemfdFlags`.
pub enum MemfdFlags: u32 {
    /// `MFD_EXEC | MFD_ALLOW_SEALING | MFD_CLOEXEC`
    Executable = 0x0013,
    /// `MFD_NOEXEC_SEAL | MFD_ALLOW_SEALING | MFD_CLOEXEC`
    NonExecutable = 0x000b,
    /// `MFD_NOEXEC_SEAL`
    CrossProcess = 0x0008,
}

/// System call tag for structured error reporting.
pub enum SysTag: u8 {
    Open = 0,
    Write = 1,
    Mmap = 2,
}

/// POSIX / Linux constants used for memfd `mmap` and `pwrite` retry handling.
const PROT_READ: i32 = 0x1;
const PROT_WRITE: i32 = 0x2;
const MAP_SHARED: i32 = 0x01;
const ERRNO_EAGAIN: i32 = 11;
const ERRNO_ENOMEM: i32 = 12;

/// Structured system error matching `sys::Error`.
pub struct SysError {
    errno: i32 = 0,
    tag: SysTag = .Open,

    static fn fromCode(errno: i32, tag: SysTag): SysError {
        return SysError{ errno: errno, tag: tag };
    }
}

pub @c {
    fn Bun__memfd__isHardenedMalloc(): bool;
    fn Bun__sys__canUseMemfd(): bool;
    fn Bun__VirtualMachine__isSmolMode(): bool;
    fn Bun__sys__memfdCreate(name: [*:0]const u8!, flags: u32, out_errno: *i32!): i32;
    fn Bun__sys__ftruncate(fd: i32, size: i64): i32;
    fn Bun__sys__pwrite(
        fd: i32,
        buf: [*]const u8!,
        len: usize,
        offset: i64,
        out_written: *usize!,
        out_errno: *i32!,
    ): i32;
    fn Bun__sys__closeFd(fd: i32);
    fn Bun__sys__mmap(
        len: usize,
        prot: i32,
        flags: i32,
        fd: i32,
        offset: i64,
        out_ptr: *MappingPtr!,
        out_errno: *i32!,
    ): i32;
    fn Bun__sys__munmap(ptr: MappingPtr, len: usize);
    fn Bun__BlobBytes__fromMemfdMapping(mapping_ptr: MappingPtr, mapping_len: usize, fd: i32): BlobBytesPtr;
    fn Bun__BlobBytes__destroy(bytes: BlobBytesPtr);
}

let memfd_counter = std.atomic.Value(usize).init(0);

/// Owning RAII file descriptor guard for a newly created memfd.
pub struct MemfdFile {
    fd: i32 = -1,

    static fn fromFd(fd: i32): MemfdFile {
        return MemfdFile{ fd: fd };
    }

    fn raw(): i32 {
        return _.fd;
    }

    /// Transfer ownership of the underlying fd to the caller, disarming `~init()`.
    fn takeFd(*_): i32 {
        const fd = _.fd;
        _.fd = -1;
        return fd;
    }

    ~init() {
        if (_.fd >= 0) {
            const fd = _.fd;
            _.fd = -1;
            unsafe { Bun__sys__closeFd(fd); }
        }
    }
}

/// Owning RAII guard for a `MAP_SHARED` memfd mapping.
pub struct MemfdMapping {
    ptr: MappingPtr = null,
    len: usize = 0,

    static fn fromRaw(ptr: MappingPtr, len: usize): MemfdMapping {
        return MemfdMapping{ ptr: ptr, len: len };
    }

    fn takePtr(*_): MappingPtr {
        const p = _.ptr;
        _.ptr = null;
        _.len = 0;
        return p;
    }

    ~init() {
        if (_.ptr != null) {
            const p = _.ptr;
            const len = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__sys__munmap(p, len); }
        }
    }
}

/// Owning RAII handle for a `Blob` byte store backed by a memfd mapping.
pub struct MemfdBytes {
    handle: BlobBytesPtr = null,

    static fn fromRaw(handle: BlobBytesPtr): MemfdBytes {
        return MemfdBytes{ handle: handle };
    }

    fn takeHandle(*_): BlobBytesPtr {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__BlobBytes__destroy(h); }
        }
    }
}

/// Result of `create()`, returning either an owned `MemfdBytes` or a `SysError`.
pub union(enum) MemfdResult {
    ok: MemfdBytes,
    err_val: SysError,
}

/// Format `"memfd-num-{n}\0"` into `buf`, returning the NUL-terminated length (or 0 on overflow).
fn formatMemfdLabel(buf: *[128]u8, n: usize): usize {
    const prefix = "memfd-num-";
    let digits: [32]u8 = undefined;
    let digit_count: usize = 0;
    let v = n;
    if (v == 0) {
        digits[0] = '0';
        digit_count = 1;
    } else {
        while (v > 0 && digit_count < 32) {
            digits[digit_count] = @as(u8, @intCast(v % 10)) + '0';
            digit_count += 1;
            v = v / 10;
        }
    }

    const total = prefix.len + digit_count;
    if (total >= 128) {
        buf[0] = 0;
        return 0;
    }

    let i: usize = 0;
    while (i < prefix.len) : (i += 1) {
        buf[i] = prefix[i];
    }
    let j: usize = 0;
    while (j < digit_count) : (j += 1) {
        buf[prefix.len + j] = digits[digit_count - 1 - j];
    }
    buf[total] = 0;
    return total;
}

/// Returns whether a blob of `bytes` should be backed by a Linux memfd.
pub fn shouldUse(bytes: []const u8): bool {
    // The kernel gives the address of a mapping that was unmapped to whatever asks next.
    // With mimalloc, an address that held bytes goes only to who asks for bytes.
    if (unsafe { Bun__memfd__isHardenedMalloc() }) {
        return false;
    }
    if (!unsafe { Bun__sys__canUseMemfd() }) {
        return false;
    }

    if (unsafe { Bun__VirtualMachine__isSmolMode() }) {
        return bytes.len >= SMOL_MEMFD_THRESHOLD;
    }

    // This is a net 2x - 4x slowdown to new Blob([huge]), so we must be careful.
    return bytes.len >= DEFAULT_MEMFD_THRESHOLD;
}

/// Create a memfd, copy `bytes` into it, `mmap` it `PROT_READ | PROT_WRITE` `MAP_SHARED`,
/// and transfer ownership of both the mapping and fd to `BlobBytes`.
pub fn create(bytes: []const u8): MemfdResult {
    let label_buf: [128]u8 = @splat(0);
    const n = memfd_counter.fetchAdd(1, .monotonic);
    * = formatMemfdLabel(*label_buf, n);

    let errno_val: i32 = 0;
    // Using huge pages was slower.
    const raw_fd = unsafe {
        const label_ptr: [*:0]const u8! = @ptrCast(&label_buf[0]);
        Bun__sys__memfdCreate(label_ptr, @intFromEnum(MemfdFlags.NonExecutable), &errno_val)
    };
    if (raw_fd < 0) {
        return MemfdResult{ err_val: SysError.fromCode(errno_val, .Open) };
    }

    let memfd = MemfdFile.fromFd(raw_fd);

    if (bytes.len > 0) {
        // Hint at the size of the file.
        * = unsafe { Bun__sys__ftruncate(memfd.raw(), @intCast(bytes.len)) };
    }

    // Dump all the bytes in there.
    let written: i64 = 0;
    let offset: usize = 0;
    while (offset < bytes.len) {
        let chunk_written: usize = 0;
        let write_errno: i32 = 0;
        const remain_len = bytes.len - offset;
        const rc = unsafe {
            Bun__sys__pwrite(
                memfd.raw(),
                bytes.ptr + offset,
                remain_len,
                written,
                &chunk_written,
                &write_errno,
            )
        };
        if (rc < 0) {
            if (write_errno == ERRNO_EAGAIN) {
                continue;
            }
            return MemfdResult{ err_val: SysError.fromCode(write_errno, .Write) };
        }
        if (chunk_written == 0) {
            return MemfdResult{ err_val: SysError.fromCode(ERRNO_ENOMEM, .Write) };
        }
        written += @as(i64, @intCast(chunk_written));
        offset += chunk_written;
    }

    const access = PROT_READ | PROT_WRITE;
    let map_ptr: MappingPtr = null;
    let map_errno: i32 = 0;
    const map_rc = unsafe {
        Bun__sys__mmap(bytes.len, access, MAP_SHARED, memfd.raw(), 0, &map_ptr, &map_errno)
    };
    if (map_rc < 0) {
        return MemfdResult{ err_val: SysError.fromCode(map_errno, .Mmap) };
    }

    let mapping = MemfdMapping.fromRaw(map_ptr, bytes.len);
    const owned_ptr = mapping.takePtr();
    const owned_fd = memfd.takeFd();
    // SAFETY: the mapping may be written, the file is as long, and nothing else writes to it.
    const blob_bytes = unsafe {
        Bun__BlobBytes__fromMemfdMapping(owned_ptr, bytes.len, owned_fd)
    };
    return MemfdResult{ ok: MemfdBytes.fromRaw(blob_bytes) };
}
