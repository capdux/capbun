// Source: bun-v1.5.0 src/dns/client/tests/client/config.rs | Eco: standalone

import lookup_mod from "../../lookup.cp";
import message from "../../message.cp";
import system_mod from "../../system.cp";
import machine from "./machine.cp";
import wire from "./wire.cp";

const ByteBuf = system_mod.ByteBuf;
const EnvVar = machine.EnvVar;
const Family = lookup_mod.Family;
const HOSTS = machine.HOSTS;
const NOTHING = machine.NOTHING;
const NSSWITCH = machine.NSSWITCH;
const RESOLV_CONF = machine.RESOLV_CONF;
const Sent = machine.Sent;
const Setup = machine.Setup;
const StringList = machine.StringList;
const Test = machine.Test;
const Variable = system_mod.Variable;

fn assertEqBuf(actual: ByteBuf, expected: []const u8) { std.debug.assert(std.mem.eql(u8, actual.asSlice(), expected)); }
fn assertOne(list: StringList, expected: []const u8) { const a: [1][]const u8 = [ expected ]; std.debug.assert(list.eqlSlices(a[0..1])); }

fn servers(allocator: std.mem.Allocator, text: []const u8): ByteBuf {
    let t = machine.resolvConf(allocator, text).start();
    return t.servers().join(" ");
}

/// The names that a lookup of `host` asks for if none exists.
pub fn searched(allocator: std.mem.Allocator, move setup: Setup, host: []const u8): ByteBuf {
    let t = setup.start();
    let answers = t.lookup(host, .inet);
    let asked = StringList.init(allocator);
    while (answers.isEmpty()) {
        answers.~init();
        const query = t.sentOne();
        const q = query.question(allocator);
        const qs = q.asSlice();
        std.debug.assert(std.mem.endsWith(u8, qs, " A"));
        asked.pushSlice(qs[0 .. qs.len - 2]);
        answers = t.decline(query, wire.NXDOMAIN);
    }
    return asked.join(" ");
}

fn searchList(allocator: std.mem.Allocator, text: []const u8): ByteBuf {
    return searched(allocator, machine.resolvConf(allocator, text), "h");
}

/// Where a lookup looks: `d` for DNS and `f` for the hosts file.
fn sources(move setup: Setup): ByteBuf {
    let t = setup.file(HOSTS, "").start();
    let order = ByteBuf.init();
    const answers = t.lookup("a.test", .inet);
    const reads = t.world().hosts_reads;
    if (reads > 0) order.push('f');
    if (answers.isEmpty()) {
        * = t.decline(t.sentOne(), wire.NXDOMAIN);
        order.push('d');
        if (t.world().hosts_reads > reads) order.push('f');
    }
    return move order;
}

fn firstTimeout(move setup: Setup): u64 {
    let t = setup.start();
    * = t.ask("a.test");
    return t.waitForTimeout();
}

const DEFAULT: []const u8 = "127.0.0.1:53";
const OLD: []const u8 = "1.1.1.1:53";
const NEW: []const u8 = "2.2.2.2:53";

pub fn testDefaults(allocator: std.mem.Allocator) {
    let t = Setup.init(allocator).start();
    assertOne(t.servers(), DEFAULT);
    assertEqBuf(searched(allocator, Setup.init(allocator), "h"), "h");
    assertEqBuf(sources(Setup.init(allocator)), "fd");
    std.debug.assert(firstTimeout(Setup.init(allocator)) == 2000);
}

pub fn testFilesThatCannotBeRead(allocator: std.mem.Allocator) {
    let setup1 = machine.resolvConf(allocator, "nameserver 1.1.1.1").file(NSSWITCH, "");
    setup1.world.clearFileContent(NSSWITCH);
    let t1 = setup1.start();
    assertOne(t1.servers(), "1.1.1.1:53");

    let setup2 = machine.resolvConf(allocator, "").file(NSSWITCH, "hosts: dns");
    setup2.world.clearFileContent(RESOLV_CONF);
    assertEqBuf(sources(move setup2), "d");
}

struct StrPair { input: []const u8, expected: []const u8 }

