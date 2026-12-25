// Source: bun-v1.5.0 src/sys/windows/registry.rs | Eco: decouple
//! Read access to values under `HKEY_LOCAL_MACHINE`.

import wtf16 from "../windows_format/wtf16.cp";

pub type DWORD = u32;
pub type HANDLE = *!?;
pub type LPCWSTR = ([*:0]const u16!)?;
pub type LSTATUS = i32;

@c {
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

const KEY_QUERY_VALUE: DWORD = 0x01;
const RRF_RT_REG_SZ: DWORD = 0x02;
const RRF_RT_DWORD: DWORD = 0x18;

fn hkeyLocalMachine(): HANDLE {
    // 0xFFFF_FFFF_8000_0002 == -0x7FFF_FFFE as isize
    return unsafe { @ptrFromInt(@as(usize, @bitCast(@as(isize, -0x7FFF_FFFE)))) };
}

let empty_u16: [0]u16 = undefined;

/// Owned UTF-16 buffer with deterministic `~init()` RAII release.
pub struct OwnedWide {
    ptr: ([*]u16!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedWide {
        return OwnedWide{};
    }

    static fn fromSlice(units: []const u16): OwnedWide {
        let out = OwnedWide.init();
        if (units.len > 0) {
            out.reserve(units.len);
            @memcpy(out.sliceMut()[0..units.len], units);
            out.len_val = units.len;
        }
        return move out;
    }

    fn len(): usize {
        return _.len_val;
    }

    fn slice(): []const u16 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return empty_u16[0..0];
    }

    fn sliceMut(*_): []u16 {
        if (p := _.ptr) return unsafe { p[0.._.cap_val] };
        return empty_u16[0..0];
    }

    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap = if (_.cap_val == 0) @as(usize, 64) else _.cap_val * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const buf = unsafe { std.heap.c_allocator.alloc(u16, new_cap) catch @panic("OOM") };
        if (p := _.ptr) {
            if (_.len_val > 0) {
                @memcpy(buf[0.._.len_val], unsafe { p[0.._.len_val] });
            }
            if (_.cap_val > 0) {
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
    }

    fn push(*_, unit: u16) {
        _.reserve(1);
        if (_.ptr != null) {
            let p = _.ptr.?;
            unsafe { p[_.len_val] = unit; }
            _.len_val += 1;
        }
    }

    fn pop(*_): u16? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }

    fn extendSlice(*_, units: []const u16) {
        if (units.len == 0) return;
        _.reserve(units.len);
        if (p := _.ptr) {
            @memcpy(unsafe { p[_.len_val.._.len_val + units.len] }, units);
            _.len_val += units.len;
        }
    }

    fn extendAscii(*_, text: []const u8) {
        if (text.len == 0) return;
        _.reserve(text.len);
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < text.len) : (i += 1) {
                unsafe { p[_.len_val + i] = text[i]; }
            }
            _.len_val += text.len;
        }
    }

    fn asNullTerminatedPtr(): ([*:0]const u16!)? {
        if (p := _.ptr) {
            if (_.len_val > 0 && unsafe { p[_.len_val - 1] } == 0) {
                return unsafe { @ptrCast(p) };
            }
        }
        return null;
    }

    ~init() {
        if (p := _.ptr) {
            if (_.cap_val > 0) {
                unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }
}

/// RAII handle to an open `HKEY_LOCAL_MACHINE` registry subkey.
pub struct Key {
    handle: HANDLE = null,

    static fn open(path: [*:0]const u16!): Key? {
        let key: HANDLE = null;
        // SAFETY: `path` is NUL-terminated, and `key` is a valid out-param.
        const status = unsafe {
            RegOpenKeyExW(
                hkeyLocalMachine(),
                path,
                0,
                KEY_QUERY_VALUE,
                &key,
            )
        };
        if (status == 0 && key != null) {
            return Key{ handle: key };
        }
        return null;
    }

    fn queryDword(name: [*:0]const u16!): u32? {
        let value: u32 = 0;
        let size: DWORD = @sizeOf(u32);
        // SAFETY: the key is open, `name` is NUL-terminated, and `value` is writable for `size` bytes.
        const status = unsafe {
            RegGetValueW(
                _.handle,
                null,
                name,
                RRF_RT_DWORD,
                null,
                @ptrCast(&value),
                &size,
            )
        };
        if (status == 0) return value;
        return null;
    }

    /// Expands a `REG_EXPAND_SZ`.
    fn queryWideString(name: [*:0]const u16!): OwnedWide? {
        let buf: [260]u16 = [0; 260];
        let size: DWORD = @sizeOf([260]u16);
        const status = unsafe {
            RegGetValueW(
                _.handle,
                null,
                name,
                RRF_RT_REG_SZ,
                null,
                @ptrCast(&buf[0]),
                &size,
            )
        };
        if (status != 0) return null;
        let len: usize = 0;
        while (len < buf.len && buf[len] != 0) : (len += 1) {}
        return OwnedWide.fromSlice(buf[0..len]);
    }

    /// WTF-8.
    fn queryString(name: [*:0]const u16!): wtf16.OwnedBytes? {
        const value = _.queryWideString(name) ?? return null;
        return wtf16.decodeUntilNul(value.slice());
    }

    ~init() {
        if (_.handle != null) {
            // SAFETY: the handle is from `RegOpenKeyExW` and is closed only here.
            * = unsafe { RegCloseKey(_.handle) };
            _.handle = null;
        }
    }
}
