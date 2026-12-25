// Source: bun-v1.5.0 src/dns/client/tests/client/lookup.rs | Eco: standalone

import builtin from "builtin";
import lookup_mod from "../../lookup.cp";
import message from "../../message.cp";
import system_mod from "../../system.cp";
import config_test from "./config.cp";
import machine from "./machine.cp";
import wire from "./wire.cp";

const ByteBuf = system_mod.ByteBuf;
const EnvVar = machine.EnvVar;
const Family = lookup_mod.Family;
const HOSTS = machine.HOSTS;
const IpAddr = system_mod.IpAddr;
const NOTHING = machine.NOTHING;
const NSSWITCH = machine.NSSWITCH;
const Sent = machine.Sent;
const Setup = machine.Setup;
const StringList = machine.StringList;
const Test = machine.Test;

const FIRST: []const u8 = "10.0.0.1:53";
const SECOND: []const u8 = "10.0.0.2:53";

fn assertEqBuf(actual: ByteBuf, expected: []const u8) { std.debug.assert(std.mem.eql(u8, actual.asSlice(), expected)); }
fn assertOne(list: StringList, expected: []const u8) { const a: [1][]const u8 = [ expected ]; std.debug.assert(list.eqlSlices(a[0..1])); }

struct BothPair {
    t: Test,
    sent: [2]Sent,
    ~init() { _.sent[0].~init(); _.sent[1].~init(); _.t.~init(); }
}

fn both(move setup: Setup, host: []const u8): BothPair {
    let t = setup.tries(1).start();
    std.debug.assert(t.lookup(host, .unspecified).eqlSlices(NOTHING));
    const sent = t.sentExactly(2);
    return BothPair{ t: move t, sent: move sent };
}

pub fn testWithoutAQuery(allocator: std.mem.Allocator) {
    const families: [3]Family = [ .unspecified, .inet, .inet6 ];
    for (family of families) {
        let t1 = machine.resolvConf(allocator, "search s").start();
        assertOne(t1.lookup("1.2.3.4", family), "1.2.3.4/0");
        let t2 = machine.resolvConf(allocator, "search s").start();
        assertOne(t2.lookup("a.onion", family), "ENOTFOUND");
        let t3 = machine.resolvConf(allocator, "search s").start();
        assertOne(t3.lookup("\xc3\xa9", family), "EBADNAME");
    }
    const hosts: [3][]const u8 = [ "1.2.3.256", "1.2.3.4.5", "1.a" ];
    for (host of hosts) assertEqBuf(config_test.searched(allocator, machine.oneServer(allocator), host), host);
}

pub fn testShortFormsOfAnAddress(allocator: std.mem.Allocator) {
    if (builtin.os.tag == .windows) return;
    const hosts: [5][]const u8 = [ "1", "1.2", "1.2.3", "1.2.3.04", "0x1.2" ];
    for (host of hosts) {
        let line = ByteBuf.fromSlice("1.1.1.1 ");
        line.extendFromSlice(host);
        let t = machine.resolvConf(allocator, "search s").file(HOSTS, line.asSlice()).start();
        assertOne(t.lookup(host, .unspecified), "ENOTFOUND");
    }
}

struct FamilyCase { family: Family, question: []const u8, expected: []const u8 }

pub fn testFamilies(allocator: std.mem.Allocator) {
    const all: [2]ByteBuf = [ wire.address("1.1.1.1", 1), wire.address("1::1", 2) ];
    defer { all[0].~init(); all[1].~init(); }
    const cases: [2]FamilyCase = [
        FamilyCase{ family: .inet, question: "a.test A", expected: "1.1.1.1/1" },
        FamilyCase{ family: .inet6, question: "a.test AAAA", expected: "1::1/2" },
    ];
    for (c of cases) {
        let t = machine.oneServer(allocator).start();
        * = t.lookup("a.test", c.family);
        const q = t.sentOne();
        assertEqBuf(q.question(allocator), c.question);
        assertOne(t.answer(q, all[0..2]), c.expected);
    }
    const orders: [2][2]usize = [ [ 0, 1 ], [ 1, 0 ] ];
    for (order of orders) {
        let bp = both(machine.oneServer(allocator), "a.test");
        assertEqBuf(bp.sent[0].question(allocator), "a.test A");
        assertEqBuf(bp.sent[1].question(allocator), "a.test AAAA");
        std.debug.assert(bp.t.answer(bp.sent[order[0]], all[0..2]).eqlSlices(NOTHING));
        assertOne(bp.t.answer(bp.sent[order[1]], all[0..2]), "1::1/2, 1.1.1.1/1");
    }
}

pub fn testAliases(allocator: std.mem.Allocator) {
    const c_name = wire.name("c.test");
    const alias1: [2]ByteBuf = [ wire.record(wire.CNAME, 5, c_name.asSlice()), wire.address("1.1.1.1", 9) ];
    defer { alias1[0].~init(); alias1[1].~init(); }
    const alias_only: [1]ByteBuf = [ wire.record(wire.CNAME, 5, c_name.asSlice()) ];
    defer alias_only[0].~init();

    let bp1 = both(machine.oneServer(allocator), "a.test");
    * = bp1.t.answer(bp1.sent[0], alias1[0..2]);
    assertOne(bp1.t.answer(bp1.sent[1], alias_only[0..1]), "1.1.1.1/5");

    let bp2 = both(machine.oneServer(allocator), "a.test");
    * = bp2.t.answer(bp2.sent[0], alias_only[0..1]);
    assertOne(bp2.t.answer(bp2.sent[1], alias_only[0..1]), "ENODATA");
}

