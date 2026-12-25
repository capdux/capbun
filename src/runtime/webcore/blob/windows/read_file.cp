// Source: bun-v1.5.0 src/runtime/webcore/blob/windows/read_file.rs | Eco: bun-only

//! Windows off-thread `Blob` file reader.

import * as jf from "./job_file.cp";

pub type JsThreadPtr = *!?;
pub type RunningJobPtr = *!?;
pub type StorePtr = *!?;
pub type BlobPtr = *!?;
pub type CompletionPtr = *!?;
pub type SysErrorPtr = *!?;
pub type SizeType = u64;
pub type JSTimeType = f64;

pub const MAX_BUFFER_LEN: usize = 0x7FFF_FFFF;
pub const MIN_READ_LEN: usize = 64 * 1024;
/// Above a power of two, so that a large power-of-two input reaches EOF without another doubling.
pub const INITIAL_CAPACITY: usize = MIN_READ_LEN + 4 * 1024;
/// The kernel probes every page of the buffer before each read.
pub const MAX_READ_LEN: usize = 1024 * 1024;

pub err JsError {
    PendingException,
}

pub enum FailureKind: u8 {
    None = 0,
    Directory = 1,
    System = 2,
}

@c pub struct FileStat {
    st_mode: u32 = 0,
    st_size: u64 = 0,
    mtime_ms: JSTimeType = 0.0,
}

pub const ReadWorkFn = *const fn (job: RunningJobPtr, io: jf.BlockingIoPtr) callconv(.c) void;

pub @c {
    fn Bun__Store__ref(store: StorePtr): StorePtr;
    fn Bun__Store__unref(store: StorePtr);
    fn Bun__Store__filePathlike(store: StorePtr, out_is_fd: *bool!, out_fd: *jf.Fd!, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Store__setLastModified(store: StorePtr, mtime: JSTimeType);

    fn Bun__Blob__store(blob: BlobPtr): StorePtr;
    fn Bun__Blob__partOfFile(blob: BlobPtr, out_offset: *SizeType!, out_max_length: *SizeType!);

    fn Bun__ByteVec__new(): *!?;
    fn Bun__ByteVec__withCapacity(cap: usize): *!?;
    fn Bun__ByteVec__len(vec: *!?): usize;
    fn Bun__ByteVec__tryReserveExact(vec: *!?, additional: usize): bool;
    fn Bun__ByteVec__tryReserve(vec: *!?, additional: usize): bool;
    fn Bun__ByteVec__shrinkToFit(vec: *!?);
    fn Bun__ByteVec__drop(vec: *!?);

    fn Bun__sys__win__fileStat(fd: jf.Fd, out_stat: *FileStat!, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__win__isReg(st_mode: u32): bool;
    fn Bun__sys__win__isDir(st_mode: u32): bool;
    fn Bun__sys__win__seekTo(fd: jf.Fd, offset: u64, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__win__preadAllIntoVec(fd: jf.Fd, vec: *!?, len: usize, offset: u64, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__win__readAllIntoVec(fd: jf.Fd, vec: *!?, len: usize, out_err: *jf.SysErrorPtr!): bool;
    fn Bun__sys__win__namedPipeMaxTransferLen(handle: jf.NativeHandle): usize;
    fn Bun__BlockingIo__readIntoVec(
        io: jf.BlockingIoPtr,
        fd: jf.Fd,
        vec: *!?,
        max_len: usize,
        offset: u64,
        out_read: *usize!,
        out_err: *jf.SysErrorPtr!,
    ): bool;

    fn Bun__ReadFile__schedule(cx: JsThreadPtr, read_job: *ReadFile!, completion: CompletionPtr);
    fn Bun__ReadFile__off(job: RunningJobPtr): *ReadFile!;
    fn Bun__ReadFile__runAndFinish(job: RunningJobPtr, can_block: bool, work: ReadWorkFn);
    fn Bun__ReadFile__completeOk(completion: CompletionPtr, vec: *!?): bool;
    fn Bun__ReadFile__completeDirectoryError(completion: CompletionPtr, store: StorePtr): bool;
    fn Bun__ReadFile__completeSysError(completion: CompletionPtr, store: StorePtr, err_ptr: jf.SysErrorPtr): bool;
    fn Bun__ReadFile__dropCompletion(completion: CompletionPtr);
}

/// RAII reference-counted handle to `Store`.
pub struct ReadStoreRef {
    ptr: StorePtr = null,

    static fn retain(ptr: StorePtr): ReadStoreRef {
        return ReadStoreRef{ ptr: unsafe { Bun__Store__ref(ptr) } };
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__Store__unref(p); }
        }
    }
}

/// RAII handle to `Vec<u8>` owned by a `ReadFile` job.
pub struct ByteVec {
    ptr: *!? = null,

    static fn empty(): ByteVec {
        return ByteVec{ ptr: unsafe { Bun__ByteVec__new() } };
    }

    static fn withCapacity(cap: usize): ByteVec {
        return ByteVec{ ptr: unsafe { Bun__ByteVec__withCapacity(cap) } };
    }

    fn len(): usize {
        if (p := _.ptr) {
            return unsafe { Bun__ByteVec__len(p) };
        }
        return 0;
    }

    fn tryReserveExact(*_, additional: usize): bool {
        return unsafe { Bun__ByteVec__tryReserveExact(_.ptr, additional) };
    }

    fn tryReserve(*_, additional: usize): bool {
        return unsafe { Bun__ByteVec__tryReserve(_.ptr, additional) };
    }

    fn shrinkToFit(*_) {
        unsafe { Bun__ByteVec__shrinkToFit(_.ptr); }
    }

    fn takeRaw(*_): *!? {
        const out = _.ptr;
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__ByteVec__drop(p); }
        }
    }
}

