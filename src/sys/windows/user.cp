// Source: bun-v1.5.0 src/sys/windows/user.rs | Eco: decouple
//! The user account of the current process.

import wtf16 from "../windows_format/wtf16.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type HANDLE = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;

pub const ERROR_SUCCESS: DWORD = 0;
pub const ERROR_FILE_NOT_FOUND: DWORD = 2;
pub const ERROR_PATH_NOT_FOUND: DWORD = 3;
pub const ERROR_ACCESS_DENIED: DWORD = 5;
pub const ERROR_NOT_ENOUGH_MEMORY: DWORD = 8;
pub const ERROR_INVALID_PARAMETER: DWORD = 87;
pub const ERROR_INSUFFICIENT_BUFFER: DWORD = 122;
pub const ERROR_ENVVAR_NOT_FOUND: DWORD = 203;

const MIN_HOME_WTF8_LEN: usize = 3; // "C:\\".len
const W_PATH_BUF_CAP: usize = 32768;

@c {
    fn GetUserProfileDirectoryW(hToken: HANDLE, lpProfileDir: ([*]u16!)?, lpcchSize: *DWORD!): BOOL;
    fn GetEnvironmentVariableW(lpName: LPCWSTR, lpBuffer: ([*]u16!)?, nSize: DWORD): DWORD;
    fn GetLastError(): DWORD;
}

pub enum NodeErrno: u16 {
    ok = 0,
    enoent = 2,
    enomem = 12,
    eacces = 13,
    einval = 22,
    eunknown = 1,
}

pub struct Win32Error {
    code: DWORD = 0,

    static fn get(): Win32Error {
        return Win32Error{ code: unsafe { GetLastError() } };
    }

    fn isOk(): bool {
        return _.code == ERROR_SUCCESS;
    }

    fn toNodeErrno(): NodeErrno {
        if (_.code == ERROR_SUCCESS) return .ok;
        if (_.code == ERROR_FILE_NOT_FOUND || _.code == ERROR_PATH_NOT_FOUND || _.code == ERROR_ENVVAR_NOT_FOUND) return .enoent;
        if (_.code == ERROR_ACCESS_DENIED) return .eacces;
        if (_.code == ERROR_NOT_ENOUGH_MEMORY) return .enomem;
        if (_.code == ERROR_INVALID_PARAMETER || _.code == ERROR_INSUFFICIENT_BUFFER) return .einval;
        return .eunknown;
    }
}

let empty_u16: [0]u16 = undefined;

/// Owned UTF-16 buffer with deterministic `~init()` RAII release.
pub struct OwnedWide {
    ptr: ([*]u16!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedWide { return OwnedWide{}; }

    fn len(): usize { return _.len_val; }

    fn slice(): []const u16 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_u16[0..0];
    }

    fn sliceMut(*_): []u16 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_u16[0..0];
    }

    fn allocExact(*_, n: usize) {
        if (_.cap_val > 0) {
            if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
        if (n == 0) return;
        const buf = unsafe { std.heap.c_allocator.alloc(u16, n) catch @panic("OOM") };
        _.ptr = buf.ptr;
        _.len_val = n;
        _.cap_val = n;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) _.len_val = new_len;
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

pub struct ProfileDirResult {
    path: OwnedWide = OwnedWide.init(),
    err: Win32Error = Win32Error{},

    fn isOk(): bool { return _.err.isOk(); }
}

pub struct HomeDirResult {
    path: OwnedWide = OwnedWide.init(),
    errno: NodeErrno = .ok,

    fn isOk(): bool { return _.errno == .ok; }
}

/// The pseudo-handle that `GetCurrentProcessToken()` returns (`-4isize`).
fn currentProcessToken(): HANDLE {
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -4)))) };
}

fn check(rc: BOOL): Win32Error? {
    if (rc == 0) return Win32Error.get();
    return null;
}

fn getenvWAllowEmpty(name: [*:0]const u16!): OwnedWide? {
    let cap: usize = 256;
    while (true) {
        let buf = OwnedWide.init();
        buf.allocExact(cap);
        const written: usize = @intCast(unsafe { GetEnvironmentVariableW(name, buf.ptr, @intCast(cap)) });
        if (written == 0) {
            const err = Win32Error.get();
            if (err.code == ERROR_ENVVAR_NOT_FOUND) return null;
            if (err.code == ERROR_SUCCESS) {
                buf.truncate(0);
                return move buf;
            }
            return null;
        } else if (written < cap) {
            buf.truncate(written);
            return move buf;
        } else {
            cap = written;
        }
    }
}

/// Queries `GetUserProfileDirectoryW` for the current process token.
pub fn profileDirectory(): ProfileDirResult {
    let buf = OwnedWide.init();
    buf.allocExact(W_PATH_BUF_CAP);
    let len: DWORD = @intCast(buf.len());
    let slice = buf.sliceMut();
    slice[0] = 0;
    // SAFETY: `buf` is writable for `len` code units.
    const rc = unsafe { GetUserProfileDirectoryW(currentProcessToken(), buf.ptr, &len) };
    if (err := check(rc)) {
        return ProfileDirResult{ err: err };
    }
    let nul_idx: usize = 0;
    const ro = buf.slice();
    while (nul_idx < ro.len && ro[nul_idx] != 0) : (nul_idx += 1) {}
    buf.truncate(nul_idx);
    return ProfileDirResult{ path: move buf };
}

const USERPROFILE_W: [12]u16 = ['U', 'S', 'E', 'R', 'P', 'R', 'O', 'F', 'I', 'L', 'E', 0];

/// The current value of `USERPROFILE`, or the profile directory if it is not set.
pub fn homeDirectory(): HomeDirResult {
    const name_ptr: [*:0]const u16! = unsafe { @ptrCast(&USERPROFILE_W[0]) };
    const env_opt = getenvWAllowEmpty(name_ptr);
    if (env_opt == null) {
        let prof = profileDirectory();
        if (!prof.isOk()) {
            return HomeDirResult{ errno: prof.err.toNodeErrno() };
        }
        return HomeDirResult{ path: move prof.path };
    }
    let home = env_opt.?;
    const check_len = @min(home.len(), MIN_HOME_WTF8_LEN);
    if (wtf16.decodedLen(home.slice()[0..check_len]) < MIN_HOME_WTF8_LEN) {
        return HomeDirResult{ errno: .enoent };
    }
    return HomeDirResult{ path: move home };
}
