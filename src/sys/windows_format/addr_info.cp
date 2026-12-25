// Source: bun-v1.5.0 src/sys/windows_format/addr_info.rs | Eco: standalone
//! Arguments and results of `GetAddrInfoW`.

import builtin from "builtin";

/// IPv4 address family (`AF_INET` on Windows).
pub const AF_INET: u16 = 2;

/// IPv6 address family (`AF_INET6` on Windows).
pub const AF_INET6: u16 = 23;

/// Byte length of a Windows `sockaddr_in` structure.
pub const SOCKADDR_IN_LEN: usize = 16;

/// Byte length of a Windows `sockaddr_in6` structure.
pub const SOCKADDR_IN6_LEN: usize = 28;

/// Encodes `text` as a NUL-terminated UTF-16 host name into `buf`.
///
/// Returns `null` unless `text` is non-empty, contains only non-NUL ASCII bytes
/// (`0x01..=0x7F`), and fits in `buf` including the trailing NUL unit.
/// (In WTF-16 encoding, any non-ASCII UTF-8 character consumes more UTF-8 bytes
/// than UTF-16 code units, and NUL is rejected as malformed.)
pub fn encodeName(text: []const u8, buf: []u16): ([:0]const u16)? {
    if (text.len == 0) {
        return null;
    }
    if (buf.len <= text.len) {
        return null;
    }
    let i: usize = 0;
    while (i < text.len) : (i += 1) {
        const byte = text[i];
        if (byte == 0 || byte >= 0x80) {
            return null;
        }
        buf[i] = byte;
    }
    buf[text.len] = 0;
    return buf[0..text.len :0];
}

/// Extracts the `sockaddr_in` or `sockaddr_in6` prefix at the start of `address`.
///
/// Returns `null` if `address` is shorter than 2 bytes, has an unsupported address
/// family, or is shorter than the required `sockaddr` length for that family.
pub fn extractIpSockaddr(address: []const u8): ([]const u8)? {
    if (address.len < 2) {
        return null;
    }
    const family = std.mem.readInt(u16, address[0..2], builtin.cpu.arch.endian());
    return switch (family) {
        AF_INET => if (address.len >= SOCKADDR_IN_LEN) address[0..SOCKADDR_IN_LEN] else null,
        AF_INET6 => if (address.len >= SOCKADDR_IN6_LEN) address[0..SOCKADDR_IN6_LEN] else null,
        else => null,
    };
}
