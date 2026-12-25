// Source: bun-v1.5.0 src/runtime/webcore/blob/windows/copy_file.rs | Eco: bun-only

//! Windows off-thread `Blob` file copy (`CopyFileW` fast path + read/write loop fallback).

import * as jf from "./job_file.cp";

pub type JSGlobalObjectPtr = *!?;
pub type JsThreadPtr = *!?;
pub type RunningJobPtr = *!?;
pub type StorePtr = *!?;
pub type PromiseStrongPtr = *!?;
pub type WPathBufHandle = *!?;
pub type SysErrorPtr = *!?;
pub type BlockingIoPtr = *!?;
pub type ZBoxPtr = *!?;
pub type JSValue = i64;
pub type SizeType = u64;
pub type Mode = u32;

pub const MAX_SIZE: SizeType = std.math.maxInt(SizeType);
pub const O_TRUNC: i32 = 0x0200;
pub const SEEK_CUR: i32 = 1;
pub const ERRNO_ENOENT: i32 = 2;
pub const ERRNO_EPERM: i32 = 1;
pub const ERRNO_EBUSY: i32 = 16;
pub const ERRNO_EISDIR: i32 = 21;
pub const ERRNO_EINVAL: i32 = 22;
pub const ERRNO_ECANCELED: i32 = 125;
pub const TAG_OPEN: u32 = 0;
pub const TAG_READ: u32 = 2;
pub const TAG_COPYFILE: u32 = 3;
pub const CHUNK_SIZE: SizeType = 256 * 1024;
pub const MAX_SECTOR_SIZE: SizeType = 4096;

pub const RunWorkFn = *const fn (job: RunningJobPtr, io: jf.BlockingIoPtr) callconv(.c) void;

@c pub struct FileStat {
    st_mode: u32 = 0,
    st_size: u64 = 0,
    st_nlink: u64 = 0,
    dev: u64 = 0,
    ino: u64 = 0,
}