pub fn testOneFamilyIsEnough(allocator: std.mem.Allocator) {
    const codes: [5]u16 = [ 0, wire.FORMERR, wire.SERVFAIL, wire.NXDOMAIN, wire.REFUSED ];
    const expected_vals: [2][]const u8 = [ "1.1.1.1/1", "1::1/2" ];
    const all: [2]ByteBuf = [ wire.address("1.1.1.1", 1), wire.address("1::1", 2) ];
    defer { all[0].~init(); all[1].~init(); }
    for (code of codes) {
        let good: usize = 0;
        while (good < 2) : (good += 1) {
            let bp1 = both(machine.oneServer(allocator), "a.test");
            * = bp1.t.answer(bp1.sent[good], all[0..2]);
            assertOne(bp1.t.decline(bp1.sent[1 - good], code), expected_vals[good]);

            let bp2 = both(machine.oneServer(allocator), "a.test");
            * = bp2.t.decline(bp2.sent[1 - good], code);
            assertOne(bp2.t.answer(bp2.sent[good], all[0..2]), expected_vals[good]);
        }
    }
}

struct BothFailCase { a: u16, aaaa: u16, goes_on: bool, expected: []const u8 }

pub fn testBothFamiliesFail(allocator: std.mem.Allocator) {
    const cases: [10]BothFailCase = [
        BothFailCase{ a: wire.NXDOMAIN, aaaa: wire.NXDOMAIN, goes_on: true, expected: "ENOTFOUND" },
        BothFailCase{ a: wire.NXDOMAIN, aaaa: wire.SERVFAIL, goes_on: true, expected: "ENOTFOUND" },
        BothFailCase{ a: wire.NXDOMAIN, aaaa: 0, goes_on: true, expected: "ENODATA" },
        BothFailCase{ a: 0, aaaa: wire.NXDOMAIN, goes_on: true, expected: "ENODATA" },
        BothFailCase{ a: 0, aaaa: 0, goes_on: true, expected: "ENODATA" },
        BothFailCase{ a: 0, aaaa: wire.REFUSED, goes_on: true, expected: "EREFUSED" },
        BothFailCase{ a: 0, aaaa: wire.NOTIMP, goes_on: true, expected: "ENOTIMP" },
        BothFailCase{ a: wire.SERVFAIL, aaaa: wire.NXDOMAIN, goes_on: true, expected: "ESERVFAIL" },
        BothFailCase{ a: wire.FORMERR, aaaa: 0, goes_on: true, expected: "EFORMERR" },
        BothFailCase{ a: wire.SERVFAIL, aaaa: wire.REFUSED, goes_on: false, expected: "ESERVFAIL" },
    ];
    const orders: [2][2]usize = [ [ 0, 1 ], [ 1, 0 ] ];
    for (c of cases) {
        const pair_codes: [2]u16 = [ c.a, c.aaaa ];
        for (order of orders) {
            let bp = both(machine.resolvConf(allocator, "search s"), "a.test");
            let a0 = bp.t.decline(bp.sent[order[0]], pair_codes[order[0]]);
            let a1 = bp.t.decline(bp.sent[order[1]], pair_codes[order[1]]);
            let next = bp.t.sent();
            defer { for (*s of next.items) s.~init(); next.deinit(); }
            std.debug.assert(next.items.len == (if (c.goes_on) @as(usize, 2) else @as(usize, 0)));
            for (q of next.items) { a1.~init(); a1 = bp.t.decline(q, wire.NXDOMAIN); }
            let combined = StringList.init(allocator);
            combined.extend(move a0);
            combined.extend(move a1);
            assertOne(combined, c.expected);
        }
    }

    let bp2 = both(machine.resolvConf(allocator, "search s"), "a.test");
    * = bp2.t.decline(bp2.sent[0], wire.SERVFAIL);
    * = bp2.t.decline(bp2.sent[1], 0);
    const next2 = bp2.t.sentExactly(2);
    defer { next2[0].~init(); next2[1].~init(); }
    * = bp2.t.decline(next2[0], wire.REFUSED);
    assertOne(bp2.t.decline(next2[1], 0), "ESERVFAIL");
}

pub fn testOneFamilyGetsNoReply(allocator: std.mem.Allocator) {
    let answered_idx: usize = 0;
    while (answered_idx < 2) : (answered_idx += 1) {
        let bp = both(machine.oneServer(allocator), "a.test");
        std.debug.assert(bp.t.decline(bp.sent[answered_idx], 0).eqlSlices(NOTHING));
        assertOne(bp.t.wait(2000), "ETIMEOUT");
    }
}

struct NoSuchNameCase { answered_idx: usize, flags: u16, left: ([]const u8)? }