pub struct ReadResult {
    bytes: ByteVec = ByteVec{ ptr: null },
    err: jf.SysErrorBox = jf.SysErrorBox.ok(),

    ~init() {
        _.bytes.~init();
        _.err.~init();
    }
}

pub struct OpenResult {
    file: jf.JobFile = jf.JobFile.empty(),
    stat: FileStat = FileStat{},
    failure: FailureKind = FailureKind.None,
    err: jf.SysErrorBox = jf.SysErrorBox.ok(),

    ~init() {
        _.file.~init();
        _.err.~init();
    }
}

pub struct ReadFile {
    store: ReadStoreRef = ReadStoreRef{ ptr: null },
    target: jf.Target = jf.Target{ is_fd: true, fd: jf.INVALID_FD },
    offset: SizeType = 0,
    max_length: SizeType = 0,
    result_bytes: ByteVec = ByteVec{ ptr: null },
    failure_kind: FailureKind = FailureKind.None,
    failure_err: jf.SysErrorBox = jf.SysErrorBox.ok(),
    /// Copied to the store in `then`.
    has_last_modified: bool = false,
    last_modified: JSTimeType = 0.0,
    /// State handed from `run` to `readFileWork`.
    opened_file: jf.JobFile = jf.JobFile.empty(),
    opened_stat: FileStat = FileStat{},
    can_block: bool = false,

    static const OUTLIVES_SCRIPT: bool = false;

    static fn start(blob: BlobPtr, completion: CompletionPtr, cx: JsThreadPtr) {
        const raw_store = unsafe { Bun__Blob__store(blob) };
        const store = ReadStoreRef.retain(raw_store);
        let offset: SizeType = 0;
        let max_length: SizeType = 0;
        unsafe { Bun__Blob__partOfFile(blob, &offset, &max_length); }
        const target = jf.Target.init(storePathlike(raw_store));
        target.markBusy();
        let read = ReadFile{
            store: move store,
            target: move target,
            offset: offset,
            max_length: max_length,
            result_bytes: ByteVec.empty(),
            failure_kind: FailureKind.None,
            failure_err: jf.SysErrorBox.ok(),
            has_last_modified: false,
            last_modified: 0.0,
            opened_file: jf.JobFile.empty(),
            opened_stat: FileStat{},
            can_block: false,
        };
        unsafe { Bun__ReadFile__schedule(cx, &read, completion); }
    }