pub @c {
    fn Bun__Store__filePathlike(
        store: StorePtr,
        out_is_fd: *bool!,
        out_fd: *jf.Fd!,
        out_len: *usize!,
    ): ([*]const u8!)?;

    fn Bun__JSPromiseStrong__init(global: JSGlobalObjectPtr): PromiseStrongPtr;
    fn Bun__JSPromiseStrong__value(promise: PromiseStrongPtr): JSValue;
    fn Bun__JSPromiseStrong__swap(promise: PromiseStrongPtr): JSValue;
    fn Bun__JSPromiseStrong__drop(promise: PromiseStrongPtr);
    fn Bun__JSThread__global(cx: JsThreadPtr): JSGlobalObjectPtr;

    fn Bun__CopyFile__schedule(cx: JsThreadPtr, copy_job: *CopyFile!, promise: PromiseStrongPtr);
    fn Bun__CopyFile__off(job: RunningJobPtr): *CopyFile!;
    fn Bun__CopyFile__finish(job: RunningJobPtr);
    fn Bun__CopyFile__runAndFinish(job: RunningJobPtr, can_block: bool, work: RunWorkFn);
    fn Bun__CopyFile__settle(
        promise_val: JSValue,
        global: JSGlobalObjectPtr,
        ok: bool,
        copied: SizeType,
        err_ptr: jf.SysErrorPtr,
    ): bool;

    fn Bun__featureFlag__disableUvFsCopyfile(): bool;
    fn Bun__sys__win__isDiskFile(fd: jf.Fd): bool;
    fn Bun__sys__win__isDeletePending(handle: jf.NativeHandle): i8;
    fn Bun__sys__win__getFdPathOwned(fd: jf.Fd, out_zbox: *jf.ZBoxPtr!): bool;
    fn Bun__sys__win__zboxMakeLongPath(zbox: jf.ZBoxPtr);
    fn Bun__sys__win__devicePath(handle: jf.NativeHandle, out_len: *usize!): ([*]const u8!)?;
    fn Bun__sys__win__namedPipeMaxTransferLen(handle: jf.NativeHandle): usize;
    fn Bun__sys__win__reopenBuffered(
        fd: jf.Fd,
        flags: i32,
        out_has_fd: *bool!,
        out_fd: *jf.Fd!,
        out_err: *jf.SysErrorPtr!,
    ): bool;

    fn Bun__sys__statPath(path_z: ([*:0]const u8!)?, out_stat: *FileStat!, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__statFd(fd: jf.Fd, out_stat: *FileStat!, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__statIsReg(st_mode: u32): bool;
    fn Bun__sys__statIsDir(st_mode: u32): bool;
    fn Bun__sys__statIsSameFile(a: *const FileStat!, b: *const FileStat!): bool;
    fn Bun__sys__access(path_z: ([*:0]const u8!)?, mode: i32, out_errno: *i32!): bool;
    fn Bun__sys__chmod(path_z: ([*:0]const u8!)?, mode: Mode, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__fchmod(fd: jf.Fd, mode: Mode, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__ftruncate(fd: jf.Fd, size: i64, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__lseek(fd: jf.Fd, offset: i64, whence: i32, out_pos: *i64!): bool;
    fn Bun__sys__setFileOffset(fd: jf.Fd, offset: u64): bool;
    fn Bun__sys__readBuf(fd: jf.Fd, ptr: ([*]u8!)?, len: usize, out_read: *usize!, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__preadBuf(
        fd: jf.Fd,
        ptr: ([*]u8!)?,
        len: usize,
        offset: i64,
        out_read: *usize!,
        out_err: *jf.SysErrorPtr!,
    ): bool;
    fn Bun__BlockingIo__read(
        io: jf.BlockingIoPtr,
        fd: jf.Fd,
        ptr: ([*]u8!)?,
        len: usize,
        out_read: *usize!,
        out_err: *jf.SysErrorPtr!,
    ): bool;

    fn Bun__WPathBuf__get(): WPathBufHandle;
    fn Bun__WPathBuf__drop(buf: WPathBufHandle);
    fn Bun__WPathBuf__encodeWtf16(
        buf: WPathBufHandle,
        src_ptr: ([*]const u8!)?,
        src_len: usize,
        out_errno: *i32!,
    ): bool;
    fn Bun__sys__win__copyFileW(from_buf: WPathBufHandle, to_buf: WPathBufHandle, out_errno: *i32!): bool;
    fn Bun__sys__win__copyExpectedFile(
        from_buf: WPathBufHandle,
        to_buf: WPathBufHandle,
        expected: *const FileStat!,
        out_errno: *i32!,
    ): bool;

    fn Bun__CopyBuf__alloc(cap: usize): ([*]u8!)?;
    fn Bun__CopyBuf__free(ptr: ([*]u8!)?, cap: usize);
}

/// RAII handle to pooled UTF-16 Windows path buffer.
struct WPathBuf {
    handle: WPathBufHandle = null,

    static fn get(): WPathBuf {
        return WPathBuf{ handle: unsafe { Bun__WPathBuf__get() } };
    }

    fn encode(src: string): i32 {
        let errno: i32 = 0;
        const ok = unsafe { Bun__WPathBuf__encodeWtf16(_.handle, src.ptr, src.len, &errno) };
        if (ok) return 0;
        return errno;
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__WPathBuf__drop(h); }
        }
    }
}

/// RAII byte buffer for chunked read/write copy.
struct CopyBuf {
    ptr: ([*]u8!)? = null,
    cap: usize = 0,

    static fn alloc(cap: usize): CopyBuf {
        if (cap == 0) return CopyBuf{ ptr: null, cap: 0 };
        const p = unsafe { Bun__CopyBuf__alloc(cap) };
        if (p == null) return CopyBuf{ ptr: null, cap: 0 };
        return CopyBuf{ ptr: p, cap: cap };
    }

    fn isReady(needed: usize): bool {
        return needed == 0 || _.ptr != null;
    }

    ~init() {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.cap = 0;
            unsafe { Bun__CopyBuf__free(p, c); }
        }
    }
}

/// RAII handle to `JSPromiseStrong`.
pub struct PromiseStrong {
    ptr: PromiseStrongPtr = null,

    static fn init(global: JSGlobalObjectPtr): PromiseStrong {
        return PromiseStrong{ ptr: unsafe { Bun__JSPromiseStrong__init(global) } };
    }

    fn value(): JSValue {
        return unsafe { Bun__JSPromiseStrong__value(_.ptr) };
    }

    fn swap(*_): JSValue {
        return unsafe { Bun__JSPromiseStrong__swap(_.ptr) };
    }

    fn takeRaw(*_): PromiseStrongPtr {
        const out = _.ptr;
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__JSPromiseStrong__drop(p); }
        }
    }
}

pub struct CopyResult {
    has_value: bool = false,
    copied: SizeType = 0,
    err: jf.SysErrorBox = jf.SysErrorBox.ok(),

    static fn none(): CopyResult {
        return CopyResult{ has_value: false, copied: 0, err: jf.SysErrorBox.ok() };
    }

    static fn ok(copied: SizeType): CopyResult {
        return CopyResult{ has_value: true, copied: copied, err: jf.SysErrorBox.ok() };
    }

    static fn fail(move err: jf.SysErrorBox): CopyResult {
        return CopyResult{ has_value: true, copied: 0, err: move err };
    }

    ~init() {
        _.err.~init();
    }
}

fn targetFromStore(store: StorePtr): jf.Target {
    let is_fd: bool = false;
    let fd: jf.Fd = jf.INVALID_FD;
    let len: usize = 0;
    const raw = unsafe { Bun__Store__filePathlike(store, &is_fd, &fd, &len) };
    if (is_fd) {
        return jf.Target.init(jf.PathOrFileDescriptor{ fd: fd });
    }
    if (p := raw) {
        return jf.Target.init(jf.PathOrFileDescriptor{ path: unsafe { p[0..len] } });
    }
    return jf.Target.init(jf.PathOrFileDescriptor{ path: "" });
}

fn eqAsciiIgnoreCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

/// `CopyFileW` on a pipe or a console would block a work pool thread.
pub fn canUseCopyFile(path: string): bool {
    if (path.len < 4) return false;
    if (path[0] != '\\' || path[1] != '\\' || path[2] != '?' || path[3] != '\\') return false;
    const rest = path[4..path.len];
    let seg_end: usize = 0;
    while (seg_end < rest.len && rest[seg_end] != '\\') : (seg_end += 1) {}
    const first = rest[0..seg_end];
    if (eqAsciiIgnoreCase(first, "unc")) {
        // Skip `unc\server\` to reach share name (nth(1) after first).
        let pos = seg_end;
        let skipped: usize = 0;
        while (skipped < 2 && pos < rest.len) {
            if (rest[pos] == '\\') pos += 1;
            const start = pos;
            while (pos < rest.len && rest[pos] != '\\') : (pos += 1) {}
            if (skipped == 1) {
                return !eqAsciiIgnoreCase(rest[start..pos], "pipe");
            }
            skipped += 1;
        }
        return true;
    }
    if (eqAsciiIgnoreCase(first, "con")) return false;
    if (eqAsciiIgnoreCase(first, "conin$")) return false;
    if (eqAsciiIgnoreCase(first, "conout$")) return false;
    if (eqAsciiIgnoreCase(first, "pipe")) return false;
    return true;
}

/// Prefix covering `\Device\HarddiskVolume1` (3 components) or `\Device\Mup\server\share` (5 components).
pub fn volumeNameSlice(device_path: string): string {
    const mup = "\\Device\\Mup\\";
    let is_share = device_path.len >= mup.len;
    if (is_share) {
        let k: usize = 0;
        while (k < mup.len) : (k += 1) {
            if (device_path[k] != mup[k]) {
                is_share = false;
                break;
            }
        }
    }
    const max_parts: usize = if (is_share) 5 else 3;
    let parts: usize = 0;
    let i: usize = 0;
    while (i < device_path.len) : (i += 1) {
        if (device_path[i] == '\\') {
            parts += 1;
            if (parts == max_parts) return device_path[0..i];
        }
    }
    return device_path;
}

/// `:name` for an alternate data stream, otherwise empty.
pub fn streamName(path: string): string {
    let base_start: usize = 0;
    let i: usize = path.len;
    while (i > 0) {
        i -= 1;
        if (path[i] == '\\' || path[i] == '/') {
            base_start = i + 1;
            break;
        }
    }
    const base = path[base_start..path.len];
    let j: usize = 0;
    while (j < base.len) : (j += 1) {
        if (base[j] == ':') return base[j..base.len];
    }
    return "";
}

fn copyError(errno: i32, path: string): jf.SysErrorBox {
    const base = jf.SysErrorBox.fromCode(errno, TAG_COPYFILE);
    return base.withPath(path);
}

fn statMatches(path_z: ([*:0]const u8!)?, expected: *const FileStat!): bool {
    let other = FileStat{};
    let err_raw: SysErrorPtr = null;
    if (!unsafe { Bun__sys__statPath(path_z, &other, &err_raw) }) {
        if (err_raw != null) {
            let drop_err = jf.SysErrorBox.fromRaw(err_raw);
            drop_err.~init();
        }
        return false;
    }
    return unsafe { Bun__sys__statIsSameFile(&other, expected) };
}

fn isSameDeviceStream(src_fd: jf.Fd, dst_fd: jf.Fd, has_links: bool): bool {
    let src_len: usize = 0;
    let dst_len: usize = 0;
    const src_h = unsafe { jf.Bun__sys__win__fdNative(src_fd) };
    const dst_h = unsafe { jf.Bun__sys__win__fdNative(dst_fd) };
    const src_raw = unsafe { Bun__sys__win__devicePath(src_h, &src_len) };
    const dst_raw = unsafe { Bun__sys__win__devicePath(dst_h, &dst_len) };
    const src_p = src_raw ?? return false;
    const dst_p = dst_raw ?? return false;
    const src_path = unsafe { src_p[0..src_len] };
    const dst_path = unsafe { dst_p[0..dst_len] };
    if (std.mem.eql(u8, src_path, dst_path)) return true;
    if (!has_links) return false;
    return std.mem.eql(u8, volumeNameSlice(src_path), volumeNameSlice(dst_path))
        && std.mem.eql(u8, streamName(src_path), streamName(dst_path));
}

/// Continues on a handle of its own once the caller's file refuses a transfer.
struct ReopenableFile {
    file: *const jf.JobFile!,
    flags: i32,
    reopened: jf.JobFile = jf.JobFile.empty(),

    static fn init(file: *const jf.JobFile!, flags: i32): ReopenableFile {
        return ReopenableFile{ file: file, flags: flags, reopened: jf.JobFile.empty() };
    }

    fn activeFd(): jf.Fd {
        if (_.reopened.isValid()) return _.reopened.fd();
        return unsafe { _.file.fd() };
    }

    fn tryReopen(*_, err: jf.SysErrorBox): bool {
        if (_.reopened.isValid()) return false;
        if (err.getErrno() != ERRNO_EINVAL) return false;
        const orig_fd = unsafe { _.file.fd() };
        if (!unsafe { Bun__sys__win__isDiskFile(orig_fd) }) return false;
        let has_fd: bool = false;
        let new_fd: jf.Fd = jf.INVALID_FD;
        let err_raw: SysErrorPtr = null;
        if (!unsafe { Bun__sys__win__reopenBuffered(orig_fd, _.flags, &has_fd, &new_fd, &err_raw) }) {
            if (err_raw != null) {
                let drop_e = jf.SysErrorBox.fromRaw(err_raw);
                drop_e.~init();
            }
            return false;
        }
        if (!has_fd) return false;
        _.reopened = jf.JobFile{ is_borrowed: false, file_fd: new_fd };
        return true;
    }

    fn readChunk(
        *_,
        buf: ([*]u8!)?,
        len: usize,
        blocking_io: BlockingIoPtr,
        read_at_offset: bool,
        offset: i64,
        out_read: *usize!,
    ): jf.SysErrorBox {
        let err_raw: SysErrorPtr = null;
        const fd = _.activeFd();
        const ok = if (blocking_io != null)
            unsafe { Bun__BlockingIo__read(blocking_io, fd, buf, len, out_read, &err_raw) }
        else if (read_at_offset)
            unsafe { Bun__sys__preadBuf(fd, buf, len, offset, out_read, &err_raw) }
        else
            unsafe { Bun__sys__readBuf(fd, buf, len, out_read, &err_raw) };
        if (ok) return jf.SysErrorBox.ok();
        let err = jf.SysErrorBox.fromRaw(err_raw);
        if (_.tryReopen(err)) {
            err.~init();
            let err2: SysErrorPtr = null;
            const fd2 = _.activeFd();
            const ok2 = if (blocking_io != null)
                unsafe { Bun__BlockingIo__read(blocking_io, fd2, buf, len, out_read, &err2) }
            else if (read_at_offset)
                unsafe { Bun__sys__preadBuf(fd2, buf, len, offset, out_read, &err2) }
            else
                unsafe { Bun__sys__readBuf(fd2, buf, len, out_read, &err2) };
            if (ok2) return jf.SysErrorBox.ok();
            return jf.SysErrorBox.fromRaw(err2);
        }
        return move err;
    }

    fn writeChunk(*_, data: string, blocking_io: BlockingIoPtr): jf.SysErrorBox {
        let err = if (_.reopened.isValid())
            _.reopened.writeAll(data, blocking_io)
        else
            unsafe { _.file.writeAll(data, blocking_io) };
        if (!err.isOk()) {
            if (_.tryReopen(err)) {
                err.~init();
                return _.reopened.writeAll(data, blocking_io);
            }
        }
        return move err;
    }

    /// An unbuffered file accepts only a multiple of the sector size when aligning forward.
    fn updatePosition(*_, align_sector: bool, sub_copied: u64) {
        if (!_.reopened.isValid()) return;
        let pos: i64 = 0;
        if (!unsafe { Bun__sys__lseek(_.reopened.fd(), 0, SEEK_CUR, &pos) }) return;
        const orig_fd = unsafe { _.file.fd() };
        const pos_u = if (pos >= 0) @as(u64, @intCast(pos)) else 0;
        if (!unsafe { Bun__sys__setFileOffset(orig_fd, pos_u) }) {
            const aligned = if (align_sector)
                ((pos_u + MAX_SECTOR_SIZE - 1) / MAX_SECTOR_SIZE) * MAX_SECTOR_SIZE
            else if (pos_u > sub_copied)
                pos_u - sub_copied
            else
                0;
            * = unsafe { Bun__sys__setFileOffset(orig_fd, aligned) };
        }
    }

    ~init() {
        _.reopened.~init();
    }
}

/// A copy through the read/write loop.
pub struct Transfer {
    source: jf.JobFile = jf.JobFile.empty(),
    source_can_block: bool = false,
    source_size: u64 = 0,
    offset: SizeType = 0,
    should_read_at_offset: bool = false,
    destination: jf.JobFile = jf.JobFile.empty(),
    destination_can_block: bool = false,
    destination_size: u64 = 0,
    is_same_file: bool = false,
    max_length: SizeType = MAX_SIZE,
    has_mode: bool = false,
    mode: Mode = 0,

    fn run(move _, blocking_io: jf.BlockingIoPtr): CopyResult {
        const res = _.runInner(blocking_io);
        if (res.err.isErr()) {
            const stripped = jf.stripErrorContext(res.err);
            return CopyResult.fail(move stripped);
        }
        return res;
    }

    fn runInner(blocking_io: jf.BlockingIoPtr): CopyResult {
        let copied: SizeType = 0;
        if (_.is_same_file && _.offset == 0) {
            copied = if (_.source_size < _.max_length) _.source_size else _.max_length;
        } else {
            const res = _.copy(blocking_io);
            if (res.err.isErr()) return res;
            copied = res.copied;
        }
        if (_.destination.isBorrowed() || _.destination_can_block) {
            return CopyResult.ok(copied);
        }
        if (_.destination_size > copied) {
            let err_raw: SysErrorPtr = null;
            if (!unsafe { Bun__sys__ftruncate(_.destination.fd(), @as(i64, @intCast(copied)), &err_raw) }) {
                return CopyResult.fail(jf.SysErrorBox.fromRaw(err_raw));
            }
        }
        if (_.has_mode) {
            let err_raw: SysErrorPtr = null;
            if (!unsafe { Bun__sys__fchmod(_.destination.fd(), _.mode, &err_raw) }) {
                return CopyResult.fail(jf.SysErrorBox.fromRaw(err_raw));
            }
        }
        return CopyResult.ok(copied);
    }

    fn copy(blocking_io: jf.BlockingIoPtr): CopyResult {
        let limit: SizeType = _.max_length;
        if (_.source_size == 0) {
            limit = if (_.is_same_file) 0 else _.max_length;
        } else {
            const avail = if (_.source_size > _.offset) _.source_size - _.offset else 0;
            limit = if (avail < _.max_length) avail else _.max_length;
        }

        let overwrites_source = false;
        if (_.is_same_file && _.destination.isBorrowed()) {
            if (_.source.isBorrowed()) {
                overwrites_source = true;
            } else {
                let target_pos: i64 = 0;
                if (!unsafe { Bun__sys__lseek(_.destination.fd(), 0, SEEK_CUR, &target_pos) }) {
                    overwrites_source = true;
                } else {
                    const target_u = if (target_pos >= 0) @as(u64, @intCast(target_pos)) else 0;
                    overwrites_source = _.offset < target_u && target_u < _.offset + limit;
                }
            }
        }
        const chunk_size: SizeType = if (overwrites_source)
            limit
        else if (limit < CHUNK_SIZE)
            limit
        else
            CHUNK_SIZE;

        const buf_cap = @as(usize, @intCast(chunk_size));
        const buf = CopyBuf.alloc(buf_cap);
        if (!buf.isReady(buf_cap)) {
            return CopyResult.fail(jf.SysErrorBox.oom());
        }

        let src = ReopenableFile.init(unsafe { &_.source }, jf.O_RDONLY);
        let dst = ReopenableFile.init(unsafe { &_.destination }, jf.O_WRONLY);
        const src_io: BlockingIoPtr = if (_.source_can_block) blocking_io else null;
        const dst_io: BlockingIoPtr = if (_.destination_can_block) blocking_io else null;
        const max_read_len: usize = if (src_io != null)
            unsafe { Bun__sys__win__namedPipeMaxTransferLen(_.source.nativeHandle()) }
        else
            std.math.maxInt(usize);

        let copied: SizeType = 0;
        while (copied < limit) {
            const rem = @as(usize, @intCast(limit - copied));
            let read_len = if (max_read_len < rem) max_read_len else rem;
            if (read_len > buf_cap) read_len = buf_cap;
            let bytes_read: usize = 0;
            const r_err = src.readChunk(
                buf.ptr,
                read_len,
                src_io,
                _.should_read_at_offset,
                @as(i64, @intCast(_.offset + copied)),
                &bytes_read,
            );
            if (r_err.isErr()) return CopyResult.fail(move r_err);
            if (bytes_read == 0) break;
            if (p := buf.ptr) {
                const slice = unsafe { p[0..bytes_read] };
                const w_err = dst.writeChunk(slice, dst_io);
                if (w_err.isErr()) return CopyResult.fail(move w_err);
            }
            copied += @as(SizeType, @intCast(bytes_read));
        }
        src.updatePosition(true, 0);
        dst.updatePosition(false, copied);
        return CopyResult.ok(copied);
    }

    ~init() {
        _.source.~init();
        _.destination.~init();
    }
}

pub struct OpenResult {
    transfer: Transfer = Transfer{},
    err: jf.SysErrorBox = jf.SysErrorBox.ok(),

    ~init() {
        _.transfer.~init();
        _.err.~init();
    }
}

pub struct CopyFile {
    source: jf.Target,
    destination: jf.Target,
    offset: SizeType = 0,
    max_length: SizeType = MAX_SIZE,
    mkdirp_if_not_exists: bool = false,
    has_destination_mode: bool = false,
    destination_mode: Mode = 0,
    copied: SizeType = 0,
    err: jf.SysErrorBox = jf.SysErrorBox.ok(),
    pending_transfer: Transfer = Transfer{},
    has_pending_transfer: bool = false,

    /// Creates and schedules a `CopyFile` job, returning its JS Promise.
    static fn create(
        destination_store: StorePtr,
        source_store: StorePtr,
        offset: SizeType,
        max_length: SizeType,
        cx: JsThreadPtr,
        mkdirp_if_not_exists: bool,
        has_destination_mode: bool,
        destination_mode: Mode,
    ): JSValue {
        const source = targetFromStore(source_store);
        const destination = targetFromStore(destination_store);
        source.markBusy();
        destination.markBusy();
        let copy = CopyFile{
            source: source,
            destination: destination,
            offset: offset,
            max_length: max_length,
            mkdirp_if_not_exists: mkdirp_if_not_exists,
            has_destination_mode: has_destination_mode,
            destination_mode: destination_mode,
        };
        const global = unsafe { Bun__JSThread__global(cx) };
        let promise = PromiseStrong.init(global);
        const val = promise.value();
        unsafe { Bun__CopyFile__schedule(cx, &copy, promise.takeRaw()); }
        return val;
    }

    static fn run(job: RunningJobPtr) {
        const job_ptr = unsafe { Bun__CopyFile__off(job) };
        const fast = unsafe { job_ptr.tryCopyFile() };
        if (fast.has_value) {
            unsafe {
                job_ptr.copied = fast.copied;
                job_ptr.err = fast.err.clone();
                Bun__CopyFile__finish(job);
            }
            return;
        }
        let opened = unsafe { job_ptr.open() };
        if (opened.err.isErr()) {
            unsafe {
                job_ptr.err = opened.err.clone();
                Bun__CopyFile__finish(job);
            }
            return;
        }
        const can_block = opened.transfer.source_can_block || opened.transfer.destination_can_block;
        unsafe {
            job_ptr.pending_transfer = move opened.transfer;
            job_ptr.has_pending_transfer = true;
            Bun__CopyFile__runAndFinish(job, can_block, copyFileWorkCb);
        }
    }

    fn then(move _, move promise: PromiseStrong, cx: JsThreadPtr): bool {
        let p = move promise;
        const promise_val = p.swap();
        const global = unsafe { Bun__JSThread__global(cx) };
        if (_.err.isOk()) {
            _.destination.noteWritten();
            return unsafe { Bun__CopyFile__settle(promise_val, global, true, _.copied, null) };
        }
        const raw_err = _.err.takeRaw();
        return unsafe { Bun__CopyFile__settle(promise_val, global, false, 0, raw_err) };
    }

    fn tryCopyFile(): CopyResult {
        if (_.offset > 0) return CopyResult.none();
        if (unsafe { Bun__featureFlag__disableUvFsCopyfile() }) return CopyResult.none();
        if (_.destination.is_fd || !_.destination.resolved_path.isPresent()) return CopyResult.none();
        if (!canUseCopyFile(_.destination.resolved_path.asBytes())) return CopyResult.none();

        const to_z = _.destination.resolved_path.asZStr();
        const orig_to = _.destination.original_path.asSlice();

        if (_.source.is_fd && unsafe { Bun__sys__win__isDiskFile(_.source.fd) } && _.max_length == MAX_SIZE) {
            let st = FileStat{};
            let err_raw: SysErrorPtr = null;
            if (!unsafe { Bun__sys__statFd(_.source.fd, &st, &err_raw) }) {
                if (err_raw != null) {
                    let drop_e = jf.SysErrorBox.fromRaw(err_raw);
                    drop_e.~init();
                }
                return CopyResult.none();
            }
            if (!unsafe { Bun__sys__statIsReg(st.st_mode) }) return CopyResult.none();
            let path_raw: ZBoxPtr = null;
            if (!unsafe { Bun__sys__win__getFdPathOwned(_.source.fd, &path_raw) }) return CopyResult.none();
            const fd_path = jf.OwnedZBox{ ptr: path_raw };
            unsafe { Bun__sys__win__zboxMakeLongPath(fd_path.ptr); }
            const native = unsafe { jf.Bun__sys__win__fdNative(_.source.fd) };
            const has_path = unsafe { Bun__sys__win__isDeletePending(native) == 0 }
                && statMatches(fd_path.asZStr(), &st);
            if (!has_path || streamName(fd_path.asBytes()).len > 0 || statMatches(to_z, &st)) {
                return CopyResult.none();
            }
            const res = _.copyFile(fd_path.asZStr(), fd_path.asBytes(), to_z, orig_to, &st);
            if (res.err.isErr()) {
                const still_valid = res.err.getErrno() != ERRNO_ECANCELED
                    && unsafe { Bun__sys__win__isDeletePending(native) == 0 }
                    && statMatches(fd_path.asZStr(), &st);
                if (!still_valid) return CopyResult.none();
            }
            return res;
        }

        if (_.source.is_fd || !_.source.resolved_path.isPresent()) return CopyResult.none();
        if (!canUseCopyFile(_.source.resolved_path.asBytes())) return CopyResult.none();
        return _.copyFile(
            _.source.resolved_path.asZStr(),
            _.source.original_path.asSlice(),
            to_z,
            orig_to,
            null,
        );
    }

    fn copyFile(
        from_z: ([*:0]const u8!)?,
        original_from: string,
        to_z: ([*:0]const u8!)?,
        original_to: string,
        expected_source: (*const FileStat!)?,
    ): CopyResult {
        const from_buf = WPathBuf.get();
        const from_enc = from_buf.encode(original_from);
        if (from_enc != 0) return CopyResult.fail(copyError(from_enc, original_from));
        const to_buf = WPathBuf.get();
        const to_enc = to_buf.encode(original_to);
        if (to_enc != 0) return CopyResult.fail(copyError(to_enc, original_to));

        let mkdirp = _.mkdirp_if_not_exists;
        while (true) {
            let errno: i32 = 0;
            const ok = if (exp := expected_source)
                unsafe { Bun__sys__win__copyExpectedFile(from_buf.handle, to_buf.handle, exp, &errno) }
            else
                unsafe { Bun__sys__win__copyFileW(from_buf.handle, to_buf.handle, &errno) };
            if (ok) break;

            if (errno == ERRNO_EBUSY && expected_source == null) {
                let s_st = FileStat{};
                let d_st = FileStat{};
                let e1: SysErrorPtr = null;
                let e2: SysErrorPtr = null;
                const ok1 = unsafe { Bun__sys__statPath(from_z, &s_st, &e1) };
                const ok2 = unsafe { Bun__sys__statPath(to_z, &d_st, &e2) };
                if (e1 != null) { let d1 = jf.SysErrorBox.fromRaw(e1); d1.~init(); }
                if (e2 != null) { let d2 = jf.SysErrorBox.fromRaw(e2); d2.~init(); }
                if (ok1 && ok2 && unsafe { Bun__sys__statIsSameFile(&s_st, &d_st) }) break;
            }
            if (errno == ERRNO_ENOENT) {
                let acc_errno: i32 = 0;
                if (!unsafe { Bun__sys__access(from_z, 0, &acc_errno) } && acc_errno == ERRNO_ENOENT) {
                    return CopyResult.fail(copyError(ERRNO_ENOENT, original_from));
                }
                if (mkdirp) {
                    mkdirp = false;
                    const mk_err = jf.createParentDirs(original_to, original_to);
                    if (mk_err.isErr()) return CopyResult.fail(move mk_err);
                    continue;
                }
            }
            if (errno == ERRNO_EPERM) return CopyResult.fail(copyError(ERRNO_ENOENT, original_to));
            return CopyResult.fail(copyError(errno, original_to));
        }

        let out_st = FileStat{};
        let st_err: SysErrorPtr = null;
        if (!unsafe { Bun__sys__statPath(to_z, &out_st, &st_err) }) {
            return CopyResult.fail(jf.SysErrorBox.fromRaw(st_err).withPath(original_to));
        }
        let size = out_st.st_size;
        if (size > _.max_length && _.max_length != MAX_SIZE) {
            size = _.max_length;
            let fd: jf.Fd = jf.INVALID_FD;
            let o_err: SysErrorPtr = null;
            if (unsafe { jf.Bun__sys__win__openFile(to_z, jf.O_WRONLY, 0, &fd, &o_err) }) {
                let t_err: SysErrorPtr = null;
                * = unsafe { Bun__sys__ftruncate(fd, @as(i64, @intCast(size)), &t_err) };
                if (t_err != null) { let dt = jf.SysErrorBox.fromRaw(t_err); dt.~init(); }
                unsafe { jf.Bun__sys__win__closeFile(fd); }
            } else if (o_err != null) {
                let do_e = jf.SysErrorBox.fromRaw(o_err);
                do_e.~init();
            }
        }
        if (_.has_destination_mode) {
            let ch_err: SysErrorPtr = null;
            if (!unsafe { Bun__sys__chmod(to_z, _.destination_mode, &ch_err) }) {
                return CopyResult.fail(jf.SysErrorBox.fromRaw(ch_err).withPath(original_to));
            }
        }
        return CopyResult.ok(size);
    }

    fn open(): OpenResult {
        let has_borrowed_dst = false;
        let borrowed_dst = jf.JobFile.empty();
        let borrowed_dst_can_block = false;
        if (_.destination.is_fd) {
            let d_res = jf.JobFile.openDestination(_.destination, 0, _.mkdirp_if_not_exists);
            if (d_res.err.isErr()) return OpenResult{ err: move d_res.err };
            const cb = d_res.file.canBlock();
            if (cb.err.isErr()) return OpenResult{ err: move cb.err };
            borrowed_dst = move d_res.file;
            borrowed_dst_can_block = cb.can_block;
            has_borrowed_dst = true;
        }

        let s_res = jf.JobFile.openSource(_.source);
        if (s_res.err.isErr()) return OpenResult{ err: move s_res.err };
        const s_cb = s_res.file.canBlock();
        if (s_cb.err.isErr()) return OpenResult{ err: move s_cb.err };

        let has_src_stat = false;
        let src_stat = FileStat{};
        if (!s_cb.can_block) {
            let se: SysErrorPtr = null;
            if (unsafe { Bun__sys__statFd(s_res.file.fd(), &src_stat, &se) }) {
                has_src_stat = true;
            } else if (se != null) {
                let dse = jf.SysErrorBox.fromRaw(se);
                dse.~init();
            }
        }
        if (has_src_stat && unsafe { Bun__sys__statIsDir(src_stat.st_mode) }) {
            return OpenResult{ err: jf.SysErrorBox.fromCode(ERRNO_EISDIR, TAG_READ) };
        }

        let dst_file = jf.JobFile.empty();
        let dst_can_block = false;
        if (has_borrowed_dst) {
            dst_file = move borrowed_dst;
            dst_can_block = borrowed_dst_can_block;
        } else if (has_src_stat) {
            let d_res = jf.JobFile.openDestination(_.destination, 0, _.mkdirp_if_not_exists);
            if (d_res.err.isErr()) return OpenResult{ err: move d_res.err };
            const d_cb = d_res.file.canBlock();
            if (d_cb.err.isErr()) return OpenResult{ err: move d_cb.err };
            dst_file = move d_res.file;
            dst_can_block = d_cb.can_block;
        } else {
            let d_res = jf.JobFile.openDestination(_.destination, O_TRUNC, _.mkdirp_if_not_exists);
            if (d_res.err.isErr() && d_res.err.getErrno() == ERRNO_EPERM) {
                let orig_err = move d_res.err;
                let retry = jf.JobFile.openDestination(_.destination, 0, _.mkdirp_if_not_exists);
                if (retry.err.isErr()) return OpenResult{ err: move retry.err };
                const d_cb = retry.file.canBlock();
                if (d_cb.err.isErr()) return OpenResult{ err: move d_cb.err };
                let t_err: SysErrorPtr = null;
                if (!unsafe { Bun__sys__ftruncate(retry.file.fd(), 0, &t_err) }) {
                    if (t_err != null) { let dt = jf.SysErrorBox.fromRaw(t_err); dt.~init(); }
                    return OpenResult{ err: move orig_err };
                }
                dst_file = move retry.file;
                dst_can_block = d_cb.can_block;
            } else if (d_res.err.isErr()) {
                return OpenResult{ err: move d_res.err };
            } else {
                const d_cb = d_res.file.canBlock();
                if (d_cb.err.isErr()) return OpenResult{ err: move d_cb.err };
                dst_file = move d_res.file;
                dst_can_block = d_cb.can_block;
            }
        }

        let has_dst_stat = false;
        let dst_stat = FileStat{};
        if (has_src_stat && !dst_can_block) {
            let de: SysErrorPtr = null;
            if (unsafe { Bun__sys__statFd(dst_file.fd(), &dst_stat, &de) }) {
                has_dst_stat = true;
            } else if (de != null) {
                let dde = jf.SysErrorBox.fromRaw(de);
                dde.~init();
            }
        }
        if (has_dst_stat && unsafe { Bun__sys__statIsDir(dst_stat.st_mode) }) {
            const dir_err = jf.SysErrorBox.fromCode(ERRNO_EISDIR, TAG_OPEN);
            return OpenResult{ err: _.destination.attachPath(dir_err) };
        }

        const is_same = has_src_stat && has_dst_stat
            && unsafe { Bun__sys__statIsSameFile(&src_stat, &dst_stat) }
            && isSameDeviceStream(s_res.file.fd(), dst_file.fd(), src_stat.st_nlink > 1);
        const read_at_off = has_src_stat
            && (_.offset > 0 || (s_res.file.isBorrowed() && !(dst_file.isBorrowed() && dst_can_block)));
        const dst_size: u64 = if (!has_src_stat) 0 else if (has_dst_stat) dst_stat.st_size else MAX_SIZE;

        return OpenResult{
            transfer: Transfer{
                source: move s_res.file,
                source_can_block: s_cb.can_block,
                source_size: if (has_src_stat) src_stat.st_size else 0,
                offset: _.offset,
                should_read_at_offset: read_at_off,
                destination: move dst_file,
                destination_can_block: dst_can_block,
                destination_size: dst_size,
                is_same_file: is_same,
                max_length: _.max_length,
                has_mode: _.has_destination_mode,
                mode: _.destination_mode,
            },
            err: jf.SysErrorBox.ok(),
        };
    }

    ~init() {
        _.source.~init();
        _.destination.~init();
        _.err.~init();
        _.pending_transfer.~init();
    }
}

fn copyFileWorkCb(job: RunningJobPtr, io: jf.BlockingIoPtr) callconv(.c) {
    const job_ptr = unsafe { Bun__CopyFile__off(job) };
    if (unsafe { job_ptr.has_pending_transfer }) {
        unsafe { job_ptr.has_pending_transfer = false; }
        let transfer = unsafe { move job_ptr.pending_transfer };
        const res = transfer.run(io);
        unsafe {
            job_ptr.copied = res.copied;
            job_ptr.err = res.err.clone();
        }
    }
}