pub fn testNameserver(allocator: std.mem.Allocator) {
    const valid: [17]StrPair = [
        StrPair{ input: "1.2.3.4", expected: "1.2.3.4:53" },
        StrPair{ input: "1.2.3.4:54", expected: "1.2.3.4:54" },
        StrPair{ input: "1.2.3.4:0", expected: "1.2.3.4:53" },
        StrPair{ input: "[1.2.3.4]", expected: "1.2.3.4:53" },
        StrPair{ input: "[1.2.3.4]:65535", expected: "1.2.3.4:65535" },
        StrPair{ input: "1::2", expected: "[1::2]:53" },
        StrPair{ input: "1::2:54", expected: "[1::2:54]:53" },
        StrPair{ input: "[1::2]", expected: "[1::2]:53" },
        StrPair{ input: "[1::2]:54", expected: "[1::2]:54" },
        StrPair{ input: "fe80::1%eth0", expected: "[fe80::1%7]:53" },
        StrPair{ input: "fe80::1%9", expected: "[fe80::1%9]:53" },
        StrPair{ input: "[fe80::1]:54%eth0", expected: "[fe80::1%7]:54" },
        StrPair{ input: "1::2%eth0", expected: "[1::2]:53" },
        StrPair{ input: "1.2.3.4%nothing", expected: "1.2.3.4:53" },
        StrPair{ input: "ff00::1", expected: "[ff00::1]:53" },
        StrPair{ input: "1.1.1.1 2.2.2.2,3.3.3.3\t1.1.1.1\r", expected: "1.1.1.1:53 2.2.2.2:53 3.3.3.3:53" },
        StrPair{ input: "x 1.1.1.1", expected: "1.1.1.1:53" },
    ];
    for (p of valid) {
        let cfg = ByteBuf.fromSlice("nameserver ");
        cfg.extendFromSlice(p.input);
        assertEqBuf(servers(allocator, cfg.asSlice()), p.expected);
    }
    const invalid: [23][]const u8 = [
        "", "x", "1.2.3", "1.2.3.4.5", "1.2.3.04", "1.2.3.4/8", "1.2.3.4:", "1.2.3.4:x",
        "1.2.3.4:+1", "1.2.3.4:65536", "x:53", "[", "[1::2", "[1::2]x", "[1::2]:", "[x]:53",
        "fe80::1", "fe80::1%", "fe80::1%0", "fe80::1%nothing", "febf::1", "fec0::1", "feff::1%eth0",
    ];
    for (value of invalid) {
        let cfg = ByteBuf.fromSlice("nameserver ");
        cfg.extendFromSlice(value);
        assertEqBuf(servers(allocator, cfg.asSlice()), DEFAULT);
    }
}

pub fn testLines(allocator: std.mem.Allocator) {
    const text = "# nameserver 1.1.1.1\n; nameserver 2.2.2.2\n\n\x00\xff\nunknown 3.3.3.3\n\t nameserver\t4.4.4.4 # 5.5.5.5\r\nnameserver 6.6.6.6;7.7.7.7\nnameserver8.8.8.8\nNameserver 9.9.9.9\nnameserver";
    assertEqBuf(servers(allocator, text), "4.4.4.4:53 6.6.6.6:53");
}

pub fn testSearch(allocator: std.mem.Allocator) {
    const cases: [10]StrPair = [
        StrPair{ input: "search a b.c", expected: "h.a h.b.c h" },
        StrPair{ input: "search\ta,b\tA , B.", expected: "h.a h.b h.b h" },
        StrPair{ input: "search a\rb\x0bc\x0cd", expected: "h.a h.b h.c h.d h" },
        StrPair{ input: "search a\nsearch b", expected: "h.b h" },
        StrPair{ input: "search a\nsearch\nsearch ,\nsearch !", expected: "h.a h" },
        StrPair{ input: "search a! .b c..d \xc3\xa9 e", expected: "h.b h.e h" },
        StrPair{ input: "search . a", expected: "h h.a h" },
        StrPair{ input: "domain a b", expected: "h.a h" },
        StrPair{ input: "domain a\nsearch b c", expected: "h.b h.c h" },
        StrPair{ input: "search b c\ndomain a", expected: "h.b h.c h" },
    ];
    for (c of cases) assertEqBuf(searchList(allocator, c.input), c.expected);
    let cfg = ByteBuf.fromSlice("search");
    let exp = ByteBuf.init();
    let idx: usize = 0;
    while (idx < 200) : (idx += 1) {
        let buf: [16]u8 = undefined;
        const d = std.fmt.bufPrint(buf[0..], "d{d}", .{ idx }) catch "";
        cfg.push(' ');
        cfg.extendFromSlice(d);
        if (idx > 0) exp.push(' ');
        exp.extendFromSlice("h.");
        exp.extendFromSlice(d);
    }
    exp.extendFromSlice(" h");
    assertEqBuf(searchList(allocator, cfg.asSlice()), exp.asSlice());
}

