// Source: bun-v1.5.0 src/runtime/webcore/blob/windows/job_file.rs | Eco: decouple

//! The file a `ReadFile`, `WriteFile` or `CopyFile` job operates on.

pub type Fd = isize;
pub type NativeHandle = *!?;
pub type SysErrorPtr = *!?;
pub type BlockingIoPtr = *!?;
pub type ZBoxPtr = *!?;

pub const INVALID_FD: Fd = -1;
pub const DEFAULT_PERMISSION: u32 = 0o666;
pub const O_RDONLY: i32 = 0;
pub const O_WRONLY: i32 = 1;
pub const O_CREAT: i32 = 0x0100;
pub const ERRNO_ENOENT: i32 = 2;
pub const ERRNO_EAGAIN: i32 = 11;
pub const TAG_WRITE: u32 = 1;

pub enum FileKind: u8 {
    File = 0,
    Pipe = 1,
    Console = 2,
    Other = 3,
}

pub union(enum) PathOrFileDescriptor {
    fd: Fd,
    path: string,
}

pub @c {
    fn Bun__SysError__drop(err_ptr: SysErrorPtr);
    fn Bun__SysError__clone(err_ptr: SysErrorPtr): SysErrorPtr;
    fn Bun__SysError__fromCode(errno: i32, syscall_tag: u32): SysErrorPtr;
    fn Bun__SysError__oom(): SysErrorPtr;
    fn Bun__SysError__getErrno(err_ptr: SysErrorPtr): i32;
    fn Bun__SysError__getSyscall(err_ptr: SysErrorPtr): u32;
    fn Bun__SysError__withPath(err_ptr: SysErrorPtr, ptr: ([*]const u8!)?, len: usize): SysErrorPtr;
    fn Bun__SysError__withFd(err_ptr: SysErrorPtr, fd: Fd): SysErrorPtr;

    fn Bun__Bytes__allocCopy(ptr: ([*]const u8!)?, len: usize): ([*]const u8!)?;
    fn Bun__Bytes__free(ptr: ([*]const u8!)?, len: usize);

    fn Bun__ZBox__drop(ptr: ZBoxPtr);
    fn Bun__ZBox__asBytes(ptr: ZBoxPtr, out_len: *usize!): ([*]const u8!)?;
    fn Bun__ZBox__asZStr(ptr: ZBoxPtr): ([*:0]const u8!)?;

    fn Bun__sys__win__verbatimPath(
        path_ptr: ([*]const u8!)?,
        path_len: usize,
        out_zbox: *ZBoxPtr!,
        out_err: *SysErrorPtr!,
    ): bool;
    fn Bun__sys__win__markConcurrentReader(fd: Fd);
    fn Bun__node_fs__noteOpenedForWrite(ptr: ([*]const u8!)?, len: usize, truncate: bool);
    fn Bun__sys__win__openFile(
        path_z: ([*:0]const u8!)?,
        flags: i32,
        mode: u32,
        out_fd: *Fd!,
        out_err: *SysErrorPtr!,
    ): bool;
    fn Bun__sys__win__closeFile(fd: Fd);
    fn Bun__sys__win__fileKind(fd: Fd, out_kind: *u8!, out_err: *SysErrorPtr!): bool;
    fn Bun__sys__win__fdNative(fd: Fd): NativeHandle;
    fn Bun__sys__win__write(fd: Fd, ptr: ([*]const u8!)?, len: usize, out_written: *usize!, out_err: *SysErrorPtr!): bool;
    fn Bun__BlockingIo__write(io: BlockingIoPtr, fd: Fd, ptr: ([*]const u8!)?, len: usize, out_written: *usize!, out_err: *SysErrorPtr!): bool;
    fn Bun__sys__win__namedPipeSetBlocking(handle: NativeHandle): bool;
    fn Bun__paths__dirname(ptr: ([*]const u8!)?, len: usize, out_len: *usize!): ([*]const u8!)?;
    fn Bun__blob__mkdirp(ptr: ([*]const u8!)?, len: usize, out_err: *SysErrorPtr!): bool;
}