    fn open(*_): OpenResult {
        let opened = jf.JobFile.openSource(_.target);
        if (opened.err.isErr()) {
            return OpenResult{
                file: jf.JobFile.empty(),
                stat: FileStat{},
                failure: FailureKind.System,
                err: move opened.err,
            };
        }
        let stat = FileStat{};
        let stat_err: SysErrorPtr = null;
        const ok = unsafe { Bun__sys__win__fileStat(opened.file.fd(), &stat, &stat_err) };
        if (!ok) {
            const raw_err = jf.SysErrorBox.fromRaw(stat_err);
            return OpenResult{
                file: jf.JobFile.empty(),
                stat: FileStat{},
                failure: FailureKind.System,
                err: jf.stripErrorContext(raw_err),
            };
        }
        _.has_last_modified = true;
        _.last_modified = stat.mtime_ms;
        if (unsafe { Bun__sys__win__isDir(stat.st_mode) }) {
            return OpenResult{
                file: jf.JobFile.empty(),
                stat: stat,
                failure: FailureKind.Directory,
                err: jf.SysErrorBox.ok(),
            };
        }
        return OpenResult{
            file: move opened.file,
            stat: stat,
            failure: FailureKind.None,
            err: jf.SysErrorBox.ok(),
        };
    }

    fn readRegularFile(file: jf.JobFile, size: u64): ReadResult {
        const avail = if (size > _.offset) (size - _.offset) else 0;
        const clamped = if (avail < _.max_length) avail else _.max_length;
        const len = @as(usize, @intCast(clamped));
        if (file.isBorrowed() && _.offset > 0) {
            // Leaves the caller's file position at the start of the slice.
            let ignored_err: SysErrorPtr = null;
            * = unsafe { Bun__sys__win__seekTo(file.fd(), _.offset, &ignored_err) };
            if (p := ignored_err) {
                unsafe { jf.Bun__SysError__drop(p); }
            }
        }
        if (len == 0) {
            return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.ok() };
        }
        if (len > MAX_BUFFER_LEN) {
            return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.oom() };
        }
        let bytes = ByteVec.empty();
        if (!bytes.tryReserveExact(len)) {
            return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.oom() };
        }
        let out_err: SysErrorPtr = null;
        let ok = false;
        if (file.isBorrowed()) {
            ok = unsafe { Bun__sys__win__preadAllIntoVec(file.fd(), bytes.ptr, len, _.offset, &out_err) };
        } else {
            if (_.offset > 0) {
                if (!unsafe { Bun__sys__win__seekTo(file.fd(), _.offset, &out_err) }) {
                    return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.fromRaw(out_err) };
                }
            }
            ok = unsafe { Bun__sys__win__readAllIntoVec(file.fd(), bytes.ptr, len, &out_err) };
        }
        if (!ok) {
            return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.fromRaw(out_err) };
        }
        return ReadResult{ bytes: move bytes, err: jf.SysErrorBox.ok() };
    }

    static fn run(job: RunningJobPtr) {
        const r = unsafe { Bun__ReadFile__off(job) };
        let opened = unsafe { r.open() };
        let can_block = false;
        if (opened.failure == FailureKind.None) {
            can_block = !unsafe { Bun__sys__win__isReg(opened.stat.st_mode) };
            unsafe { r.opened_file = move opened.file; }
            unsafe { r.opened_stat = opened.stat; }
        } else {
            unsafe { r.failure_kind = opened.failure; }
            unsafe { r.failure_err = move opened.err; }
        }
        unsafe { r.can_block = can_block; }
        unsafe { Bun__ReadFile__runAndFinish(job, can_block, readFileWork); }
    }

    static fn then(move r: ReadFile, completion: CompletionPtr)!JsError {
        if (r.has_last_modified) {
            unsafe { Bun__Store__setLastModified(r.store.ptr, r.last_modified); }
        }
        let ok = false;
        switch (r.failure_kind) {
            .None => {
                ok = unsafe { Bun__ReadFile__completeOk(completion, r.result_bytes.takeRaw()) };
            },
            .Directory => {
                ok = unsafe { Bun__ReadFile__completeDirectoryError(completion, r.store.ptr) };
            },
            .System => {
                ok = unsafe { Bun__ReadFile__completeSysError(completion, r.store.ptr, r.failure_err.takeRaw()) };
            },
        }
        if (!ok) {
            return error.PendingException;
        }
    }

    ~init() {
        _.opened_file.~init();
        _.result_bytes.~init();
        _.failure_err.~init();
        _.target.~init();
        _.store.~init();
    }
}