pub fn testIpv6IsNotAskedForAgainIfThereIsNoSuchName(allocator: std.mem.Allocator) {
    const cases: [3]NoSuchNameCase = [
        NoSuchNameCase{ answered_idx: 0, flags: wire.NXDOMAIN, left: null },
        NoSuchNameCase{ answered_idx: 0, flags: 0, left: "a.test AAAA" },
        NoSuchNameCase{ answered_idx: 1, flags: wire.NXDOMAIN, left: "a.test A" },
    ];
    for (c of cases) {
        let t = machine.oneServer(allocator).start();
        * = t.lookup("a.test", .unspecified);
        let sent = t.sent();
        defer { for (*s of sent.items) s.~init(); sent.deinit(); }
        * = t.decline(sent.items[c.answered_idx], c.flags);
        std.debug.assert(t.wait(2000).isEmpty() == (c.left != null));
        let again = t.sent();
        defer { for (*s of again.items) s.~init(); again.deinit(); }
        if (exp := c.left) {
            std.debug.assert(again.items.len == 1);
            assertEqBuf(again.items[0].question(allocator), exp);
        } else {
            std.debug.assert(again.items.len == 0);
        }
    }
}

pub fn testIpv6IsNotAskedForAgainOnceThereIsIpv4(allocator: std.mem.Allocator) {
    let t = machine.oneServer(allocator).start();
    * = t.lookup("a.test", .unspecified);
    const s1 = t.sentExactly(2);
    defer { s1[0].~init(); s1[1].~init(); }
    const addr4: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer addr4[0].~init();
    * = t.answer(s1[0], addr4[0..1]);
    assertOne(t.wait(2000), "1.1.1.1/9");
    std.debug.assert(t.lookup("a.test", .unspecified).eqlSlices(NOTHING));
    assertEqBuf(t.sentOne().question(allocator), "a.test AAAA");
    assertOne(t.wait(2000), "2: 1.1.1.1/7");

    * = t.lookup("b.test", .unspecified);
    const s3 = t.sentExactly(2);
    defer { s3[0].~init(); s3[1].~init(); }
    const addr6: [1]ByteBuf = [ wire.address("1::1", 9) ];
    defer addr6[0].~init();
    * = t.answer(s3[1], addr6[0..1]);
    std.debug.assert(t.wait(2000).eqlSlices(NOTHING));
    assertEqBuf(t.sentOne().question(allocator), "b.test A");

    let t2 = machine.oneServer(allocator).start();
    * = t2.lookup("a.test", .unspecified);
    const s4 = t2.sentExactly(2);
    defer { s4[0].~init(); s4[1].~init(); }
    const cn: [1]ByteBuf = [ wire.record(wire.CNAME, 9, wire.name("c.test").asSlice()) ];
    defer cn[0].~init();
    * = t2.answer(s4[0], cn[0..1]);
    std.debug.assert(t2.wait(2000).eqlSlices(NOTHING));
    assertEqBuf(t2.sentOne().question(allocator), "a.test AAAA");
}

pub fn testIpv4ThatComesWithTheTimeout(allocator: std.mem.Allocator) {
    let t = machine.oneServer(allocator).start();
    * = t.lookup("a.test", .unspecified);
    const sent = t.sentExactly(2);
    defer { sent[0].~init(); sent[1].~init(); }
    const ans: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer ans[0].~init();
    const empty: [0]ByteBuf = undefined;
    const rep = wire.reply(sent[0].bytes.asSlice(), 0, ans[0..1], empty[0..0], empty[0..0]);
    t.arrive(0, rep.asSlice());
    assertOne(t.wait(2000), "1.1.1.1/9");
    std.debug.assert(t.isIdle());
}

pub fn testIpv6IsAskedForAgainForThoseWhoNeedIt(allocator: std.mem.Allocator) {
    let t = machine.oneServer(allocator).start();
    * = t.lookup("a.test", .unspecified);
    * = t.lookup("a.test", .inet6);
    const sent = t.sentExactly(2);
    defer { sent[0].~init(); sent[1].~init(); }
    const addr4: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer addr4[0].~init();
    * = t.answer(sent[0], addr4[0..1]);
    assertOne(t.wait(2000), "1.1.1.1/9");
    const addr6: [1]ByteBuf = [ wire.address("1::1", 9) ];
    defer addr6[0].~init();
    assertOne(t.answer(t.sentOne(), addr6[0..1]), "2: 1::1/9");
}

