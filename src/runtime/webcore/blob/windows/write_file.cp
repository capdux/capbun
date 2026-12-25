// Source: bun-v1.5.0 src/runtime/webcore/blob/windows/write_file.rs | Eco: bun-only

//! Windows off-thread and small-write `Blob` file writer.

import * as jf from "./job_file.cp";

pub type JSGlobalObjectPtr = *!?;
pub type JsThreadPtr = *!?;
pub type RunningJobPtr = *!?;
pub type StorePtr = *!?;
pub type BlobPtr = *!?;
pub type PromiseStrongPtr = *!?;
pub type JSValue = i64;
pub type SizeType = u64;

pub const O_TRUNC: i32 = 0x0200;
pub const O_SEQUENTIAL: i32 = 0x0020;
pub const OPEN_FLAGS: i32 = O_TRUNC | O_SEQUENTIAL;

pub const STDIO_STDOUT: u8 = 1;
pub const STDIO_STDERR: u8 = 2;

pub err JsError {
    PendingException,
}

pub const RunWorkFn = *const fn (job: RunningJobPtr, io: jf.BlockingIoPtr) callconv(.c) void;

pub @c {
    fn Bun__Store__ref(store: StorePtr): StorePtr;
    fn Bun__Store__unref(store: StorePtr);
    fn Bun__Store__sharedView(store: StorePtr, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Store__filePathlike(store: StorePtr, out_is_fd: *bool!, out_fd: *jf.Fd!, out_len: *usize!): ([*]const u8!)?;
    fn Bun__Store__initFromBytes(ptr: ([*]const u8!)?, len: usize): StorePtr;

    fn Bun__Blob__offset(blob: BlobPtr): SizeType;
    fn Bun__Blob__sharedViewLen(blob: BlobPtr): usize;

    fn Bun__JSPromiseStrong__init(global: JSGlobalObjectPtr): PromiseStrongPtr;
    fn Bun__JSPromiseStrong__value(promise: PromiseStrongPtr): JSValue;
    fn Bun__JSPromiseStrong__swap(promise: PromiseStrongPtr): JSValue;
    fn Bun__JSPromiseStrong__drop(promise: PromiseStrongPtr);

    fn Bun__JSPromise__resolvedNumber(global: JSGlobalObjectPtr, n: f64): JSValue;
    fn Bun__JSPromise__rejectedWithSysError(global: JSGlobalObjectPtr, err: jf.SysErrorPtr): JSValue;
    fn Bun__JSGlobalObject__jsThreadOfCaller(global: JSGlobalObjectPtr): JsThreadPtr;

    fn Bun__WriteFile__schedule(
        cx: JsThreadPtr,
        write_job: *WriteFile!,
        promise: PromiseStrongPtr,
        global: JSGlobalObjectPtr,
    );
    fn Bun__WriteFile__off(job: RunningJobPtr): *WriteFile!;
    fn Bun__WriteFile__runAndFinish(job: RunningJobPtr, can_block: bool, work: RunWorkFn);
    fn Bun__WriteFile__settle(
        promise_val: JSValue,
        global: JSGlobalObjectPtr,
        ok: bool,
        written: SizeType,
        err_ptr: jf.SysErrorPtr,
    ): bool;

    fn Bun__sys__win__stdioTag(fd: jf.Fd): u8;
    fn Bun__sys__win__isDiskFile(fd: jf.Fd): bool;
    fn Bun__sys__win__isDevicePath(path_z: ([*:0]const u8!)?): bool;
}

/// RAII reference-counted handle to `Store`.
pub struct StoreRef {
    ptr: StorePtr = null,

    static fn fromRaw(ptr: StorePtr): StoreRef {
        return StoreRef{ ptr: ptr };
    }

    static fn retain(ptr: StorePtr): StoreRef {
        return StoreRef{ ptr: unsafe { Bun__Store__ref(ptr) } };
    }

    fn sharedView(): string {
        if (p := _.ptr) {
            let n: usize = 0;
            const raw = unsafe { Bun__Store__sharedView(p, &n) };
            if (b := raw) {
                return unsafe { b[0..n] };
            }
        }
        return "";
    }

    fn takeRaw(*_): StorePtr {
        const out = _.ptr;
        _.ptr = null;
        return out;
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__Store__unref(p); }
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
        const out = unsafe { Bun__JSPromiseStrong__swap(_.ptr) };
        return out;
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

pub struct WriteFile {
    source: StoreRef = StoreRef.fromRaw(null),
    /// Byte range within `source`.
    range_start: usize = 0,
    range_end: usize = 0,
    mkdirp: bool = false,
    target: jf.Target = jf.Target{ is_fd: true, fd: jf.INVALID_FD },
    /// Set if `target` is open already.
    file: jf.JobFile = jf.JobFile.empty(),
    has_file: bool = false,
    result_err: jf.SysErrorBox = jf.SysErrorBox.ok(),
    open_err: jf.SysErrorBox = jf.SysErrorBox.ok(),
    can_block: bool = false,

    static const OUTLIVES_SCRIPT: bool = false;
    /// A Worker completes its writes before it exits.
    static const SHOULD_RUN_DURING_TEARDOWN: bool = true;

    /// `source` is the store of `source_blob`. Returns the promise.
    static fn start(
        destination: StorePtr,
        move source: StoreRef,
        source_blob: BlobPtr,
        mkdirp: bool,
        cx: JsThreadPtr,
        global: JSGlobalObjectPtr,
    ): JSValue {
        const view = source.sharedView();
        const raw_offset = @as(usize, @intCast(unsafe { Bun__Blob__offset(source_blob) }));
        const start_idx = if (raw_offset < view.len) raw_offset else view.len;
        const blob_len = unsafe { Bun__Blob__sharedViewLen(source_blob) };
        const end_idx = start_idx + blob_len;
        const pathlike = storePathlike(destination);
        const target = jf.Target.init(pathlike);
        return WriteFile.schedule(move source, start_idx, end_idx, mkdirp, move target, jf.JobFile.empty(), false, cx, global);
    }

    static fn schedule(
        move source: StoreRef,
        range_start: usize,
        range_end: usize,
        mkdirp: bool,
        move target: jf.Target,
        move file: jf.JobFile,
        has_file: bool,
        cx: JsThreadPtr,
        global: JSGlobalObjectPtr,
    ): JSValue {
        target.markBusy();
        let write = WriteFile{
            source: move source,
            range_start: range_start,
            range_end: range_end,
            mkdirp: mkdirp,
            target: move target,
            file: move file,
            has_file: has_file,
            result_err: jf.SysErrorBox.ok(),
            open_err: jf.SysErrorBox.ok(),
            can_block: false,
        };
        let promise = PromiseStrong.init(global);
        const value = promise.value();
        unsafe { Bun__WriteFile__schedule(cx, &write, promise.takeRaw(), global); }
        return value;
    }

    /// Writes on this thread, except to a pipe, whose reader may be waiting for it. `null` leaves the write to `start`.
    static fn startSmall(
        pathlike: jf.PathOrFileDescriptor,
        bytes: string,
        global: JSGlobalObjectPtr,
    ): JSValue? {
        const target = jf.Target.init(pathlike);
        let is_allowed = false;
        if (target.is_fd) {
            const tag = unsafe { Bun__sys__win__stdioTag(target.fd) };
            is_allowed = tag == STDIO_STDOUT || tag == STDIO_STDERR || unsafe { Bun__sys__win__isDiskFile(target.fd) };
        } else {
            if (target.resolved_err.isOk() && target.resolved_path.isPresent()) {
                is_allowed = !unsafe { Bun__sys__win__isDevicePath(target.resolved_path.asZStr()) };
            }
        }
        if (!is_allowed) {
            return null;
        }
        const opened = jf.JobFile.openDestination(target, OPEN_FLAGS, false);
        if (opened.err.isErr()) {
            if (opened.err.getErrno() == jf.ERRNO_ENOENT) {
                return null;
            }
            let attached = target.attachPathOrFd(opened.err);
            return unsafe { Bun__JSPromise__rejectedWithSysError(global, attached.takeRaw()) };
        }
        // Through a link. Another open would be another connection.
        let needs_async = false;
        if (!opened.file.isBorrowed()) {
            const cb = opened.file.canBlock();
            needs_async = cb.ok && cb.can_block;
        }
        if (needs_async) {
            const raw_store = unsafe { Bun__Store__initFromBytes(bytes.ptr, bytes.len) };
            const source = StoreRef.fromRaw(raw_store);
            const cx = unsafe { Bun__JSGlobalObject__jsThreadOfCaller(global) };
            return WriteFile.schedule(move source, 0, bytes.len, false, move target, move opened.file, true, cx, global);
        } else {
            const write_err = opened.file.writeAll(bytes, null);
            if (write_err.isOk()) {
                target.noteWritten();
                return unsafe { Bun__JSPromise__resolvedNumber(global, @as(f64, @floatFromInt(bytes.len))) };
            }
            let attached = target.attachPathOrFd(write_err);
            return unsafe { Bun__JSPromise__rejectedWithSysError(global, attached.takeRaw()) };
        }
    }

    static fn run(job: RunningJobPtr) {
        const w = unsafe { Bun__WriteFile__off(job) };
        let open_ok = false;
        if (unsafe { w.has_file }) {
            unsafe { w.has_file = false; }
            open_ok = true;
        } else {
            let opened = jf.JobFile.openDestination(unsafe { w.target }, OPEN_FLAGS, unsafe { w.mkdirp });
            if (opened.err.isOk()) {
                unsafe { w.file = move opened.file; }
                open_ok = true;
            } else {
                unsafe { w.open_err = move opened.err; }
            }
        }
        // A bad descriptor is reported by the write.
        let can_block = false;
        if (open_ok) {
            const cb = unsafe { w.file.canBlock() };
            can_block = cb.ok && cb.can_block;
        }
        unsafe { w.can_block = can_block; }
        unsafe { Bun__WriteFile__runAndFinish(job, can_block, writeFileWork); }
    }

    static fn then(move w: WriteFile, move promise: PromiseStrong, global: JSGlobalObjectPtr)!JsError {
        let ok = false;
        let written: SizeType = 0;
        let err_box = jf.SysErrorBox.ok();
        if (w.result_err.isOk()) {
            w.target.noteWritten();
            ok = true;
            written = @as(SizeType, @intCast(w.range_end - w.range_start));
        } else {
            err_box = w.target.attachPathOrFd(w.result_err);
        }
        w.target.~init();
        w.source.~init();
        const pval = promise.swap();
        const settled = unsafe { Bun__WriteFile__settle(pval, global, ok, written, err_box.takeRaw()) };
        if (!settled) {
            return error.PendingException;
        }
    }

    ~init() {
        _.file.~init();
        _.target.~init();
        _.source.~init();
        _.result_err.~init();
        _.open_err.~init();
    }
}

fn writeFileWork(job: RunningJobPtr, io: jf.BlockingIoPtr) callconv(.c) {
    const w = unsafe { Bun__WriteFile__off(job) };
    if (unsafe { w.open_err.isErr() }) {
        unsafe { w.result_err = w.open_err.clone(); }
        return;
    }
    const view = unsafe { w.source.sharedView() };
    const start_idx = unsafe { w.range_start };
    const end_idx = unsafe { w.range_end };
    const bytes = view[start_idx..end_idx];
    const blocking = if (unsafe { w.can_block }) io else null;
    unsafe { w.result_err = w.file.writeAll(bytes, blocking); }
    unsafe { w.file.~init(); }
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
