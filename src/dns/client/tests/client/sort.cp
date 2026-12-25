// Source: bun-v1.5.0 src/dns/client/tests/client/sort.rs | Eco: standalone
import dns_client from "../../lib.cp";
import system from "../../system.cp";
import machine from "./machine.cp";

const Family = dns_client.Family; const Route = dns_client.Route;
const IpAddr = system.IpAddr; const ByteBuf = system.ByteBuf; const OwnedList = system.OwnedList;
const HOSTS = machine.HOSTS; const Setup = machine.Setup; const Test = machine.Test;

struct RoutePair { dst: []const u8, src: []const u8 }
struct ScopeCase { source: []const u8, matches: []const u8, other1: []const u8, other2: ([]const u8)? = null }

fn parseIp(text: []const u8): IpAddr? {
    if (v4 := std.net.Ip4Address.parse(text, 0) catch null) return .v4(@as([4]u8, @bitCast(v4.sa.addr)));
    if (v6 := std.net.Ip6Address.parse(text, 0) catch null) return .v6(v6.sa.addr);
    return null;
}

/// `routes` are destinations, each with the source that this machine would use, if any.
fn buildMachine(routes: []const RoutePair): Test {
    let lines = ByteBuf.init();
    for (r of routes) { lines.extendFromSlice(r.dst); lines.extendFromSlice(" h\n"); }
    let setup = Setup.default().file(HOSTS, lines.asSlice());
    for (r of routes) {
        if (r.src.len > 0) {
            const route: Route = if (src_ip := parseIp(r.src)) .from(src_ip) else .unknown;
            setup.world.insertRoute(parseIp(r.dst).?, route);
        }
    }
    return setup.start();
}

fn sorted(routes: []const RoutePair): OwnedList(ByteBuf) {
    let t = buildMachine(routes);
    const list = t.lookup("h", .unspecified);
    let answer = ByteBuf.init();
    for (item of list.asSlice()) answer.extendFromSlice(item.asSlice());
    let out = OwnedList(ByteBuf).init();
    let it = std.mem.tokenizeSequence(u8, answer.asSlice(), ", ");
    while (tok := it.next()) out.push(machine.show(tok[0 .. tok.len - 2]));
    return move out;
}

fn eqStrList(actual: []const ByteBuf, expected: []const []const u8) {
    if (actual.len != expected.len) @panic("sort list len");
    let i: usize = 0;
    while (i < actual.len) : (i += 1) if (!std.mem.eql(u8, actual[i].asSlice(), expected[i])) @panic("sort order");
}

fn assertFirstIsBetter(better: RoutePair, worse: RoutePair) {
    const fwd: [2]RoutePair = [better, worse]; const rev: [2]RoutePair = [worse, better];
    const exp: [2][]const u8 = [better.dst, worse.dst];
    eqStrList(sorted(fwd[0..]).asSlice(), exp[0..]);
    eqStrList(sorted(rev[0..]).asSlice(), exp[0..]);
}

fn assertNeitherIsBetter(one: RoutePair, other: RoutePair) {
    const fwd: [2]RoutePair = [one, other]; const rev: [2]RoutePair = [other, one];
    const ef: [2][]const u8 = [one.dst, other.dst]; const er: [2][]const u8 = [other.dst, one.dst];
    eqStrList(sorted(fwd[0..]).asSlice(), ef[0..]);
    eqStrList(sorted(rev[0..]).asSlice(), er[0..]);
}

/// RFC 6724 §10.2
pub fn testExamples() {
    const pairs: [7][2]RoutePair = [
        [RoutePair{ dst: "2001:db8:1::1", src: "2001:db8:1::2" }, RoutePair{ dst: "198.51.100.121", src: "169.254.13.78" }],
        [RoutePair{ dst: "198.51.100.121", src: "198.51.100.117" }, RoutePair{ dst: "2001:db8:1::1", src: "fe80::1" }],
        [RoutePair{ dst: "2001:db8:1::1", src: "2001:db8:1::2" }, RoutePair{ dst: "10.1.2.3", src: "10.1.2.4" }],
        [RoutePair{ dst: "fe80::1", src: "fe80::2" }, RoutePair{ dst: "2001:db8:1::1", src: "2001:db8:1::2" }],
        [RoutePair{ dst: "2001:db8:1::1", src: "2001:db8:1::2" }, RoutePair{ dst: "2001:db8:3ffe::1", src: "2001:db8:3f44::2" }],
        [RoutePair{ dst: "2002:c633:6401::1", src: "2002:c633:6401::2" }, RoutePair{ dst: "2001:db8:1::1", src: "2002:c633:6401::2" }],
        [RoutePair{ dst: "2001:db8:1::1", src: "2001:db8:1::2" }, RoutePair{ dst: "2002:c633:6401::1", src: "2002:c633:6401::2" }],
    ];
    for (p of pairs) assertFirstIsBetter(p[0], p[1]);
}

