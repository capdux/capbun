// Source: bun-v1.5.0 src/sys/windows/startup.rs | Eco: decouple
//! Process-wide setup, run once on the main thread.

import builtin from "builtin";
import crt_descriptors from "../windows_format/crt_descriptors.cp";

pub type WORD = u16;
pub type DWORD = u32;
pub type BOOL = i32;
pub type HANDLE = *!?;
pub type PWSTR = ([*:0]u16!)?;

pub const HANDLE_FLAG_INHERIT: DWORD = 1;
pub const STD_INPUT_HANDLE: DWORD = 0xFFFF_FFF6;
pub const STD_OUTPUT_HANDLE: DWORD = 0xFFFF_FFF5;
pub const STD_ERROR_HANDLE: DWORD = 0xFFFF_FFF4;
pub const INVALID_HANDLE_VALUE_ADDR: usize = std.math.maxInt(usize);

const SEM_FAILCRITICALERRORS: u32 = 0x0001;
const SEM_NOGPFAULTERRORBOX: u32 = 0x0002;
const SEM_NOOPENFILEERRORBOX: u32 = 0x8000;
const CRT_ASSERT: i32 = 2;
const CRT_RPTHOOK_INSTALL: i32 = 0;

@c pub struct STARTUPINFOW {
    cb: DWORD = 0,
    lpReserved: PWSTR = null,
    lpDesktop: PWSTR = null,
    lpTitle: PWSTR = null,
    dwX: DWORD = 0,
    dwY: DWORD = 0,
    dwXSize: DWORD = 0,
    dwYSize: DWORD = 0,
    dwXCountChars: DWORD = 0,
    dwYCountChars: DWORD = 0,
    dwFillAttribute: DWORD = 0,
    dwFlags: DWORD = 0,
    wShowWindow: WORD = 0,
    cbReserved2: WORD = 0,
    lpReserved2: ([*]u8!)? = null,
    hStdInput: HANDLE = null,
    hStdOutput: HANDLE = null,
    hStdError: HANDLE = null,
}

pub const InvalidParameterHandler = *const fn (
    ([*:0]const u16!)?,
    ([*:0]const u16!)?,
    ([*:0]const u16!)?,
    u32,
    usize,
) callconv(.c) void;
pub type OptInvalidParameterHandler = InvalidParameterHandler?;

pub const ReportHook = *const fn (i32, ([*:0]const u8!)?, *i32!) callconv(.c) i32;

@c {
    fn SetErrorMode(uMode: u32): u32;
    fn GetStdHandle(nStdHandle: DWORD): HANDLE;
    fn SetHandleInformation(hObject: HANDLE, dwMask: DWORD, dwFlags: DWORD): BOOL;
    fn GetStartupInfoW(lpStartupInfo: *STARTUPINFOW!);
    fn _set_invalid_parameter_handler(handler: InvalidParameterHandler): OptInvalidParameterHandler;
    fn _CrtSetReportHook2(mode: i32, hook: ReportHook): i32;
}

fn onInvalidParameter(
    expression: ([*:0]const u16!)?,
    function: ([*:0]const u16!)?,
    file: ([*:0]const u16!)?,
    line: u32,
    reserved: usize,
) callconv(.c) {
    * = expression;
    * = function;
    * = file;
    * = line;
    * = reserved;
}

fn onCrtReport(
    report_type: i32,
    message: ([*:0]const u8!)?,
    return_value: *i32!,
) callconv(.c): i32 {
    if (report_type != CRT_ASSERT) return 0;
    if (msg_ptr := message) {
        const msg = unsafe { std.mem.span(msg_ptr) };
        if (std.mem.indexOf(u8, msg, "\\lowio\\") != null) {
            // 0 continues execution after the assertion.
            unsafe { return_value.* = 0; }
            return 1;
        }
    }
    return 0;
}

/// Disables system error dialogs, and makes a CRT call on an invalid fd fail instead of terminating the process.
pub fn configureErrorHandling() {
    unsafe {
        * = SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
        * = _set_invalid_parameter_handler(onInvalidParameter);
    }
    if (comptime builtin.mode == .Debug) {
        unsafe { * = _CrtSetReportHook2(CRT_RPTHOOK_INSTALL, onCrtReport); }
    }
}

/// `lpReserved2`, in which a parent describes its file descriptors to the C runtime of its child.
pub fn inheritedDescriptors(): []const u8 {
    let info = STARTUPINFOW{};
    unsafe { GetStartupInfoW(&info); }
    if (p := info.lpReserved2) {
        return unsafe { p[0..@as(usize, info.cbReserved2)] };
    }
    return "";
}

fn isValidHandle(h: HANDLE): bool {
    if (p := h) {
        return unsafe { @intFromPtr(p) } != INVALID_HANDLE_VALUE_ADDR;
    }
    return false;
}

/// Also covers the inherited CRT descriptors above 2.
pub fn disableStdioInheritance() {
    const std_handles: [3]DWORD = [STD_INPUT_HANDLE, STD_OUTPUT_HANDLE, STD_ERROR_HANDLE];
    for (std_id of std_handles) {
        const h = unsafe { GetStdHandle(std_id) };
        if (isValidHandle(h)) {
            unsafe { * = SetHandleInformation(h, HANDLE_FLAG_INHERIT, 0); }
        }
    }

    let it = crt_descriptors.handles(inheritedDescriptors());
    while (raw_handle := it.next()) {
        if (raw_handle != 0 && raw_handle != INVALID_HANDLE_VALUE_ADDR) {
            const h: HANDLE = unsafe { @ptrFromInt(raw_handle) };
            unsafe { * = SetHandleInformation(h, HANDLE_FLAG_INHERIT, 0); }
        }
    }
}
