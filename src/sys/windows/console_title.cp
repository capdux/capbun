// Source: bun-v1.5.0 src/sys/windows/console_title.rs | Eco: decouple
//! The console title. Both calls fail if the process has no console.

import wtf16 from "../windows_format/wtf16.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type LPCWSTR = ([*:0]const u16!)?;

pub const ERROR_SUCCESS: DWORD = 0;
pub const ERROR_INVALID_PARAMETER: DWORD = 87;

pub const MAX_READ_WTF8_LEN: usize = 1023;
pub const MAX_WRITE_UTF16_LEN: usize = 8191;

@c {
    fn GetConsoleTitleW(lpConsoleTitle: ([*]u16!)?, nSize: DWORD): DWORD;
    fn SetConsoleTitleW(lpConsoleTitle: LPCWSTR): BOOL;
    fn GetLastError(): DWORD;
    fn SetLastError(dwErrCode: DWORD);
}

pub struct Win32Error {
    code: DWORD = 0,

    static fn get(): Win32Error {
        return Win32Error{ code: unsafe { GetLastError() } };
    }

    fn isOk(): bool {
        return _.code == ERROR_SUCCESS;
    }
}

let empty_u16: [0]u16 = undefined;

/// Owned UTF-16 scratch buffer with deterministic `~init()` RAII release.
struct WideScratch {
    ptr: ([*]u16!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn allocZeroed(n: usize): WideScratch {
        if (n == 0) return WideScratch{};
        const buf = unsafe { std.heap.c_allocator.alloc(u16, n) catch @panic("OOM") };
        @memset(buf, 0);
        return WideScratch{ ptr: buf.ptr, len_val: n, cap_val: n };
    }

    fn sliceMut(*_): []u16 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_u16[0..0];
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

pub struct TitleGetResult {
    title: wtf16.OwnedBytes = wtf16.OwnedBytes.init(),
    has_title: bool = false,
    err: Win32Error = Win32Error{},

    fn isOk(): bool { return _.err.isOk(); }
}

fn check(rc: BOOL): Win32Error? {
    if (rc == 0) return Win32Error.get();
    return null;
}

fn sliceToNul(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len && bytes[i] != 0) : (i += 1) {}
    return bytes[0..i];
}

/// WTF-8. `has_title == false` (with `isOk()`) if the title is longer than `MAX_READ_WTF8_LEN`.
pub fn get(): TitleGetResult {
    let buf: [MAX_READ_WTF8_LEN + 1]u16 = std.mem.zeroes([MAX_READ_WTF8_LEN + 1]u16);
    unsafe { SetLastError(0); }
    // SAFETY: `buf` is writable for the length passed.
    const len: usize = @intCast(unsafe { GetConsoleTitleW(&buf[0], @intCast(buf.len)) });
    const err = Win32Error.get();
    if (len == 0 && err.code != ERROR_SUCCESS) {
        return TitleGetResult{ err: err };
    }
    if (len >= buf.len) {
        return TitleGetResult{ has_title: false };
    }
    let title = wtf16.decodeUntilNul(buf[0..len]);
    if (title.len() <= MAX_READ_WTF8_LEN) {
        return TitleGetResult{ title: move title, has_title: true };
    }
    return TitleGetResult{ has_title: false };
}

/// Truncates `title` at the first NUL and to `MAX_WRITE_UTF16_LEN`.
pub fn set(title: []const u8): Win32Error? {
    const trimmed = sliceToNul(title);
    let buf = WideScratch.allocZeroed(trimmed.len + 1);
    const enc = wtf16.encode(trimmed, buf.sliceMut());
    if (enc.err != null) {
        return Win32Error{ code: ERROR_INVALID_PARAMETER };
    }
    const len = @min(enc.len, MAX_WRITE_UTF16_LEN);
    let slice = buf.sliceMut();
    slice[len] = 0;
    // SAFETY: `buf` is NUL-terminated at `len`.
    const c_ptr: LPCWSTR = if (p := buf.ptr) unsafe { @ptrCast(p) } else null;
    return check(unsafe { SetConsoleTitleW(c_ptr) });
}