pub fn testSearch(allocator: std.mem.Allocator) {
    let bp = both(machine.resolvConf(allocator, "search s t"), "h");
    * = bp.t.decline(bp.sent[0], wire.NXDOMAIN);
    let s0 = bp.t.sent();
    std.debug.assert(s0.items.len == 0);
    s0.deinit();
    * = bp.t.decline(bp.sent[1], wire.SERVFAIL);
    const next = bp.t.sentExactly(2);
    defer { next[0].~init(); next[1].~init(); }
    assertEqBuf(next[0].question(allocator), "h.t A");
    assertEqBuf(next[1].question(allocator), "h.t AAAA");
    const addr4: [1]ByteBuf = [ wire.address("1.1.1.1", 1) ];
    defer addr4[0].~init();
    * = bp.t.answer(next[0], addr4[0..1]);
    assertOne(bp.t.decline(next[1], 0), "1.1.1.1/1");

    assertEqBuf(config_test.searched(allocator, machine.resolvConf(allocator, "search s"), "h."), "h");
    assertEqBuf(config_test.searched(allocator, machine.resolvConf(allocator, "search s"), "h\\."), "h.");

    let long = ByteBuf.init();
    const lens: [4]usize = [ 63, 63, 63, 59 ];
    const chs: [4]u8 = [ 'a', 'b', 'c', 'd' ];
    let li: usize = 0;
    while (li < 4) : (li += 1) {
        if (li > 0) long.push('.');
        let j: usize = 0;
        while (j < lens[li]) : (j += 1) long.push(chs[li]);
    }
    let exp = ByteBuf.fromSlice(long.asSlice());
    exp.push(' ');
    exp.extendFromSlice(long.asSlice());
    exp.extendFromSlice(".s");
    assertEqBuf(config_test.searched(allocator, machine.resolvConf(allocator, "search st s"), long.asSlice()), exp.asSlice());
}

/// How a lookup of `host` ends if the queries get these codes, one after the other.
fn after(allocator: std.mem.Allocator, text: []const u8, host: []const u8, codes: []const u16): StringList {
    let t = machine.resolvConf(allocator, text).start();
    let answers = t.lookup(host, .inet);
    for (code of codes) {
        std.debug.assert(answers.eqlSlices(NOTHING));
        answers.~init();
        answers = t.decline(t.sentOne(), code);
    }
    return move answers;
}

pub fn testWhatEndsASearch(allocator: std.mem.Allocator) {
    const c1: [3]u16 = [ 0, wire.NXDOMAIN, wire.NXDOMAIN ];
    assertOne(after(allocator, "search s t", "h", c1[0..3]), "ENODATA");
    const c2: [2]u16 = [ wire.NXDOMAIN, wire.FORMERR ];
    assertOne(after(allocator, "search s t", "h", c2[0..2]), "EFORMERR");

    const err_codes: [2]u16 = [ wire.SERVFAIL, wire.REFUSED ];
    const err_names: [2][]const u8 = [ "ESERVFAIL", "EREFUSED" ];
    let ei: usize = 0;
    while (ei < 2) : (ei += 1) {
        const code = err_codes[ei];
        const ename = err_names[ei];
        const s_one: [1]u16 = [ code ];
        assertOne(after(allocator, "search s t", "h", s_one[0..1]), ename);
        const s_two: [2]u16 = [ wire.NXDOMAIN, code ];
        assertOne(after(allocator, "search s", "h", s_two[0..2]), ename);
        const s_zero: [2]u16 = [ 0, code ];
        assertOne(after(allocator, "search s", "h", s_zero[0..2]), "ENODATA");
        const next_codes: [2]u16 = [ wire.NXDOMAIN, 0 ];
        const next_names: [2][]const u8 = [ "ENOTFOUND", "ENODATA" ];
        let ni: usize = 0;
        while (ni < 2) : (ni += 1) {
            const pair: [2]u16 = [ code, next_codes[ni] ];
            assertOne(after(allocator, "search s\noptions ndots:0", "h", pair[0..2]), next_names[ni]);
        }
    }
    let bp = both(machine.resolvConf(allocator, "search s t"), "h");
    assertOne(bp.t.wait(2000), "ETIMEOUT");
}

pub fn testSearchThroughTheCache(allocator: std.mem.Allocator) {
    let t = machine.resolvConf(allocator, "search s t").start();
    * = t.lookup("h", .inet);
    const empty: [0]ByteBuf = undefined;
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const q = t.sentOne();
        const auth: [1]ByteBuf = [ wire.soa(9, 9) ];
        defer auth[0].~init();
        const rep = wire.reply(q.bytes.asSlice(), wire.NXDOMAIN, empty[0..0], auth[0..1], empty[0..0]);
        * = t.deliver(q, rep.asSlice());
    }
    const addr: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer addr[0].~init();
    * = t.answer(t.sentOne(), addr[0..1]);
    assertOne(t.lookup("h", .inet), "2: 1.1.1.1/9");
}

pub fn testBothFamiliesFromTheCache(allocator: std.mem.Allocator) {
    let bp = both(machine.oneServer(allocator), "a.test");
    const a6: [1]ByteBuf = [ wire.address("1::1", 9) ];
    defer a6[0].~init();
    const a4: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer a4[0].~init();
    * = bp.t.answer(bp.sent[1], a6[0..1]);
    * = bp.t.answer(bp.sent[0], a4[0..1]);
    const addr = std.net.Address.parseIp("1::1", 0) catch @panic("ip");
    bp.t.world().setRoute(IpAddr{ v6: addr.in6.sa.addr }, .unknown);
    assertOne(bp.t.lookup("a.test", .unspecified), "2: 1.1.1.1/9, 1::1/9");
}