struct HostnameCase { text: []const u8, hostname: []const u8, expected: []const u8 }

pub fn testDomainOfThisMachine(allocator: std.mem.Allocator) {
    const cases: [4]HostnameCase = [
        HostnameCase{ text: "", hostname: "me.a.b", expected: "h.a.b h" },
        HostnameCase{ text: "", hostname: "me", expected: "h" },
        HostnameCase{ text: "", hostname: "me.", expected: "h" },
        HostnameCase{ text: "search c", hostname: "me.a.b", expected: "h.c h" },
    ];
    for (c of cases) {
        let setup = machine.resolvConf(allocator, c.text);
        setup.world.hostname = c.hostname;
        assertEqBuf(searched(allocator, move setup, "h"), c.expected);
    }
}

fn assertNdots(allocator: std.mem.Allocator, options: []const u8, exp0: []const u8, exp1: []const u8) {
    let text = ByteBuf.fromSlice("search s\noptions ");
    text.extendFromSlice(options);
    assertEqBuf(searched(allocator, machine.resolvConf(allocator, text.asSlice()), "h"), exp0);
    assertEqBuf(searched(allocator, machine.resolvConf(allocator, text.asSlice()), "h.i"), exp1);
}

pub fn testNdots(allocator: std.mem.Allocator) {
    assertNdots(allocator, "ndots:0", "h h.s", "h.i h.i.s");
    assertNdots(allocator, "ndots:2", "h.s h", "h.i.s h.i");
    const spaces: [5]u8 = [ ' ', '\t', '\r', '\x0b', '\x0c' ];
    for (sp of spaces) {
        let opts = ByteBuf.fromSlice("ndots:0 x");
        opts.push(sp);
        opts.extendFromSlice("ndots:2");
        assertNdots(allocator, opts.asSlice(), "h.s h", "h.i.s h.i");
    }
    const ignored: [7][]const u8 = [ "", "ndots", "ndots:", "ndots:x", "ndots:-1", "ndots:4294967296", "x:2" ];
    for (ig of ignored) assertNdots(allocator, ig, "h.s h", "h.i h.i.s");
}

struct TimeoutCase { option: []const u8, expected: u64 }

pub fn testTimeout(allocator: std.mem.Allocator) {
    const cases: [7]TimeoutCase = [
        TimeoutCase{ option: "timeout:1", expected: 1000 },
        TimeoutCase{ option: "retrans:3", expected: 3000 },
        TimeoutCase{ option: "timeout:30", expected: 30000 },
        TimeoutCase{ option: "timeout:31", expected: 30000 },
        TimeoutCase{ option: "timeout:4294967295", expected: 30000 },
        TimeoutCase{ option: "timeout:0", expected: 2000 },
        TimeoutCase{ option: "timeout", expected: 2000 },
    ];
    for (c of cases) {
        let cfg = ByteBuf.fromSlice("options ");
        cfg.extendFromSlice(c.option);
        let t = machine.resolvConf(allocator, cfg.asSlice()).tries(1).start();
        * = t.ask("a.test");
        let ms: u64 = 1;
        while (t.wait(1).isEmpty()) : (ms += 1) {}
        std.debug.assert(ms == c.expected);
    }
}

pub fn testUseVc(allocator: std.mem.Allocator) {
    const opts: [2][]const u8 = [ "use-vc", "usevc" ];
    for (opt of opts) {
        let cfg = ByteBuf.fromSlice("options ");
        cfg.extendFromSlice(opt);
        let t = machine.resolvConf(allocator, cfg.asSlice()).start();
        const q = t.ask("a.test");
        std.debug.assert(t.transportOf(q) == .tcp);
    }
}