/// Owning handle to `sys::Error` with deterministic RAII release.
pub struct SysErrorBox {
    ptr: SysErrorPtr = null,

    static fn ok(): SysErrorBox {
        return SysErrorBox{ ptr: null };
    }

    static fn fromRaw(ptr: SysErrorPtr): SysErrorBox {
        return SysErrorBox{ ptr: ptr };
    }

    static fn fromCode(errno: i32, syscall_tag: u32): SysErrorBox {
        return SysErrorBox{ ptr: unsafe { Bun__SysError__fromCode(errno, syscall_tag) } };
    }

    static fn oom(): SysErrorBox {
        return SysErrorBox{ ptr: unsafe { Bun__SysError__oom() } };
    }

    fn isOk(): bool {
        return _.ptr == null;
    }

    fn isErr(): bool {
        return _.ptr != null;
    }

    fn clone(): SysErrorBox {
        if (p := _.ptr) {
            return SysErrorBox{ ptr: unsafe { Bun__SysError__clone(p) } };
        }
        return SysErrorBox{ ptr: null };
    }

    fn getErrno(): i32 {
        if (p := _.ptr) {
            return unsafe { Bun__SysError__getErrno(p) };
        }
        return 0;
    }

    fn syscall(): u32 {
        if (p := _.ptr) {
            return unsafe { Bun__SysError__getSyscall(p) };
        }
        return 0;
    }

    fn withPath(path: string): SysErrorBox {
        if (p := _.ptr) {
            return SysErrorBox{ ptr: unsafe { Bun__SysError__withPath(p, path.ptr, path.len) } };
        }
        return SysErrorBox{ ptr: null };
    }

    fn withFd(fd: Fd): SysErrorBox {
        if (p := _.ptr) {
            return SysErrorBox{ ptr: unsafe { Bun__SysError__withFd(p, fd) } };
        }
        return SysErrorBox{ ptr: null };
    }

    fn takeRaw(*_): SysErrorPtr {
        const out = _.ptr;
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__SysError__drop(p); }
        }
    }
}

/// Owning `Box<[u8]>` byte buffer with RAII release.
pub struct OwnedBytes {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,

    static fn empty(): OwnedBytes {
        return OwnedBytes{ ptr: null, len: 0 };
    }

    static fn copyFrom(slice: string): OwnedBytes {
        if (slice.len == 0) {
            return OwnedBytes{ ptr: null, len: 0 };
        }
        const raw = unsafe { Bun__Bytes__allocCopy(slice.ptr, slice.len) };
        return OwnedBytes{ ptr: raw, len: slice.len };
    }

    fn asSlice(): string {
        if (p := _.ptr) {
            return unsafe { p[0.._.len] };
        }
        return "";
    }

    ~init() {
        if (p := _.ptr) {
            const n = _.len;
            _.ptr = null;
            _.len = 0;
            unsafe { Bun__Bytes__free(p, n); }
        }
    }
}

/// Owning `ZBox` null-terminated path handle with RAII release.
pub struct OwnedZBox {
    ptr: ZBoxPtr = null,

    static fn empty(): OwnedZBox {
        return OwnedZBox{ ptr: null };
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn asBytes(): string {
        if (p := _.ptr) {
            let n: usize = 0;
            const raw = unsafe { Bun__ZBox__asBytes(p, &n) };
            if (b := raw) {
                return unsafe { b[0..n] };
            }
        }
        return "";
    }

    fn asZStr(): ([*:0]const u8!)? {
        if (p := _.ptr) {
            return unsafe { Bun__ZBox__asZStr(p) };
        }
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__ZBox__drop(p); }
        }
    }
}

/// What a job opens: either a file descriptor or a resolved Windows verbatim path.
pub struct Target {
    is_fd: bool = true,
    fd: Fd = INVALID_FD,
    resolved_path: OwnedZBox = OwnedZBox.empty(),
    resolved_err: SysErrorBox = SysErrorBox.ok(),
    original_path: OwnedBytes = OwnedBytes.empty(),