pub fn testHostsFile(allocator: std.mem.Allocator) {
    let t1 = machine.resolvConf(allocator, "search s").file(HOSTS, "1.1.1.1 h\n2.2.2.2 i.s").start();
    assertOne(t1.lookup("h", .unspecified), "1.1.1.1/0");
    let t2 = machine.resolvConf(allocator, "search s").file(HOSTS, "1.1.1.1 h\n2.2.2.2 i.s").start();
    std.debug.assert(t2.lookup("h", .inet6).eqlSlices(NOTHING));
    assertEqBuf(config_test.searched(allocator, machine.resolvConf(allocator, "search s").file(HOSTS, "1.1.1.1 h\n2.2.2.2 i.s"), "i"), "i.s i");

    const codes: [2]u16 = [ wire.NXDOMAIN, wire.FORMERR ];
    const exps: [2][]const u8 = [ "1.1.1.1/0", "EFORMERR" ];
    let ci: usize = 0;
    while (ci < 2) : (ci += 1) {
        let t = machine.resolvConf(allocator, "search s").file(HOSTS, "1.1.1.1 h\n2.2.2.2 i.s").file(NSSWITCH, "hosts: dns files").start();
        * = t.lookup("h", .inet);
        * = t.decline(t.sentOne(), wire.NXDOMAIN);
        assertOne(t.decline(t.sentOne(), codes[ci]), exps[ci]);
    }
}

fn withHostAliases(allocator: std.mem.Allocator, path: []const u8): Setup {
    const text = "\nx\nbad b!d\nH\tone.test \r\nh two.test\nh.i three.test";
    let setup = machine.resolvConf(allocator, "search s").file("/aliases", text);
    setup.variables.append(EnvVar{ variable: .host_aliases, value: path }) catch @panic("OOM");
    return move setup;
}

pub fn testHostAliases(allocator: std.mem.Allocator) {
    assertEqBuf(config_test.searched(allocator, withHostAliases(allocator, "/aliases"), "h"), "one.test");
    assertEqBuf(config_test.searched(allocator, withHostAliases(allocator, "/aliases"), "h.i"), "h.i h.i.s");
    const hosts: [3][]const u8 = [ "x", "bad", "other" ];
    for (host of hosts) {
        let exp = ByteBuf.fromSlice(host);
        exp.extendFromSlice(".s ");
        exp.extendFromSlice(host);
        assertEqBuf(config_test.searched(allocator, withHostAliases(allocator, "/aliases"), host), exp.asSlice());
    }
    assertEqBuf(config_test.searched(allocator, withHostAliases(allocator, "/missing"), "h"), "h.s h");
}

fn threeServers(allocator: std.mem.Allocator): Setup { return machine.resolvConf(allocator, "nameserver 10.0.0.1 10.0.0.2 10.0.0.3"); }

/// Server `n` replies with `codes[n - 1]`, or not at all. Returns which were asked, and the outcome.
fn lookupWithRcodes(t: *Test, codes: []const (u16?)): ByteBuf {
    let answers = t.lookup("a.test", .inet);
    let asked = ByteBuf.init();
    while (answers.isEmpty()) {
        answers.~init();
        const query = t.sentOne();
        const number = t.serverOf(query).asSlice()[7];
        asked.push(number);
        const idx = @as(usize, number - '1');
        if (code := codes[idx]) {
            if (code == 0) {
                const a: [1]ByteBuf = [ wire.address("1.1.1.1", 0) ];
                defer a[0].~init();
                answers = t.answer(query, a[0..1]);
            } else {
                answers = t.decline(query, code);
            }
        } else {
            answers = t.wait(60_000);
        }
    }
    let out = ByteBuf.fromSlice(asked.asSlice());
    out.push(' ');
    out.extendFromSlice(answers.concat().asSlice());
    return move out;
}

fn runRcodes(move setup: Setup, tries: u32, codes: []const (u16?)): ByteBuf {
    let t = setup.tries(tries).start();
    return lookupWithRcodes(*t, codes);
}

pub fn testErrorResponseLeadsToTheNextServer(allocator: std.mem.Allocator) {
    const err_codes: [5]u16 = [ wire.FORMERR, wire.SERVFAIL, wire.NOTIMP, wire.REFUSED, 9 ];
    const err_names: [5][]const u8 = [ "EFORMERR", "ESERVFAIL", "ENOTIMP", "EREFUSED", "ESERVFAIL" ];
    const tries_list: [2]u32 = [ 1, 4 ];
    let ei: usize = 0;
    while (ei < 5) : (ei += 1) {
        const code = err_codes[ei];
        const ename = err_names[ei];
        for (tries of tries_list) {
            let exp1 = ByteBuf.fromSlice("1 ");
            exp1.extendFromSlice(ename);
            const c1: [1](u16?) = [ code ];
            assertEqBuf(runRcodes(machine.oneServer(allocator), tries, c1[0..1]), exp1.asSlice());
            const c2: [2](u16?) = [ code, 0 ];
            assertEqBuf(runRcodes(machine.twoServers(allocator), tries, c2[0..2]), "12 1.1.1.1/0");
            const c3: [2](u16?) = [ code, wire.NXDOMAIN ];
            assertEqBuf(runRcodes(machine.twoServers(allocator), tries, c3[0..2]), "12 ENOTFOUND");
            let exp4 = ByteBuf.fromSlice("123 ");
            exp4.extendFromSlice(ename);
            const c4: [3](u16?) = [ wire.REFUSED, wire.NOTIMP, code ];
            assertEqBuf(runRcodes(threeServers(allocator), tries, c4[0..3]), exp4.asSlice());
            const c5: [3](u16?) = [ code, null, 0 ];
            assertEqBuf(runRcodes(threeServers(allocator), tries, c5[0..3]), "123 1.1.1.1/0");
        }
    }
    const c_nx: [2](u16?) = [ wire.NXDOMAIN, 0 ];
    let t = machine.twoServers(allocator).start();
    assertEqBuf(lookupWithRcodes(*t, c_nx[0..2]), "1 ENOTFOUND");
}