pub fn testReachableFirst() {
    assertFirstIsBetter(RoutePair{ dst: "1.1.1.1", src: "169.254.0.1" }, RoutePair{ dst: "ff01::1", src: "" });
}

pub fn testMatchingScope() {
    const cases: [7]ScopeCase = [
        ScopeCase{ source: "", matches: "ff01::1", other1: "ff00::1" },
        ScopeCase{ source: "fe80::1", matches: "ff02::1", other1: "ff01::1" },
        ScopeCase{ source: "fe80::1", matches: "::1", other1: "1::1" },
        ScopeCase{ source: "fec0::1", matches: "ff05::1", other1: "ff04::1" },
        ScopeCase{ source: "feff::1", matches: "ff15::1", other1: "ff04::1" },
        ScopeCase{ source: "1::1", matches: "ff0e::1", other1: "ff06::1", other2: "ff0d::1" },
        ScopeCase{ source: "1::1", matches: "ff1e::1", other1: "ff0d::1" },
    ];
    for (c of cases) {
        assertFirstIsBetter(RoutePair{ dst: c.matches, src: c.source }, RoutePair{ dst: c.other1, src: c.source });
        if (o2 := c.other2) assertFirstIsBetter(RoutePair{ dst: c.matches, src: c.source }, RoutePair{ dst: o2, src: c.source });
    }
}

pub fn testPrecedence() {
    const best_first: [7][]const u8 = ["::1", "::", "1.1.1.1", "2002::1", "2001::1", "fc00::1", "::2"];
    let i: usize = 0;
    while (i + 1 < best_first.len) : (i += 1) {
        const a = best_first[i]; const b = best_first[i + 1];
        assertFirstIsBetter(RoutePair{ dst: a, src: a }, RoutePair{ dst: b, src: b });
        assertFirstIsBetter(RoutePair{ dst: a, src: "fec0::1" }, RoutePair{ dst: b, src: "fec0::1" });
    }
    const usuals: [4][]const u8 = ["fbff::1", "fe00::1", "febf::1", "ff00::1"];
    for (u of usuals) assertFirstIsBetter(RoutePair{ dst: u, src: u }, RoutePair{ dst: "1.1.1.1", src: "1.1.1.1" });
    assertFirstIsBetter(RoutePair{ dst: "::1", src: "::1" }, RoutePair{ dst: "fe80::1", src: "fe80::1" });
    assertFirstIsBetter(RoutePair{ dst: "2001::1", src: "2001::1" }, RoutePair{ dst: "fdff::1", src: "fdff::1" });
    const equals: [2][2][]const u8 = [["::", "1::1"], ["::2", "3ffe::1"]];
    for (eq of equals) {
        assertNeitherIsBetter(RoutePair{ dst: eq[0], src: eq[0] }, RoutePair{ dst: eq[1], src: eq[1] });
        assertNeitherIsBetter(RoutePair{ dst: eq[0], src: "fec0::1" }, RoutePair{ dst: eq[1], src: "fec0::1" });
    }
    const lasts: [3][]const u8 = ["fec0::1", "feff::1", "3ffe::1"];
    for (last of lasts) assertFirstIsBetter(RoutePair{ dst: "fc00::1", src: "fc00::1" }, RoutePair{ dst: last, src: last });
}

pub fn testLabels() {
    const kinds: [7][]const u8 = ["2001:1::", "1.1.1.1", "2002::", "2001::", "fc00::", "::2", "3ffe::"];
    let idx: usize = 0;
    while (idx < kinds.len) : (idx += 1) {
        let j: usize = 0;
        while (j < idx) : (j += 1) assertFirstIsBetter(RoutePair{ dst: kinds[idx], src: kinds[idx] }, RoutePair{ dst: kinds[j], src: kinds[idx] });
    }
    assertFirstIsBetter(RoutePair{ dst: "fe80::1", src: "fe80::2" }, RoutePair{ dst: "::1", src: "fe80::2" });
    assertFirstIsBetter(RoutePair{ dst: "fec0::1", src: "fec0::2" }, RoutePair{ dst: "ff05::1", src: "fec0::2" });
    assertFirstIsBetter(RoutePair{ dst: "1.1.1.1", src: "::ffff:1.1.1.2" }, RoutePair{ dst: "1::1", src: "::ffff:1.1.1.2" });
}