    /// Resolves a path like `node:fs`.
    static fn init(pathlike: PathOrFileDescriptor): Target {
        switch (pathlike) {
            .fd fd => return Target{ is_fd: true, fd: fd },
            .path orig => {
                let zbox: ZBoxPtr = null;
                let err_ptr: SysErrorPtr = null;
                const ok = unsafe { Bun__sys__win__verbatimPath(orig.ptr, orig.len, &zbox, &err_ptr) };
                return Target{
                    is_fd: false,
                    fd: INVALID_FD,
                    resolved_path: OwnedZBox{ ptr: if (ok) zbox else null },
                    resolved_err: SysErrorBox.fromRaw(if (ok) null else err_ptr),
                    original_path: OwnedBytes.copyFrom(orig),
                };
            },
        }
    }

    /// Call before another thread uses the target.
    fn markBusy() {
        if (_.is_fd) {
            unsafe { Bun__sys__win__markConcurrentReader(_.fd); }
        }
    }

    fn attachPath(err: SysErrorBox): SysErrorBox {
        if (_.is_fd) {
            return err.clone();
        }
        return err.withPath(_.original_path.asSlice());
    }

    fn attachPathOrFd(err: SysErrorBox): SysErrorBox {
        if (_.is_fd) {
            return err.withFd(_.fd);
        }
        return err.withPath(_.original_path.asSlice());
    }

    fn noteWritten() {
        if (!_.is_fd) {
            const orig = _.original_path.asSlice();
            unsafe { Bun__node_fs__noteOpenedForWrite(orig.ptr, orig.len, true); }
        }
    }

    ~init() {
        _.resolved_path.~init();
        _.resolved_err.~init();
        _.original_path.~init();
    }
}

pub struct CanBlockResult {
    ok: bool = false,
    can_block: bool = false,
    err: SysErrorBox = SysErrorBox.ok(),

    ~init() {
        _.err.~init();
    }
}

pub struct JobFile {
    fd_val: Fd = INVALID_FD,
    owned: bool = false,

    static fn empty(): JobFile {
        return JobFile{ fd_val: INVALID_FD, owned: false };
    }

    static fn openSource(target: Target): JobFileResult {
        if (target.is_fd) {
            return JobFileResult{ file: JobFile{ fd_val: target.fd, owned: false }, err: SysErrorBox.ok() };
        }
        if (target.resolved_err.isErr()) {
            const attached = target.attachPath(target.resolved_err);
            return JobFileResult{ file: JobFile.empty(), err: move attached };
        }
        let out_fd: Fd = INVALID_FD;
        let out_err: SysErrorPtr = null;
        const ok = unsafe { Bun__sys__win__openFile(target.resolved_path.asZStr(), O_RDONLY, 0, &out_fd, &out_err) };
        if (!ok) {
            const raw_err = SysErrorBox.fromRaw(out_err);
            const attached = target.attachPath(raw_err);
            return JobFileResult{ file: JobFile.empty(), err: move attached };
        }
        return JobFileResult{ file: JobFile{ fd_val: out_fd, owned: true }, err: SysErrorBox.ok() };
    }

    static fn openDestination(target: Target, extra_flags: i32, should_mkdirp: bool): JobFileResult {
        if (target.is_fd) {
            return JobFileResult{ file: JobFile{ fd_val: target.fd, owned: false }, err: SysErrorBox.ok() };
        }
        const orig = target.original_path.asSlice();
        if (target.resolved_err.isErr()) {
            const attached = target.resolved_err.withPath(orig);
            return JobFileResult{ file: JobFile.empty(), err: move attached };
        }
        let do_mkdirp = should_mkdirp;
        const path_z = target.resolved_path.asZStr();
        const path_bytes = target.resolved_path.asBytes();
        while (true) {
            let out_fd: Fd = INVALID_FD;
            let out_err: SysErrorPtr = null;
            const flags = O_WRONLY | O_CREAT | extra_flags;
            const ok = unsafe { Bun__sys__win__openFile(path_z, flags, DEFAULT_PERMISSION, &out_fd, &out_err) };
            if (ok) {
                return JobFileResult{ file: JobFile{ fd_val: out_fd, owned: true }, err: SysErrorBox.ok() };
            }
            const open_err = SysErrorBox.fromRaw(out_err);
            if (open_err.getErrno() == ERRNO_ENOENT && do_mkdirp) {
                do_mkdirp = false;
                const mk_err = createParentDirs(path_bytes, orig);
                if (mk_err.isErr()) {
                    return JobFileResult{ file: JobFile.empty(), err: move mk_err };
                }
                continue;
            }
            const attached = open_err.withPath(orig);
            return JobFileResult{ file: JobFile.empty(), err: move attached };
        }
    }