pub fn testErrorResponseDoesNotCountAgainstAServer(allocator: std.mem.Allocator) {
    let t = machine.twoServers(allocator).start();
    const c: [2](u16?) = [ wire.REFUSED, 0 ];
    assertEqBuf(lookupWithRcodes(*t, c[0..2]), "12 1.1.1.1/0");
    const exp: [2][]const u8 = [ FIRST, SECOND ];
    std.debug.assert(t.servers().eqlSlices(exp[0..2]));
}

pub fn testNextServerIsSilent(allocator: std.mem.Allocator) {
    const tries_vals: [3]u32 = [ 1, 2, 4 ];
    const exps: [3][]const u8 = [ "12 ETIMEOUT", "1212 ETIMEOUT", "12121 EREFUSED" ];
    const silent: [2](u16?) = [ wire.REFUSED, null ];
    const ok_after: [2](u16?) = [ wire.REFUSED, 0 ];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        let t = machine.twoServers(allocator).tries(tries_vals[i]).start();
        assertEqBuf(lookupWithRcodes(*t, silent[0..2]), exps[i]);
        assertEqBuf(lookupWithRcodes(*t, ok_after[0..2]), "12 2: 1.1.1.1/0");
    }
    let t2 = machine.twoServers(allocator).tries(1).start();
    const first_silent: [2](u16?) = [ null, wire.REFUSED ];
    assertEqBuf(lookupWithRcodes(*t2, first_silent[0..2]), "12 EREFUSED");
}

pub fn testErrorResponseIsFinalUnlessForALookup(allocator: std.mem.Allocator) {
    let t = machine.twoServers(allocator).start();
    * = t.resolve(.a, "a.test");
    * = t.lookup("a.test", .inet);
    * = t.resolve(.a, "a.test");
    const exp_ref: [2][]const u8 = [ "EREFUSED", "3: EREFUSED" ];
    std.debug.assert(t.decline(t.sentOne(), wire.REFUSED).eqlSlices(exp_ref[0..2]));
    const next = t.sentOne();
    const anew = t.ask("a.test");
    assertEqBuf(t.serverOf(next), SECOND);
    assertEqBuf(t.serverOf(anew), FIRST);
    const addr: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer addr[0].~init();
    assertOne(t.answer(next, addr[0..1]), "2: 1.1.1.1/9");

    let t2 = machine.twoServers(allocator).start();
    * = t2.reverse("1.1.1.1");
    assertOne(t2.decline(t2.sentOne(), wire.REFUSED), "ENOTFOUND");
}

pub fn testReplyAfterRcodeFailoverIsNotCached(allocator: std.mem.Allocator) {
    const answers: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer answers[0].~init();
    const negative: [1]ByteBuf = [ wire.soa(9, 9) ];
    defer negative[0].~init();
    const empty: [0]ByteBuf = undefined;
    const flags_list: [2]u16 = [ 0, wire.NXDOMAIN ];
    const bools: [2]bool = [ false, true ];
    let fi: usize = 0;
    while (fi < 2) : (fi += 1) {
        const flags = flags_list[fi];
        for (is_read_again of bools) {
            let t = machine.twoServers(allocator).start();
            * = t.lookup("a.test.", .inet);
            * = t.decline(t.sentOne(), wire.REFUSED);
            const next = t.sentOne();
            if (is_read_again) * = t.ask("b.test");
            const sec0: []const ByteBuf = if (fi == 0) answers[0..1] else empty[0..0];
            const sec1: []const ByteBuf = if (fi == 0) empty[0..0] else negative[0..1];
            const rep = wire.reply(next.bytes.asSlice(), flags, sec0, sec1, empty[0..0]);
            std.debug.assert(t.deliver(next, rep.asSlice()).len() == 1);
            assertEqBuf(t.serverOf(t.ask("a.test")), FIRST);
        }
    }
}

pub fn testLookupJoinsAQueryAfterRcodeFailover(allocator: std.mem.Allocator) {
    let t = threeServers(allocator).start();
    * = t.lookup("a.test", .inet);
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        * = t.decline(t.sentOne(), wire.SERVFAIL);
        std.debug.assert(t.lookup("a.test", .inet).eqlSlices(NOTHING));
    }
    const addr: [1]ByteBuf = [ wire.address("1.1.1.1", 9) ];
    defer addr[0].~init();
    const exp: [3][]const u8 = [ "1.1.1.1/9", "2: 1.1.1.1/9", "3: 1.1.1.1/9" ];
    std.debug.assert(t.answer(t.sentOne(), addr[0..1]).eqlSlices(exp[0..3]));

    let t2 = machine.twoServers(allocator).start();
    * = t2.lookup("a.test", .inet);
    * = t2.decline(t2.sentOne(), wire.SERVFAIL);
    * = t2.sentOne();
    * = t2.wait(2000);
    * = t2.decline(t2.sentOne(), wire.SERVFAIL);
    * = t2.sentOne();
    * = t2.lookup("a.test", .inet);
    assertEqBuf(t2.serverOf(t2.sentOne()), FIRST);
}