pub fn testOrderOfSources(allocator: std.mem.Allocator) {
    const cases: [8]StrPair = [
        StrPair{ input: "hosts: files", expected: "f" },
        StrPair{ input: "hosts:dns dns", expected: "d" },
        StrPair{ input: " hosts\t:\tDNS [NOTFOUND=return] mdns Files dns", expected: "df" },
        StrPair{ input: "hosts: resolve [!UNAVAIL=return] dns files", expected: "fd" },
        StrPair{ input: "hosts: resolve", expected: "fd" },
        StrPair{ input: "hosts: files # dns", expected: "fd" },
        StrPair{ input: "hosts: dns\nhosts: files\nhosts: ldap", expected: "f" },
        StrPair{ input: "# hosts: dns\nnetworks: dns\nhosts dns\nhosts:", expected: "fd" },
    ];
    for (c of cases) assertEqBuf(sources(Setup.init(allocator).file(NSSWITCH, c.input)), c.expected);
}

fn withEnv(allocator: std.mem.Allocator, variable: Variable, value: []const u8): Setup {
    let setup = machine.resolvConf(allocator, "nameserver 1.1.1.1\nsearch a b\noptions timeout:3");
    setup.variables.append(EnvVar{ variable: variable, value: value }) catch @panic("OOM");
    return move setup;
}

pub fn testEnvironment(allocator: std.mem.Allocator) {
    const domains_list: [2][]const u8 = [ "c d", "c\nd" ];
    for (dom of domains_list) assertEqBuf(searched(allocator, withEnv(allocator, .local_domain, dom), "h"), "h.c h.d h");
    const opts_list: [2][]const u8 = [ "ndots:0", "x\nndots:0" ];
    for (opt of opts_list) assertEqBuf(searched(allocator, withEnv(allocator, .res_options, opt), "h"), "h h.a h.b");
    std.debug.assert(firstTimeout(withEnv(allocator, .res_options, "timeout:4")) == 4000);
    const vars: [2]Variable = [ .local_domain, .res_options ];
    const nothings: [2][]const u8 = [ "", " " ];
    for (v of vars) {
        for (n of nothings) {
            assertEqBuf(searched(allocator, withEnv(allocator, v, n), "h"), "h.a h.b h");
            let t = withEnv(allocator, v, n).start();
            assertOne(t.servers(), "1.1.1.1:53");
        }
    }
}

pub fn testReadOnce(allocator: std.mem.Allocator) {
    let t = machine.resolvConf(allocator, "nameserver 1.1.1.1").start();
    t.world().write(RESOLV_CONF, "nameserver 2.2.2.2");
    std.debug.assert(t.lookup("a.test", .inet).eqlSlices(NOTHING));
    assertEqBuf(t.serverOf(t.sentOne()), "1.1.1.1:53");
}

struct NetworkChange { t: Test, query: Sent, ~init() { _.query.~init(); _.t.~init(); } }

/// The machine has moved, and a query is on its way to the old server.
fn afterNetworkChange(allocator: std.mem.Allocator): NetworkChange {
    let t = machine.resolvConf(allocator, "nameserver 1.1.1.1").tries(1).start();
    t.world().write(RESOLV_CONF, "nameserver 2.2.2.2");
    const query = t.ask("a.test");
    return NetworkChange{ t: move t, query: move query };
}

fn serverOfNewQuery(t: *Test): ByteBuf { return t.serverOf(t.ask("next.test")); }

struct RcodeReloadCase { code: u16, expected: []const u8 }

