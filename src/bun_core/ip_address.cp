// Source: bun-v1.5.0 src/bun_core/ip_address.rs | Eco: standalone
//! IP-address parsing and printing shared by URL/host handling and the DNS backends.

import bun from "bun";
const Environment = bun.Environment;

const AF_INET: c_int = 2;
const AF_INET6: c_int = if (Environment.isWindows) 23 else std.posix.AF.INET6;

@c {
    fn ares_inet_pton(af: c_int, src: [*:0]const u8, dst: *!): c_int;
    fn inet_aton(cp: [*:0]const u8, addr: *!): c_int;
}

fn pton(af: c_int, src: [:0]const u8, dst: []u8): bool {
    return unsafe { ares_inet_pton(af, src.ptr, dst.ptr) > 0 };
}

fn aton(src: [:0]const u8, dst: *[4]u8): bool {
    if (comptime Environment.isWindows) {
        return pton(AF_INET, src, dst);
    } else {
        return unsafe { inet_aton(src.ptr, dst) != 0 };
    }
}

fn containsAtonStopByte(input: []const u8): bool {
    for (b of input) {
        if (b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c || b == 0) {
            return true;
        }
    }
    return false;
}

fn parseStrictV6(input: []const u8): std.net.Address? {
    if (input.len == 0 || input.len > 45) return null;
    return std.net.Address.parseIp6(input, 0) catch null;
}

/// A dotted quad or an IPv6 address and nothing else, the same on every platform:
/// no `10`, `127.1`, `0x7f000001`, zero-padded octets or trailing `/bits`.
pub fn parseStrict(input: []const u8): std.net.Address? {
    if (input.len == 0 || input.len > 45) return null;
    if (v4 := std.net.Address.parseIp4(input, 0) catch null) {
        return v4;
    }
    return std.net.Address.parseIp6(input, 0) catch null;
}

/// Whether `input` is an IP literal: `net.isIP` without a `%zone`.
pub fn isIpAddress(input: []const u8): bool {
    return parseStrict(input) != null;
}

/// A strict IPv6 literal parse.
pub fn isIpv6Address(input: []const u8): bool {
    return parseStrictV6(input) != null;
}

/// libuv's `uv_inet_pton` for either family: `parseStrict`, or an IPv6 address up to the first `%`.
/// The text is treated as a C string so it stops at the first NUL byte.
pub fn parseUvInetPton(input: []const u8): std.net.Address? {
    if (ip := parseStrict(input)) return ip;
    let text = input;
    if (nul_idx := bun.strings.indexOfChar(input, 0)) {
        text = input[0..nul_idx];
        if (ip := parseStrict(text)) return ip;
    }
    if (pct := bun.strings.indexOfChar(text, '%')) {
        return parseStrictV6(text[0..pct]);
    }
    return null;
}

