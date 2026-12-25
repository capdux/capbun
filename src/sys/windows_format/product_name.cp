// Source: bun-v1.5.0 src/sys/windows_format/product_name.rs | Eco: standalone

//! Formats the string returned by `os.version()` on Windows.
//! Pure byte formatting with no OS system calls.

import wtf16 from "./wtf16.cp";

pub const MIN_WINDOWS_11_BUILD: u32 = 22000;

/// Owned growable byte buffer with deterministic `~init()` RAII release.
pub struct OwnedString {
    ptr: ([*]u8)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedString { return OwnedString{}; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }

    fn ensureCap(*_, extra: usize) {
        const needed = _.len_val + extra;
        if (needed <= _.cap_val) return;
        const new_cap = @max(needed, if (_.cap_val == 0) 32 else _.cap_val * 2);
        const buf = unsafe { std.heap.c_allocator.alloc(u8, new_cap) catch @panic("OOM") };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
    }

    fn push(*_, b: u8) {
        _.ensureCap(1);
        if (p := _.ptr) {
            let mp = p;
            unsafe { mp[_.len_val] = b; }
            _.len_val += 1;
        }
    }

    fn appendSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        _.ensureCap(data.len);
        if (p := _.ptr) {
            unsafe { @memcpy(p[_.len_val.._.len_val + data.len], data); }
            _.len_val += data.len;
        }
    }

    fn setByte(*_, idx: usize, b: u8) {
        if (idx >= _.len_val) return;
        if (p := _.ptr) {
            let mp = p;
            unsafe { mp[idx] = b; }
        }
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

/// Formats registry `ProductName` (correcting "Windows 10" -> "Windows 11" for build >= 22000)
/// and appends `service_pack` separated by a single space when both are non-empty.
pub fn format(name_in: []const u8, major: u32, build: u32, service_pack: []const u8): OwnedString {
    let out = OwnedString.init();
    out.appendSlice(name_in);
    if (major == 10 && build >= MIN_WINDOWS_11_BUILD && std.mem.startsWith(u8, out.slice(), "Windows 10")) {
        out.setByte("Windows 1".len, '1');
    }
    if (!out.isEmpty() && service_pack.len > 0) {
        out.push(' ');
    }
    out.appendSlice(service_pack);
    return move out;
}
