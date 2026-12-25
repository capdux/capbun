// Source: bun-v1.5.0 src/dns/client/tests/client/wire.rs | Eco: standalone
//! Messages as a server writes them.

import system from "../../system.cp";
pub const ByteBuf = system.ByteBuf; pub const IpAddr = system.IpAddr;

pub const A: u16 = 1; pub const NS: u16 = 2; pub const CNAME: u16 = 5; pub const SOA: u16 = 6;
pub const PTR: u16 = 12; pub const HINFO: u16 = 13; pub const MX: u16 = 15; pub const TXT: u16 = 16;
pub const AAAA: u16 = 28; pub const SRV: u16 = 33; pub const NAPTR: u16 = 35;
pub const OPT: u16 = 41; pub const TLSA: u16 = 52; pub const CAA: u16 = 257;

pub const IN: u16 = 1; pub const CHAOS: u16 = 3;
pub const FORMERR: u16 = 1; pub const SERVFAIL: u16 = 2; pub const NXDOMAIN: u16 = 3;
pub const NOTIMP: u16 = 4; pub const REFUSED: u16 = 5;
pub const TRUNCATED: u16 = 0x0200;
const RESPONSE: u16 = 0x8180;

/// A pointer to the name in the question.
pub const ASKED: [2]u8 = [0xc0, 12];

pub fn encodeString(text: []const u8): ByteBuf {
    let out = ByteBuf.init(); out.push(@intCast(text.len)); out.extendFromSlice(text);
    return move out;
}

pub fn labels(parts: []const []const u8): ByteBuf {
    let out = ByteBuf.init();
    for (part of parts) { out.push(@intCast(part.len)); out.extendFromSlice(part); }
    out.push(0);
    return move out;
}

pub fn name(text: []const u8): ByteBuf {
    let out = ByteBuf.init();
    let it = std.mem.tokenizeScalar(u8, text, '.');
    while (part := it.next()) { out.push(@intCast(part.len)); out.extendFromSlice(part); }
    out.push(0);
    return move out;
}

pub fn numbers(nums: []const u16): ByteBuf {
    let out = ByteBuf.init();
    for (n of nums) { let be: [2]u8 = undefined; std.mem.writeInt(u16, &be, n, .big); out.extendFromSlice(be[0..]); }
    return move out;
}

pub fn frame(message: []const u8): ByteBuf {
    let out = ByteBuf.init();
    const arr: [1]u16 = [@intCast(message.len)];
    out.extendFromSlice(numbers(arr[0..]).asSlice()); out.extendFromSlice(message);
    return move out;
}

pub fn resource(owner: []const u8, kind: u16, qclass: u16, ttl: u32, data: []const u8): ByteBuf {
    let out = ByteBuf.init();
    const fixed_arr: [2]u16 = [kind, qclass]; const len_arr: [1]u16 = [@intCast(data.len)];
    let ttl_be: [4]u8 = undefined; std.mem.writeInt(u32, &ttl_be, ttl, .big);
    out.extendFromSlice(owner); out.extendFromSlice(numbers(fixed_arr[0..]).asSlice());
    out.extendFromSlice(ttl_be[0..]); out.extendFromSlice(numbers(len_arr[0..]).asSlice());
    out.extendFromSlice(data);
    return move out;
}

pub fn record(kind: u16, ttl: u32, data: []const u8): ByteBuf { return resource(ASKED[0..], kind, IN, ttl, data); }

pub fn address(ip: []const u8, ttl: u32): ByteBuf {
    if (v4 := std.net.Ip4Address.parse(ip, 0) catch null) {
        const octets = @as([4]u8, @bitCast(v4.sa.addr));
        return record(A, ttl, octets[0..]);
    }
    const v6 = std.net.Ip6Address.parse(ip, 0) catch @panic("invalid ip literal");
    return record(AAAA, ttl, v6.sa.addr[0..]);
}

pub fn soa(ttl: u32, minimum: u32): ByteBuf {
    let data = ByteBuf.init();
    data.extendFromSlice(name("ns.test").asSlice()); data.extendFromSlice(name("root.test").asSlice());
    const times: [5]u32 = [1, 2, 3, 4, minimum];
    for (t of times) { let be: [4]u8 = undefined; std.mem.writeInt(u32, &be, t, .big); data.extendFromSlice(be[0..]); }
    return record(SOA, ttl, data.asSlice());
}

/// `sections` are the answers, the authorities and the rest.
pub fn reply(query: []const u8, flags: u16, answers: []const ByteBuf, authorities: []const ByteBuf, rest: []const ByteBuf): ByteBuf {
    const hdr: [5]u16 = [RESPONSE | flags, 1, @intCast(answers.len), @intCast(authorities.len), @intCast(rest.len)];
    let out = ByteBuf.init();
    out.extendFromSlice(query[0..2]); out.extendFromSlice(numbers(hdr[0..]).asSlice()); out.extendFromSlice(query[12..]);
    for (rec of answers) out.extendFromSlice(rec.asSlice());
    for (rec of authorities) out.extendFromSlice(rec.asSlice());
    for (rec of rest) out.extendFromSlice(rec.asSlice());
    return move out;
}
