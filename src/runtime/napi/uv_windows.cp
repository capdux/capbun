// Source: bun-v1.5.0 src/runtime/napi/uv_windows.rs | Eco: standalone

//! The `uv_*` functions that call into the OS and need no loop. The POSIX versions are in `uv-polyfills.c`.

pub type BOOL = i32;
pub type HANDLE = *!?;
pub type WPathPoolHandle = *!?;
pub type Wtf8BufHandle = *!?;

pub const FALSE: BOOL = 0;
pub const TRUE: BOOL = 1;

pub const UV_E_INVAL: c_int = 4071;
pub const UV_E_BUSY: c_int = 4082;
pub const UV_E_CANCELED: c_int = 4081;
pub const UV_E_NOBUFS: c_int = 4060;

/// `uv_mutex_t` on Windows.
@opaque pub struct CRITICAL_SECTION {}

@c pub struct INIT_ONCE {
    ptr: *!? = null,
}

/// Matches `uv_once_t`.
@c pub struct UvOnce {
    unused: u8 = 0,
    init_once: INIT_ONCE = INIT_ONCE{},
}

@assertLayout(UvOnce, 16);

comptime {
    if (@offsetOf(UvOnce, "init_once") != 8) {
        @compileError("UvOnce.init_once offset must be 8");
    }
    if (UV_E_INVAL != 4071 || UV_E_BUSY != 4082 || UV_E_CANCELED != 4081 || UV_E_NOBUFS != 4060) {
        @compileError("UV_E constants mismatch");
    }
}

pub type RawVoidPtr = *!?;
pub const PINIT_ONCE_FN = *const fn (*INIT_ONCE!, RawVoidPtr, (*RawVoidPtr!)?) callconv(.c) BOOL;
pub const UvOnceCb = *const fn () callconv(.c) void;

pub @c {
    fn InitializeCriticalSection(section: *CRITICAL_SECTION!);
    fn DeleteCriticalSection(section: *CRITICAL_SECTION!);
    fn EnterCriticalSection(section: *CRITICAL_SECTION!);
    fn TryEnterCriticalSection(section: *CRITICAL_SECTION!): BOOL;
    fn LeaveCriticalSection(section: *CRITICAL_SECTION!);
    fn InitOnceExecuteOnce(
        once: *INIT_ONCE!,
        init_fn: PINIT_ONCE_FN,
        parameter: RawVoidPtr,
        context: (*RawVoidPtr!)?,
    ): BOOL;

    fn Bun__win32__wPathBufferPoolGet(out_ptr: *([*]u16!)?!, out_len: *usize!): WPathPoolHandle;
    fn Bun__win32__wPathBufferPoolRelease(handle: WPathPoolHandle);
    fn Bun__win32__getCurrentDirectoryW(buf: [*]u16!, cap: usize, out_len: *usize!, out_win32_err: *u32!): bool;
    fn Bun__win32__win32ErrorToNodeErrno(win32_err: u32): c_int;
    fn Bun__errno__errnoToUv(errno_val: c_int): c_int;
    fn Bun__errno__uvTranslateSysError(code: c_int): c_int;

    fn Bun__strings__wtf16ToWtf8(
        wptr: [*]const u16!,
        wlen: usize,
        out_ptr: *([*]const u8!)?!,
        out_len: *usize!,
    ): Wtf8BufHandle;
    fn Bun__strings__wtf8BufDrop(handle: Wtf8BufHandle);

    fn Bun__win32__getCurrentProcessId(): u32;
    fn Bun__win32__parentProcessId(out_ppid: *u32!): bool;
    fn Bun__Timespec__nowRealTimeNs(): u64;
    fn Bun__Fd__fromCrtNative(fd: c_int): HANDLE;
    fn Bun__win32__openOsfhandle(handle: HANDLE): c_int;
}

/// RAII guard for a pooled UTF-16 path buffer.
struct WPathBufferGuard {
    raw: WPathPoolHandle = null,
    ptr: ([*]u16!)? = null,
    len: usize = 0,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__win32__wPathBufferPoolRelease(_.raw);
            }
            _.raw = null;
        }
    }
}

/// RAII guard for an allocated WTF-8 string buffer.
struct Wtf8BufGuard {
    raw: Wtf8BufHandle = null,
    ptr: ([*]const u8!)? = null,
    len: usize = 0,

    fn asSlice(): string {
        if (_.ptr == null || _.len == 0) {
            return "";
        }
        return unsafe { _.ptr.?[0.._.len] };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__strings__wtf8BufDrop(_.raw);
            }
            _.raw = null;
        }
    }
}

/// SAFETY: `mutex` points to memory for an uninitialized `uv_mutex_t`.
pub export fn uv_mutex_init(mutex: *CRITICAL_SECTION!): c_int {
    unsafe {
        InitializeCriticalSection(mutex);
    }
    return 0;
}

/// A critical section is always recursive.
pub export fn uv_mutex_init_recursive(mutex: *CRITICAL_SECTION!): c_int {
    return uv_mutex_init(mutex);
}

/// SAFETY: `mutex` is initialized, and no thread holds it or waits for it.
pub export fn uv_mutex_destroy(mutex: *CRITICAL_SECTION!) {
    unsafe {
        DeleteCriticalSection(mutex);
    }
}