pub fn testReloadAfterAFailedQuery(allocator: std.mem.Allocator) {
    let nc1 = afterNetworkChange(allocator);
    assertOne(nc1.t.wait(2000), "ETIMEOUT");
    assertOne(nc1.t.servers(), OLD);
    assertEqBuf(serverOfNewQuery(*nc1.t), NEW);

    let nc2 = afterNetworkChange(allocator);
    assertOne(nc2.t.processError(nc2.query.socket), "ECONNREFUSED");
    assertEqBuf(serverOfNewQuery(*nc2.t), NEW);

    const cases: [4]RcodeReloadCase = [
        RcodeReloadCase{ code: wire.REFUSED, expected: NEW },
        RcodeReloadCase{ code: wire.SERVFAIL, expected: OLD },
        RcodeReloadCase{ code: wire.NXDOMAIN, expected: OLD },
        RcodeReloadCase{ code: 0, expected: OLD },
    ];
    for (c of cases) {
        let nc = afterNetworkChange(allocator);
        * = nc.t.decline(nc.query, c.code);
        assertEqBuf(serverOfNewQuery(*nc.t), c.expected);
    }

    let nc3 = afterNetworkChange(allocator);
    const bad: [1]ByteBuf = [ wire.record(wire.A, 1, "") ];
    defer bad[0].~init();
    assertOne(nc3.t.answer(nc3.query, bad[0..1]), "EBADRESP");
    assertEqBuf(serverOfNewQuery(*nc3.t), OLD);
}

pub fn testReloadForEachKindOfRequest(allocator: std.mem.Allocator) {
    let kind: usize = 0;
    while (kind < 3) : (kind += 1) {
        let nc = afterNetworkChange(allocator);
        * = nc.t.decline(nc.query, wire.REFUSED);
        const ans = if (kind == 0) nc.t.lookup("b.test", .inet)
            else if (kind == 1) nc.t.reverse("3.3.3.3")
            else nc.t.nameInfo("3.3.3.3", 1);
        std.debug.assert(ans.eqlSlices(NOTHING));
        assertEqBuf(nc.t.serverOf(nc.t.sentOne()), NEW);
    }
}

pub fn testNoReloadAfterAnAnswerOrSetServers(allocator: std.mem.Allocator) {
    let nc1 = afterNetworkChange(allocator);
    const other = nc1.t.ask("b.test");
    * = nc1.t.decline(nc1.query, wire.REFUSED);
    * = nc1.t.decline(other, wire.NXDOMAIN);
    assertEqBuf(serverOfNewQuery(*nc1.t), OLD);

    let nc2 = afterNetworkChange(allocator);
    const old_list: [1][]const u8 = [ OLD ];
    * = nc2.t.setServers(old_list[0..1]);
    * = nc2.t.decline(nc2.query, wire.REFUSED);
    assertEqBuf(serverOfNewQuery(*nc2.t), OLD);
}

pub fn testReloadWithoutNameserverKeepsTheServers(allocator: std.mem.Allocator) {
    let nc = afterNetworkChange(allocator);
    nc.t.world().write(RESOLV_CONF, "");
    * = nc.t.decline(nc.query, wire.REFUSED);
    assertEqBuf(serverOfNewQuery(*nc.t), OLD);
    std.debug.assert(!nc.t.client.usesDefaultServerFor("a.test"));
}

pub fn testReloadInterval(allocator: std.mem.Allocator) {
    let nc = afterNetworkChange(allocator);
    * = nc.t.decline(nc.query, wire.REFUSED);
    const q1 = nc.t.ask("b.test");
    nc.t.world().write(RESOLV_CONF, "nameserver 1.1.1.1");
    * = nc.t.decline(q1, wire.REFUSED);
    * = nc.t.wait(4999);
    const q2 = nc.t.ask("c.test");
    assertEqBuf(nc.t.serverOf(q2), NEW);
    * = nc.t.decline(q2, wire.REFUSED);
    * = nc.t.wait(1);
    assertEqBuf(serverOfNewQuery(*nc.t), OLD);
}

pub fn testNoReloadIntervalWithoutNameserver(allocator: std.mem.Allocator) {
    let t = Setup.init(allocator).start();
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        const q = t.ask("a.test");
        assertEqBuf(t.serverOf(q), DEFAULT);
        * = t.decline(q, wire.REFUSED);
    }
    t.world().write(RESOLV_CONF, "nameserver 1.1.1.1");
    assertEqBuf(serverOfNewQuery(*t), OLD);
}