fn readFileWork(job: RunningJobPtr, io: jf.BlockingIoPtr) callconv(.c) {
    const r = unsafe { Bun__ReadFile__off(job) };
    if (unsafe { r.failure_kind != FailureKind.None }) {
        return;
    }
    let res = ReadResult{};
    if (unsafe { r.can_block }) {
        const max_len = @as(usize, @intCast(unsafe { r.max_length }));
        res = readStream(unsafe { r.opened_file }, unsafe { r.offset }, max_len, io);
    } else {
        res = unsafe { r.readRegularFile(r.opened_file, r.opened_stat.st_size) };
    }
    unsafe { r.opened_file.~init(); }
    if (res.err.isOk()) {
        unsafe { r.result_bytes = move res.bytes; }
    } else {
        unsafe { r.failure_kind = FailureKind.System; }
        unsafe { r.failure_err = jf.stripErrorContext(res.err); }
    }
}

pub fn readStream(
    file: jf.JobFile,
    offset: u64,
    max_length: usize,
    io: jf.BlockingIoPtr,
): ReadResult {
    const pipe_max = unsafe { Bun__sys__win__namedPipeMaxTransferLen(file.nativeHandle()) };
    const max_read_len = if (MAX_READ_LEN < pipe_max) MAX_READ_LEN else pipe_max;
    const init_cap = if (max_length < INITIAL_CAPACITY) max_length else INITIAL_CAPACITY;
    let bytes = ByteVec.withCapacity(init_cap);
    while (bytes.len() < max_length) {
        const cur_len = bytes.len();
        const remaining = max_length - cur_len;
        const reserve_len = if (remaining < MIN_READ_LEN) remaining else MIN_READ_LEN;
        if (cur_len > MAX_BUFFER_LEN || !bytes.tryReserve(reserve_len)) {
            return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.oom() };
        }
        const cur_offset = offset + @as(u64, @intCast(cur_len));
        const chunk_len = if (remaining < max_read_len) remaining else max_read_len;
        let bytes_read: usize = 0;
        let out_err: SysErrorPtr = null;
        const ok = unsafe {
            Bun__BlockingIo__readIntoVec(io, file.fd(), bytes.ptr, chunk_len, cur_offset, &bytes_read, &out_err)
        };
        if (!ok) {
            return ReadResult{ bytes: ByteVec.empty(), err: jf.SysErrorBox.fromRaw(out_err) };
        }
        if (bytes_read == 0) {
            break;
        }
    }
    bytes.shrinkToFit();
    return ReadResult{ bytes: move bytes, err: jf.SysErrorBox.ok() };
}

fn storePathlike(store: StorePtr): jf.PathOrFileDescriptor {
    let is_fd = false;
    let fd: jf.Fd = jf.INVALID_FD;
    let len: usize = 0;
    const raw = unsafe { Bun__Store__filePathlike(store, &is_fd, &fd, &len) };
    if (is_fd) {
        return jf.PathOrFileDescriptor{ fd: fd };
    }
    if (p := raw) {
        return jf.PathOrFileDescriptor{ path: unsafe { p[0..len] } };
    }
    return jf.PathOrFileDescriptor{ path: "" };
}