/// SAFETY: `mutex` is initialized.
pub export fn uv_mutex_lock(mutex: *CRITICAL_SECTION!) {
    unsafe {
        EnterCriticalSection(mutex);
    }
}

/// SAFETY: `mutex` is initialized.
pub export fn uv_mutex_trylock(mutex: *CRITICAL_SECTION!): c_int {
    const acquired = unsafe { TryEnterCriticalSection(mutex) };
    if (acquired == FALSE) {
        return -UV_E_BUSY;
    }
    return 0;
}

/// SAFETY: this thread holds `mutex`.
pub export fn uv_mutex_unlock(mutex: *CRITICAL_SECTION!) {
    unsafe {
        LeaveCriticalSection(mutex);
    }
}

fn invokeOnceCallback(
    once_ptr: *INIT_ONCE!,
    callback_param: RawVoidPtr,
    ctx_ptr: (*RawVoidPtr!)?,
): BOOL {
    * = once_ptr;
    * = ctx_ptr;
    if (callback_param != null) {
        unsafe {
            const cb_slot: *UvOnceCb! = @ptrCast(@alignCast(callback_param.?));
            const cb = cb_slot.*;
            cb();
        }
    }
    return TRUE;
}

/// SAFETY: `guard` was initialized to `UV_ONCE_INIT`, and only `uv_once` has written it since.
pub export fn uv_once(guard: *UvOnce!, callback: UvOnceCb) {
    let cb_local = callback;
    unsafe {
        * = InitOnceExecuteOnce(
            &guard.init_once,
            @ptrCast(&invokeOnceCallback),
            @ptrCast(&cb_local),
            null,
        );
    }
}

/// Sets `*size` to the length excluding the NUL, or on `UV_ENOBUFS` to the required size including it.
///
/// SAFETY: `buffer` points to `*size` writable bytes, unless a pointer is null.
pub export fn uv_cwd(buffer: ([*]u8!)?, size: (*usize!)?) : c_int {
    if (buffer == null || size == null) {
        return -UV_E_INVAL;
    }
    const size_ptr = size.?;
    const capacity = unsafe { size_ptr.* };
    if (capacity == 0) {
        return -UV_E_INVAL;
    }

    let wbuf_ptr: ([*]u16!)? = null;
    let wbuf_cap: usize = 0;
    const wbuf = WPathBufferGuard{
        raw: unsafe { Bun__win32__wPathBufferPoolGet(&wbuf_ptr, &wbuf_cap) },
        ptr: wbuf_ptr,
        len: wbuf_cap,
    };
    if (wbuf.ptr == null || wbuf.len == 0) {
        return -UV_E_INVAL;
    }

    let wlen: usize = 0;
    let win32_err: u32 = 0;
    const ok = unsafe {
        Bun__win32__getCurrentDirectoryW(wbuf.ptr.?, wbuf.len, &wlen, &win32_err)
    };
    if (!ok) {
        const node_errno = unsafe { Bun__win32__win32ErrorToNodeErrno(win32_err) };
        return unsafe { Bun__errno__errnoToUv(node_errno) };
    }

    let utf8_ptr: ([*]const u8!)? = null;
    let utf8_len: usize = 0;
    const cwd_buf = Wtf8BufGuard{
        raw: unsafe { Bun__strings__wtf16ToWtf8(wbuf.ptr.?, wlen, &utf8_ptr, &utf8_len) },
        ptr: utf8_ptr,
        len: utf8_len,
    };
    const cwd = cwd_buf.asSlice();

    // A drive root keeps its separator, since `C:` is a drive-relative path.
    let effective_len = cwd.len;
    if (effective_len > 0 && cwd[effective_len - 1] == '\\') {
        const is_drive_root = effective_len >= 2 && cwd[effective_len - 2] == ':';
        if (!is_drive_root) {
            effective_len -= 1;
        }
    }

    if (effective_len >= capacity) {
        unsafe {
            size_ptr.* = effective_len + 1;
        }
        return -UV_E_NOBUFS;
    }

    unsafe {
        size_ptr.* = effective_len;
        let dst = buffer.?;
        let i: usize = 0;
        while (i < effective_len) : (i += 1) {
            dst[i] = cwd[i];
        }
        dst[effective_len] = 0;
    }
    return 0;
}

pub export fn uv_os_getpid(): c_int {
    const pid = unsafe { Bun__win32__getCurrentProcessId() };
    return @bitCast(pid);
}

pub export fn uv_os_getppid(): c_int {
    let ppid: u32 = 0;
    const ok = unsafe { Bun__win32__parentProcessId(&ppid) };
    if (!ok) {
        return -1;
    }
    return @bitCast(ppid);
}

/// Same clock as `uv_now`.
pub export fn uv_hrtime(): u64 {
    return unsafe { Bun__Timespec__nowRealTimeNs() };
}

/// An addon links its own C runtime, whose fd table is not the one that JS uses.
pub export fn uv_get_osfhandle(fd: c_int): HANDLE {
    return unsafe { Bun__Fd__fromCrtNative(fd) };
}

/// The returned fd owns `handle`. Returns -1 on failure.
pub export fn uv_open_osfhandle(handle: HANDLE): c_int {
    return unsafe { Bun__win32__openOsfhandle(handle) };
}

pub export fn uv_translate_sys_error(code: c_int): c_int {
    return unsafe { Bun__errno__uvTranslateSysError(code) };
}