pub fn testReloadCoversAllSettings(allocator: std.mem.Allocator) {
    let t = machine.resolvConf(allocator, "search s").timeout(3000).start();
    t.world().write(RESOLV_CONF, "search t\noptions use-vc timeout:1");
    t.world().write(NSSWITCH, "hosts: dns");
    t.world().write(HOSTS, "1.1.1.1 h");
    * = t.decline(t.ask("a.test"), wire.REFUSED);
    std.debug.assert(t.lookup("h", .inet).eqlSlices(NOTHING));
    const q2 = t.sentOne();
    assertEqBuf(q2.question(allocator), "h.t A");
    std.debug.assert(t.transportOf(q2) == .tcp);
    std.debug.assert(t.waitForTimeout() == 3000);
}

struct BoolTextCase { text: []const u8, flag: bool }

pub fn testOutstandingQueriesFollowTheNewServers(allocator: std.mem.Allocator) {
    const cases: [2]BoolTextCase = [
        BoolTextCase{ text: "nameserver 2.2.2.2", flag: true },
        BoolTextCase{ text: "nameserver 2.2.2.2\nnameserver 1.1.1.1", flag: false },
    ];
    for (c of cases) {
        let t = machine.resolvConf(allocator, "nameserver 1.1.1.1").start();
        const refused = t.ask("a.test");
        * = t.ask("b.test");
        t.world().write(RESOLV_CONF, c.text);
        * = t.decline(refused, wire.REFUSED);
        std.debug.assert(t.resolve(.a, "c.test").eqlSlices(NOTHING));
        let sent = t.sent();
        defer { for (*s of sent.items) s.~init(); sent.deinit(); }
        const expected_len: usize = 1 + (if (c.flag) @as(usize, 1) else @as(usize, 0));
        std.debug.assert(sent.items.len == expected_len);
        for (s of sent.items) assertEqBuf(t.serverOf(s), NEW);
    }
}

pub fn testReloadKeepsTheCacheUnlessTheServersChange(allocator: std.mem.Allocator) {
    const cases: [5]BoolTextCase = [
        BoolTextCase{ text: "nameserver 1.1.1.1\nnameserver fe80::1%eth0", flag: true },
        BoolTextCase{ text: "nameserver fe80::1%7\nnameserver 1.1.1.1", flag: true },
        BoolTextCase{ text: "nameserver 1.1.1.1\nnameserver fe80::1%8", flag: false },
        BoolTextCase{ text: "nameserver 1.1.1.1", flag: false },
        BoolTextCase{ text: "nameserver 1.1.1.1 fe80::1%7 2.2.2.2", flag: false },
    ];
    for (c of cases) {
        let t = machine.resolvConf(allocator, "nameserver 1.1.1.1\nnameserver fe80::1%eth0").start();
        const kept = t.ask("a.test");
        const refused = t.ask("b.test");
        const addr: [1]ByteBuf = [ wire.address("3.3.3.3", 60) ];
        defer addr[0].~init();
        * = t.answer(kept, addr[0..1]);
        * = t.decline(refused, wire.REFUSED);
        t.world().write(RESOLV_CONF, c.text);
        const expected_len: usize = if (c.flag) 1 else 0;
        std.debug.assert(t.resolve(.a, "a.test").len() == expected_len);
    }
}

fn usesDefault(move setup: Setup): bool {
    let t = setup.start();
    return t.client.usesDefaultServerFor("a.test");
}

pub fn testNoNameserver(allocator: std.mem.Allocator) {
    std.debug.assert(usesDefault(Setup.init(allocator)) && usesDefault(machine.resolvConf(allocator, "search s")));
    std.debug.assert(!usesDefault(machine.resolvConf(allocator, "nameserver 127.0.0.1")));
    const needs_none: [3][]const u8 = [ "1.2.3.4", "1.2", "a.onion" ];
    for (host of needs_none) {
        let t = Setup.init(allocator).start();
        std.debug.assert(!t.client.usesDefaultServerFor(host));
    }

    let t1 = Setup.init(allocator).start();
    const def_list: [1][]const u8 = [ DEFAULT ];
    * = t1.setServers(def_list[0..1]);
    std.debug.assert(!t1.client.usesDefaultServerFor("a.test"));

    let t2 = Setup.init(allocator).start();
    const q1 = t2.ask("a.test");
    t2.world().write(RESOLV_CONF, "nameserver 1.1.1.1");
    * = t2.decline(q1, wire.REFUSED);
    * = t2.ask("a.test");
    std.debug.assert(!t2.client.usesDefaultServerFor("a.test"));
}
