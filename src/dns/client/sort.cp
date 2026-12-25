// Source: bun-v1.5.0 src/dns/client/sort.rs | Eco: standalone
//! Destination address selection (RFC 6724 §6).

import system from "./system.cp";
const IpAddr = system.IpAddr; const Route = system.Route;
const System = system.System; const OwnedList = system.OwnedList;

pub struct Address { ip: IpAddr, ttl: u32 }
struct Policy { precedence: u8, label: u8 }
struct Rank { no_source: u8, scope_mismatch: u8, label_mismatch: u8, precedence: u8, dst_scope: u8, common_prefix: u32 }
struct RankedAddress { r: Rank, address: Address }

const SCOPE_INTERFACE_LOCAL: u8 = 0x1; const SCOPE_LINK_LOCAL: u8 = 0x2;
const SCOPE_SITE_LOCAL: u8 = 0x5; const SCOPE_GLOBAL: u8 = 0xe;
/// For each family. The addresses after these go by the route of the last.
const MAX_ROUTES: usize = 32;
const DEFAULT_LABEL: u8 = 1;

fn ipv6Segments(octets: [16]u8): [8]u16 {
    let segs: [8]u16 = std.mem.zeroes([8]u16);
    let i: usize = 0;
    while (i < 8) : (i += 1) segs[i] = (@as(u16, octets[i * 2]) << 8) | @as(u16, octets[i * 2 + 1]);
    return segs;
}

fn ipv6ToBits(octets: [16]u8): u128 {
    let val: u128 = 0;
    for (b of octets) val = (val << 8) | @as(u128, b);
    return val;
}

fn scope(ip: IpAddr): u8 {
    switch (ip) {
        .v4 o => return if (o[0] == 127 || (o[0] == 169 && o[1] == 254)) SCOPE_LINK_LOCAL else SCOPE_GLOBAL,
        .v6 o => {
            if (o[0] == 0xff) return o[1] & 0x0f;
            const s = ipv6Segments(o);
            const lo = s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0 && s[4] == 0 && s[5] == 0 && s[6] == 0 && s[7] == 1;
            if (lo || (s[0] & 0xffc0) == 0xfe80) return SCOPE_LINK_LOCAL;
            if ((s[0] & 0xffc0) == 0xfec0) return SCOPE_SITE_LOCAL;
            return SCOPE_GLOBAL;
        },
    }
}

/// §2.1
fn policy(ip: IpAddr): Policy {
    let s: [8]u16 = std.mem.zeroes([8]u16);
    switch (ip) {
        .v4 o => { s[5] = 0xffff; s[6] = (@as(u16, o[0]) << 8) | @as(u16, o[1]); s[7] = (@as(u16, o[2]) << 8) | @as(u16, o[3]); },
        .v6 o => s = ipv6Segments(o),
    }
    const z5 = s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0 && s[4] == 0;
    if (z5 && s[5] == 0 && s[6] == 0 && s[7] == 1) return Policy{ precedence: 50, label: 0 };
    if (z5 && s[5] == 0 && s[6] == 0 && s[7] == 0) return Policy{ precedence: 40, label: DEFAULT_LABEL };
    if (z5 && s[5] == 0xffff) return Policy{ precedence: 35, label: 4 };
    if (s[0] == 0x2002) return Policy{ precedence: 30, label: 2 };
    if (s[0] == 0x2001 && s[1] == 0) return Policy{ precedence: 5, label: 5 };
    if (s[0] >= 0xfc00 && s[0] <= 0xfdff) return Policy{ precedence: 3, label: 13 };
    if (z5 && s[5] == 0) return Policy{ precedence: 1, label: 3 };
    if (s[0] >= 0xfec0 && s[0] <= 0xfeff) return Policy{ precedence: 1, label: 11 };
    if (s[0] == 0x3ffe) return Policy{ precedence: 1, label: 12 };
    return Policy{ precedence: 40, label: DEFAULT_LABEL };
}

/// Lower is better.
fn rank(destination: IpAddr, source: IpAddr?): Rank {
    const src_scope = if (s := source) scope(s) else SCOPE_INTERFACE_LOCAL;
    const src_label = if (s := source) policy(s).label else DEFAULT_LABEL;
    let common_prefix: u32 = std.math.maxInt(u32);
    if (s := source) {
        switch (destination) {
            .v6 d_oct => switch (s) {
                .v6 s_oct => common_prefix = @clz(ipv6ToBits(d_oct) ^ ipv6ToBits(s_oct)),
                else => {},
            },
            else => {},
        }
    }
    const pol = policy(destination);
    const dst_scope = scope(destination);
    return Rank{
        no_source: if (source == null) 1 else 0,
        scope_mismatch: if (src_scope != dst_scope) 1 else 0,
        label_mismatch: if (src_label != pol.label) 1 else 0,
        precedence: pol.precedence, dst_scope: dst_scope, common_prefix: common_prefix,
    };
}

fn rankedLessThan(_ctx: void, a: RankedAddress, b: RankedAddress): bool {
    * = _ctx;
    if (a.r.no_source != b.r.no_source) return a.r.no_source < b.r.no_source;
    if (a.r.scope_mismatch != b.r.scope_mismatch) return a.r.scope_mismatch < b.r.scope_mismatch;
    if (a.r.label_mismatch != b.r.label_mismatch) return a.r.label_mismatch < b.r.label_mismatch;
    if (a.r.precedence != b.r.precedence) return a.r.precedence > b.r.precedence;
    if (a.r.dst_scope != b.r.dst_scope) return a.r.dst_scope < b.r.dst_scope;
    return a.r.common_prefix > b.r.common_prefix;
}

/// Leaves the order as it is if the system cannot tell the route to an address.
pub fn sort(addresses: []Address, sys: *System) {
    if (addresses.len < 2) return;
    let ranked = OwnedList(RankedAddress).init();
    ranked.reserve(addresses.len);
    let v4_count: usize = 0; let v4_route: Route = .unknown;
    let v6_count: usize = 0; let v6_route: Route = .unknown;
    for (address of addresses) {
        let route: Route = .unknown;
        switch (address.ip) {
            .v4 => { if (v4_count < MAX_ROUTES) { v4_count += 1; v4_route = sys.route(address.ip); } route = v4_route; },
            .v6 => { if (v6_count < MAX_ROUTES) { v6_count += 1; v6_route = sys.route(address.ip); } route = v6_route; },
        }
        let source: IpAddr? = null;
        switch (route) { .from s => source = s, .unreachable_route => source = null, .unknown => { return; } }
        ranked.push(RankedAddress{ r: rank(address.ip, source), address: address });
    }
    const empty_ctx: void = undefined;
    std.mem.sort(RankedAddress, ranked.asMutSlice(), empty_ctx, rankedLessThan);
    const items = ranked.asSlice(); let i: usize = 0;
    while (i < items.len) : (i += 1) addresses[i] = items[i].address;
}
