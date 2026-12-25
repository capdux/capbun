// Source: bun-v1.5.0 src/sys/windows/system.rs | Eco: decouple
//! System memory, uptime and OS version.

import product_name from "../windows_format/product_name.cp";
import wtf16 from "../windows_format/wtf16.cp";

pub type BOOL = i32;
pub type DWORD = u32;
pub type NTSTATUS = i32;
pub type LSTATUS = i32;
pub type HANDLE = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;

pub const FALSE: BOOL = 0;
const KEY_QUERY_VALUE: DWORD = 0x01;
const RRF_RT_REG_SZ: DWORD = 0x02;

const REG_PATH_CURRENT_VERSION = comptime std.unicode.utf8ToUtf16LeStringLiteral(
    "SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion",
);
const REG_VALUE_PRODUCT_NAME = comptime std.unicode.utf8ToUtf16LeStringLiteral("ProductName");

@c struct MEMORYSTATUSEX {
    dwLength: DWORD = 0,
    dwMemoryLoad: DWORD = 0,
    ullTotalPhys: u64 = 0,
    ullAvailPhys: u64 = 0,
    ullTotalPageFile: u64 = 0,
    ullAvailPageFile: u64 = 0,
    ullTotalVirtual: u64 = 0,
    ullAvailVirtual: u64 = 0,
    ullAvailExtendedVirtual: u64 = 0,
}

@assertLayout(MEMORYSTATUSEX, 64);

@c pub struct OSVERSIONINFOW {
    dwOSVersionInfoSize: DWORD = 0,
    dwMajorVersion: DWORD = 0,
    dwMinorVersion: DWORD = 0,
    dwBuildNumber: DWORD = 0,
    dwPlatformId: DWORD = 0,
    szCSDVersion: [128]u16 = std.mem.zeroes([128]u16),

    /// For example `Windows 11 Pro`, in WTF-8. A missing registry value counts as empty.
    fn productName(): product_name.OwnedString {
        let reg_name: wtf16.OwnedBytes? = null;
        const key_opt = RegKey.open(REG_PATH_CURRENT_VERSION.ptr);
        if (key := key_opt) {
            reg_name = key.queryString(REG_VALUE_PRODUCT_NAME.ptr);
        }
        const name_slice = if (owned := reg_name) owned.slice() else "";
        let csd: [128]u16 = _.szCSDVersion;
        const service_pack = wtf16.decodeUntilNul(csd[0..]);
        return product_name.format(
            name_slice,
            _.dwMajorVersion,
            _.dwBuildNumber,
            service_pack.slice(),
        );
    }
}

@assertLayout(OSVERSIONINFOW, 276);

@c {
    fn GlobalMemoryStatusEx(lpBuffer: *MEMORYSTATUSEX!): BOOL;
    fn GetTickCount64(): u64;
    fn RtlGetVersion(lpVersionInformation: *OSVERSIONINFOW!): NTSTATUS;
    fn RegOpenKeyExW(
        hKey: HANDLE,
        lpSubKey: LPCWSTR,
        ulOptions: DWORD,
        samDesired: DWORD,
        phkResult: *HANDLE!,
    ): LSTATUS;
    fn RegGetValueW(
        hkey: HANDLE,
        lpSubKey: LPCWSTR,
        lpValue: LPCWSTR,
        dwFlags: DWORD,
        pdwType: (*DWORD!)?,
        pvData: *!?,
        pcbData: *DWORD!,
    ): LSTATUS;
    fn RegCloseKey(hKey: HANDLE): LSTATUS;
}

fn hkeyLocalMachine(): HANDLE {
    const addr: usize = if (@sizeOf(usize) == 8)
        ((@as(usize, 0xFFFF_FFFF) << 32) | @as(usize, 0x8000_0002))
    else
        0x8000_0002;
    return unsafe { @ptrFromInt(addr) };
}

/// RAII handle to an open `HKEY_LOCAL_MACHINE` subkey, closed deterministically via `~init()`.
struct RegKey {
    handle: HANDLE = null,

    static fn open(path: [*:0]const u16!): RegKey? {
        let key: HANDLE = null;
        const status = unsafe {
            RegOpenKeyExW(hkeyLocalMachine(), path, 0, KEY_QUERY_VALUE, &key)
        };
        if (status != 0) return null;
        return RegKey{ handle: key };
    }

    fn queryString(name: [*:0]const u16!): wtf16.OwnedBytes? {
        let wide: [260]u16 = std.mem.zeroes([260]u16);
        let size: DWORD = @sizeOf([260]u16);
        const status = unsafe {
            RegGetValueW(_.handle, null, name, RRF_RT_REG_SZ, null, @ptrCast(&wide[0]), &size)
        };
        if (status != 0) return null;
        return wtf16.decodeUntilNul(wide[0..]);
    }

    ~init() {
        if (_.handle != null) {
            unsafe { * = RegCloseKey(_.handle); }
            _.handle = null;
        }
    }
}

/// In bytes.
pub struct PhysicalMemory {
    total: u64,
    available: u64,
}

pub fn physicalMemory(): PhysicalMemory? {
    let status = MEMORYSTATUSEX{ dwLength: @sizeOf(MEMORYSTATUSEX) };
    if (unsafe { GlobalMemoryStatusEx(&status) } == FALSE) {
        return null;
    }
    return PhysicalMemory{
        total: status.ullTotalPhys,
        available: status.ullAvailPhys,
    };
}

pub fn tickCount64(): u64 {
    return unsafe { GetTickCount64() };
}

pub fn version(): OSVERSIONINFOW {
    let info = OSVERSIONINFOW{ dwOSVersionInfoSize: @sizeOf(OSVERSIONINFOW) };
    // SAFETY: `dwOSVersionInfoSize` is the size of `info`. The call always returns `STATUS_SUCCESS`.
    unsafe { * = RtlGetVersion(&info); }
    return info;
}