pub fn testSmallerScope() {
    const locals: [2][]const u8 = ["127.0.0.1", "169.254.0.1"];
    for (ll of locals) assertFirstIsBetter(RoutePair{ dst: ll, src: ll }, RoutePair{ dst: "1.1.1.1", src: "1.1.1.1" });
    assertFirstIsBetter(RoutePair{ dst: "ff02::1", src: "fe80::1" }, RoutePair{ dst: "ff0e::1", src: "1::1" });
    assertFirstIsBetter(RoutePair{ dst: "fec0::1", src: "fec0::2" }, RoutePair{ dst: "::2", src: "::2" });
    assertFirstIsBetter(RoutePair{ dst: "ff01::1", src: "" }, RoutePair{ dst: "::1", src: "" });
}

pub fn testPrefixOfAMappedAddress() {
    assertFirstIsBetter(RoutePair{ dst: "1.1.1.1", src: "1.1.1.1" }, RoutePair{ dst: "::ffff:1.1.1.2", src: "::ffff:1.1.1.2" });
}

pub fn testOrderIsKeptOtherwise() {
    const equals: [3]RoutePair = [RoutePair{ dst: "3.3.3.3", src: "1.1.1.1" }, RoutePair{ dst: "1.1.1.2", src: "1.1.1.1" }, RoutePair{ dst: "2.2.2.2", src: "1.1.1.1" }];
    const exp1: [3][]const u8 = ["3.3.3.3", "1.1.1.2", "2.2.2.2"];
    eqStrList(sorted(equals[0..]).asSlice(), exp1[0..]);
    const unknown: [3]RoutePair = [RoutePair{ dst: "1.1.1.1", src: "" }, RoutePair{ dst: "2.2.2.2", src: "1.1.1.1" }, RoutePair{ dst: "3.3.3.3", src: "?" }];
    const exp2: [3][]const u8 = ["1.1.1.1", "2.2.2.2", "3.3.3.3"];
    eqStrList(sorted(unknown[0..]).asSlice(), exp2[0..]);
}

pub fn testRoutesForALongList() {
    let v4_bufs = OwnedList(ByteBuf).init();
    let v6_bufs = OwnedList(ByteBuf).init();
    let host: usize = 1;
    while (host < 50) : (host += 1) {
        let b4: [32]u8 = undefined; let b6: [32]u8 = undefined;
        v4_bufs.push(ByteBuf.fromSlice(std.fmt.bufPrint(b4[0..], "1.1.1.{d}", .{ host }) catch unreachable));
        v6_bufs.push(ByteBuf.fromSlice(std.fmt.bufPrint(b6[0..], "1::{d}", .{ host }) catch unreachable));
    }
    let routes = OwnedList(RoutePair).init();
    let i: usize = 0;
    while (i < v4_bufs.len()) : (i += 1) {
        routes.push(RoutePair{ dst: v6_bufs.asSlice()[i].asSlice(), src: "" });
        routes.push(RoutePair{ dst: v4_bufs.asSlice()[i].asSlice(), src: "1.1.2.1" });
    }
    let t = buildMachine(routes.asSlice());
    * = t.lookup("h", .unspecified);
    if (t.world().route_calls != 64) @panic("expected 64 route_calls");
    const got = sorted(routes.asSlice());
    if (got.len() != v4_bufs.len() + v6_bufs.len()) @panic("long list len");
    let k: usize = 0;
    while (k < v4_bufs.len()) : (k += 1) {
        if (!std.mem.eql(u8, got.asSlice()[k].asSlice(), v4_bufs.asSlice()[k].asSlice())) @panic("v4 order");
        if (!std.mem.eql(u8, got.asSlice()[v4_bufs.len() + k].asSlice(), v6_bufs.asSlice()[k].asSlice())) @panic("v6 order");
    }
}

pub fn testOneAddressNeedsNoRoute() {
    const single: [1]RoutePair = [RoutePair{ dst: "1.1.1.1", src: "" }];
    let t = buildMachine(single[0..]);
    * = t.lookup("h", .unspecified);
    if (t.world().route_calls != 0) @panic("expected 0 route_calls");
}