pub fn testLookupThatJoinsLaterSharesTheRcodeFailover(allocator: std.mem.Allocator) {
    const all: [2]ByteBuf = [ wire.address("1.1.1.1", 0), wire.address("1::1", 0) ];
    defer { all[0].~init(); all[1].~init(); }
    let bp = both(machine.twoServers(allocator), "a.test");
    * = bp.t.decline(bp.sent[0], wire.SERVFAIL);
    * = bp.t.decline(bp.sent[1], wire.SERVFAIL);
    const next = bp.t.sentExactly(2);
    defer { next[0].~init(); next[1].~init(); }
    * = bp.t.lookup("a.test", .unspecified);
    std.debug.assert(bp.t.answer(next[0], all[0..2]).eqlSlices(NOTHING));
    const exp: [2][]const u8 = [ "1::1/0, 1.1.1.1/0", "2: 1::1/0, 1.1.1.1/0" ];
    std.debug.assert(bp.t.answer(next[1], all[0..2]).eqlSlices(exp[0..2]));

    let t = machine.twoServers(allocator).start();
    * = t.lookup("a.test", .inet6);
    * = t.decline(t.sentOne(), wire.SERVFAIL);
    const aaaa = t.sentOne();
    * = t.lookup("a.test", .unspecified);
    assertOne(t.answer(t.sentOne(), all[0..2]), "2: 1.1.1.1/0");
    assertOne(t.answer(aaaa, all[0..2]), "1::1/0");
}

pub fn testErrorResponseForBothFamilies(allocator: std.mem.Allocator) {
    const all: [2]ByteBuf = [ wire.address("1.1.1.1", 1), wire.address("1::1", 2) ];
    defer { all[0].~init(); all[1].~init(); }
    let first: usize = 0;
    while (first < 2) : (first += 1) {
        let second: usize = 0;
        while (second < 2) : (second += 1) {
            let bp = both(machine.twoServers(allocator), "a.test");
            std.debug.assert(bp.t.decline(bp.sent[first], wire.REFUSED).eqlSlices(NOTHING));
            std.debug.assert(bp.t.decline(bp.sent[1 - first], wire.REFUSED).eqlSlices(NOTHING));
            const next = bp.t.sentExactly(2);
            defer { next[0].~init(); next[1].~init(); }
            std.debug.assert(bp.t.answer(next[second], all[0..2]).eqlSlices(NOTHING));
            assertOne(bp.t.answer(next[1 - second], all[0..2]), "1::1/2, 1.1.1.1/1");
        }
    }
}

pub fn testErrorResponseForIpv6AfterRcodeFailoverOfIpv4(allocator: std.mem.Allocator) {
    const all: [2]ByteBuf = [ wire.address("1.1.1.1", 1), wire.address("1::1", 2) ];
    defer { all[0].~init(); all[1].~init(); }
    const bools: [2]bool = [ true, false ];
    for (is_answered of bools) {
        let t = machine.twoServers(allocator).start();
        * = t.lookup("a.test", .unspecified);
        const sent = t.sentExactly(2);
        defer { sent[0].~init(); sent[1].~init(); }
        * = t.decline(sent[0], wire.REFUSED);
        std.debug.assert(t.answer(t.sentOne(), all[0..2]).eqlSlices(NOTHING));
        std.debug.assert(t.decline(sent[1], wire.REFUSED).eqlSlices(NOTHING));
        if (is_answered) {
            assertOne(t.answer(t.sentOne(), all[0..2]), "1::1/2, 1.1.1.1/1");
        } else {
            assertOne(t.wait(2000), "1.1.1.1/1");
        }
    }
}

pub fn testErrorResponseForIpv6(allocator: std.mem.Allocator) {
    const addr: [1]ByteBuf = [ wire.address("1.1.1.1", 1) ];
    defer addr[0].~init();
    const empty: [0]ByteBuf = undefined;
    const flags_list: [3]u16 = [ 0, wire.NXDOMAIN, 0 ];
    const has_ans: [3]bool = [ true, false, false ];
    const exps: [3]([]const u8)? = [ "1.1.1.1/1", "ENOTFOUND", null ];
    const orders: [2][2]usize = [ [ 0, 1 ], [ 1, 0 ] ];
    let ci: usize = 0;
    while (ci < 3) : (ci += 1) {
        const expected = exps[ci];
        const ans_slice: []const ByteBuf = if (has_ans[ci]) addr[0..1] else empty[0..0];
        for (order of orders) {
            let bp = both(machine.twoServers(allocator), "a.test");
            const rep0 = wire.reply(bp.sent[0].bytes.asSlice(), flags_list[ci], ans_slice, empty[0..0], empty[0..0]);
            const rep1 = wire.reply(bp.sent[1].bytes.asSlice(), wire.SERVFAIL, empty[0..0], empty[0..0], empty[0..0]);
            const reps: [2][]const u8 = [ rep0.asSlice(), rep1.asSlice() ];
            let combined = StringList.init(allocator);
            combined.extend(bp.t.deliver(bp.sent[order[0]], reps[order[0]]));
            combined.extend(bp.t.deliver(bp.sent[order[1]], reps[order[1]]));
            const popped = combined.pop();
            if (exp := expected) { assertEqBuf(popped.?, exp); } else { std.debug.assert(popped == null); }
            std.debug.assert(bp.t.isIdle() == (expected != null));
            let w = bp.t.wait(2000);
            const last = w.pop();
            if (expected == null) { assertEqBuf(last.?, "ETIMEOUT"); } else { std.debug.assert(last == null); }
            std.debug.assert(bp.t.isIdle() && !bp.t.client.hasRequests());
        }
    }
}