    fn isValid(): bool {
        return _.fd_val != INVALID_FD;
    }

    fn isBorrowed(): bool {
        return !_.owned;
    }

    fn fd(): Fd {
        return _.fd_val;
    }

    fn nativeHandle(): NativeHandle {
        return unsafe { Bun__sys__win__fdNative(_.fd_val) };
    }

    /// Whether this is a pipe, a console or another device.
    fn canBlock(): CanBlockResult {
        let kind_raw: u8 = 0;
        let out_err: SysErrorPtr = null;
        const ok = unsafe { Bun__sys__win__fileKind(_.fd_val, &kind_raw, &out_err) };
        if (!ok) {
            return CanBlockResult{ ok: false, can_block: false, err: SysErrorBox.fromRaw(out_err) };
        }
        return CanBlockResult{ ok: true, can_block: kind_raw != @intFromEnum(FileKind.File), err: SysErrorBox.ok() };
    }

    fn writeAll(bytes: string, blocking_io: BlockingIoPtr): SysErrorBox {
        let offset: usize = 0;
        while (offset < bytes.len) {
            const rem = bytes[offset..bytes.len];
            let written: usize = 0;
            let out_err: SysErrorPtr = null;
            let ok = false;
            if (io := blocking_io) {
                ok = unsafe { Bun__BlockingIo__write(io, _.fd_val, rem.ptr, rem.len, &written, &out_err) };
            } else {
                ok = unsafe { Bun__sys__win__write(_.fd_val, rem.ptr, rem.len, &written, &out_err) };
            }
            if (!ok) {
                return SysErrorBox.fromRaw(out_err);
            }
            if (written == 0) {
                const set_ok = unsafe { Bun__sys__win__namedPipeSetBlocking(_.nativeHandle()) };
                if (!set_ok) {
                    return SysErrorBox.fromCode(ERRNO_EAGAIN, TAG_WRITE);
                }
            }
            offset += written;
        }
        return SysErrorBox.ok();
    }

    ~init() {
        if (_.owned && _.fd_val != INVALID_FD) {
            const h = _.fd_val;
            _.fd_val = INVALID_FD;
            _.owned = false;
            unsafe { Bun__sys__win__closeFile(h); }
        }
    }
}

pub struct JobFileResult {
    file: JobFile = JobFile.empty(),
    err: SysErrorBox = SysErrorBox.ok(),

    ~init() {
        _.file.~init();
        _.err.~init();
    }
}

fn dirnameOrSelf(path: string): string {
    let out_len: usize = 0;
    const raw = unsafe { Bun__paths__dirname(path.ptr, path.len, &out_len) };
    if (p := raw) {
        return unsafe { p[0..out_len] };
    }
    return path;
}

pub fn createParentDirs(path: string, original_path: string): SysErrorBox {
    let trimmed = path;
    // Files embedded in a compiled executable are looked up without the `\\?\` prefix.
    if (path.len >= 7 &&
        path[0] == '\\' && path[1] == '\\' && path[2] == '?' && path[3] == '\\' &&
        path[5] == ':' && path[6] == '\\')
    {
        trimmed = path[4..path.len];
    }
    const dir = dirnameOrSelf(trimmed);
    let out_err: SysErrorPtr = null;
    const ok = unsafe { Bun__blob__mkdirp(dir.ptr, dir.len, &out_err) };
    if (!ok) {
        const raw_err = SysErrorBox.fromRaw(out_err);
        return raw_err.withPath(dirnameOrSelf(original_path));
    }
    return SysErrorBox.ok();
}

/// Drops the path, destination and descriptor.
pub fn stripErrorContext(err: SysErrorBox): SysErrorBox {
    return SysErrorBox.fromCode(err.getErrno(), err.syscall());
}