/// An IPv6 host with a zone id. Node.js's `net.isIP` accepts the zone only when
/// it is one or more of ASCII letters, digits, `-`, `.`, and `:`.
pub fn parseZonedIpv6Host(host: []const u8): std.net.Address? {
    const pct = bun.strings.indexOfChar(host, '%') ?? return null;
    const addr = parseStrictV6(host[0..pct]) ?? return null;
    const zone = host[pct + 1 ..];
    if (zone.len == 0) return null;
    for (b of zone) {
        const is_alnum = (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9');
        if (!is_alnum && b != '-' && b != '.' && b != ':') {
            return null;
        }
    }
    return addr;
}

/// Whether Node.js's `net.isIP` accepts `host`: `isIpAddress` or `parseZonedIpv6Host`.
pub fn isIpHost(host: []const u8): bool {
    return isIpAddress(host) || parseZonedIpv6Host(host) != null;
}

/// Parses what the platform resolver treats as a numeric host: dotted-quad, IPv6
/// (an optional `%zone` is stripped, not validated), and POSIX `inet_aton` shorthand.
pub fn toIpAddress(input: []const u8): std.net.Address? {
    const head = bun.strings.indexOfChar(input, '%') ?? input.len;
    if (v6 := parseStrictV6(input[0..head])) {
        return v6;
    }
    if (comptime Environment.isWindows) {
        return parseStrict(input);
    }
    let buf: [512]u8 = undefined;
    if (input.len == 0 || input.len >= buf.len) return null;
    if (containsAtonStopByte(input)) return null;
    @memcpy(buf[0..input.len], input);
    buf[input.len] = 0;
    let v4: [4]u8 = undefined;
    if (aton(unsafe { buf[0..input.len :0] }, &v4)) {
        return std.net.Address.initIp4(v4, 0);
    }
    return null;
}

/// Strips brackets around an IPv6 literal: `[::1]` -> `::1` (a `%zone` stays).
/// Anything else in brackets, such as `[example.com]`, passes through verbatim.
pub fn stripIpv6Brackets(host: []const u8): []const u8 {
    if (host.len >= 2 && host[0] == '[' && host[host.len - 1] == ']') {
        const inner = host[1 .. host.len - 1];
        if (ip := toIpAddress(inner)) {
            if (ip.any.family == std.posix.AF.INET6) {
                return inner;
            }
        }
    }
    return host;
}

/// An address formatted as BIND's and libuv's `inet_ntop` print it
/// (including `::1.2.3.4` and `::ffff:1.2.3.4` IPv4-embedded IPv6 forms).
pub struct IpText {
    pub const MAX_LEN: usize = 39;

    bytes: [39]u8 = @splat(0);
    len: u8 = 0;

    static fn fromV4(octets: [4]u8): IpText {
        let text = IpText{};
        text.pushV4(octets);
        return text;
    }

    static fn fromV6(raw: [16]u8): IpText {
        let text = IpText{};
        text.pushV6(raw);
        return text;
    }

    static fn fromAddress(addr: std.net.Address): IpText {
        if (addr.any.family == std.posix.AF.INET) {
            const octets: [4]u8 = @bitCast(addr.in.sa.addr);
            return IpText.fromV4(octets);
        }
        return IpText.fromV6(addr.in6.sa.addr);
    }

    fn slice(): []const u8 {
        return _.bytes[0..usize(_.len)];
    }

    fn format(writer: *std.Io.Writer): ! {
        writer.writeAll(_.slice())?;
    }

    fn push(*_, byte: u8) {
        _.bytes[usize(_.len)] = byte;
        _.len += 1;
    }

    fn pushV4(*_, octets: [4]u8) {
        let i: usize = 0;
        while (i < 4) : (i += 1) {
            const octet = octets[i];
            if (i != 0) _.push('.');
            if (octet >= 100) _.push('0' + octet / 100);
            if (octet >= 10) _.push('0' + (octet / 10) % 10);
            _.push('0' + octet % 10);
        }
    }

    fn pushV6(*_, raw: [16]u8) {
        let segments: [8]u16 = @splat(0);
        let idx: usize = 0;
        while (idx < 8) : (idx += 1) {
            segments[idx] = (@as(u16, raw[idx * 2]) << 8) | @as(u16, raw[idx * 2 + 1]);
        }

        let best_start: usize = 0;
        let best_end: usize = 0;
        let run_start: usize = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            if (segments[i] != 0) {
                run_start = i + 1;
            } else {
                const cur_len = i + 1 - run_start;
                const best_len = best_end - best_start;
                const min_len: usize = if (best_len > 1) best_len else 1;
                if (cur_len > min_len) {
                    best_start = run_start;
                    best_end = i + 1;
                }
            }
        }

        const ends_in_v4 = (best_start == 0 && best_end == 6) ||
            (best_start == 0 && best_end == 5 && segments[5] == 0xffff);
        const hex = "0123456789abcdef";

        i = 0;
        while (i < 8) : (i += 1) {
            if (i >= best_start && i < best_end) {
                if (i == best_start) _.push(':');
                continue;
            }
            if (i != 0) _.push(':');
            if (i == 6 && ends_in_v4) {
                const v4: [4]u8 = [raw[12], raw[13], raw[14], raw[15]];
                _.pushV4(v4);
                return;
            }
            const seg = segments[i];
            let shift: u4 = 12;
            let started = false;
            while (true) {
                const nibble = usize((seg >> shift) & 0x0f);
                if (nibble != 0 || started || shift == 0) {
                    _.push(hex[nibble]);
                    started = true;
                }
                if (shift == 0) break;
                shift -= 4;
            }
        }
        if (best_end == 8) {
            _.push(':');
        }
    }
}