pub fn testErrorResponseForIpv6ThatAnotherLookupNeeds(allocator: std.mem.Allocator) {
    let bp = both(machine.twoServers(allocator), "a.test");
    std.debug.assert(bp.t.lookup("a.test", .inet6).eqlSlices(NOTHING));
    std.debug.assert(bp.t.decline(bp.sent[1], wire.SERVFAIL).eqlSlices(NOTHING));
    const elsewhere = bp.t.sentOne();
    const a4: [1]ByteBuf = [ wire.address("1.1.1.1", 1) ];
    defer a4[0].~init();
    assertOne(bp.t.answer(bp.sent[0], a4[0..1]), "1.1.1.1/1");
    const a6: [1]ByteBuf = [ wire.address("1::1", 2) ];
    defer a6[0].~init();
    assertOne(bp.t.answer(elsewhere, a6[0..1]), "2: 1::1/2");
}

pub fn testErrorResponseForIpv4(allocator: std.mem.Allocator) {
    const orders: [2][2]usize = [ [ 0, 1 ], [ 1, 0 ] ];
    const a6: [1]ByteBuf = [ wire.address("1::1", 2) ];
    defer a6[0].~init();
    const a4: [1]ByteBuf = [ wire.address("1.1.1.1", 1) ];
    defer a4[0].~init();
    for (order of orders) {
        let bp = both(machine.twoServers(allocator), "a.test");
        for (idx of order) {
            const out = if (idx == 0) bp.t.decline(bp.sent[0], wire.SERVFAIL) else bp.t.answer(bp.sent[1], a6[0..1]);
            std.debug.assert(out.eqlSlices(NOTHING));
        }
        assertOne(bp.t.answer(bp.t.sentOne(), a4[0..1]), "1::1/2, 1.1.1.1/1");
    }
}

pub fn testEachNameOfASearchStartsOver(allocator: std.mem.Allocator) {
    let bp = both(machine.resolvConf(allocator, "nameserver 10.0.0.1 10.0.0.2\nsearch s"), "h");
    * = bp.t.decline(bp.sent[0], wire.REFUSED);
    * = bp.t.decline(bp.sent[1], wire.NXDOMAIN);
    * = bp.t.decline(bp.t.sentOne(), wire.NXDOMAIN);
    const next = bp.t.sentExactly(2);
    defer { next[0].~init(); next[1].~init(); }
    assertEqBuf(next[0].question(allocator), "h A");
    assertEqBuf(bp.t.serverOf(next[0]), FIRST);
    * = bp.t.decline(next[1], wire.REFUSED);
    const a4: [1]ByteBuf = [ wire.address("1.1.1.1", 1) ];
    defer a4[0].~init();
    assertOne(bp.t.answer(next[0], a4[0..1]), "1.1.1.1/1");
}

pub fn testLateErrorResponse(allocator: std.mem.Allocator) {
    const bools: [2]bool = [ true, false ];
    for (late_is_first of bools) {
        let t = machine.resolvConf(allocator, "nameserver 10.0.0.1 10.0.0.2\noptions use-vc").start();
        * = t.lookup("a.test", .inet);
        const late = t.sentOne();
        * = t.wait(2000);
        const next = t.sentOne();
        if (late_is_first) {
            std.debug.assert(t.decline(late, wire.REFUSED).eqlSlices(NOTHING));
            let s = t.sent();
            std.debug.assert(s.items.len == 0);
            s.deinit();
            assertOne(t.decline(next, wire.NOTIMP), "ENOTIMP");
        } else {
            std.debug.assert(t.decline(next, wire.NOTIMP).eqlSlices(NOTHING));
            assertOne(t.decline(late, wire.REFUSED), "EREFUSED");
        }
        std.debug.assert(t.isIdle());
    }
}

pub fn testNewServersResetRcodeFailover(allocator: std.mem.Allocator) {
    let t = machine.twoServers(allocator).start();
    * = t.lookup("a.test", .inet);
    * = t.decline(t.sentOne(), wire.REFUSED);
    const next = t.sentOne();
    const new_srvs: [2][]const u8 = [ "10.0.0.3:53", SECOND ];
    * = t.setServers(new_srvs[0..2]);
    std.debug.assert(t.decline(next, wire.REFUSED).eqlSlices(NOTHING));
    assertEqBuf(t.serverOf(t.sentOne()), "10.0.0.3:53");
}
