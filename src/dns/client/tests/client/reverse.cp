// Source: bun-v1.5.0 src/dns/client/tests/client/reverse.rs | Eco: standalone
import machine from "./machine.cp";
import wire from "./wire.cp";

const HOSTS = machine.HOSTS; const NOTHING = machine.NOTHING; const NSSWITCH = machine.NSSWITCH; const ByteBuf = wire.ByteBuf;
struct QCase { ip: []const u8, expected: []const u8 }
struct LastCase { code: u16, answers: []const ByteBuf, err_name: []const u8 }
struct IpCase { ip: []const u8, names: []const u8, host: []const u8, is_err: bool }

fn ptr(host: []const u8): ByteBuf { return wire.record(wire.PTR, 60, host); }
fn eqStr(a: []const u8, b: []const u8) { if (!std.mem.eql(u8, a, b)) @panic("reverse mismatch"); }
fn eqList(a: []const ByteBuf, b: []const []const u8) {
    if (a.len != b.len) @panic("reverse len mismatch");
    let i: usize = 0; while (i < a.len) : (i += 1) eqStr(a[i].asSlice(), b[i]);
}
fn eqOne(a: []const ByteBuf, b: []const u8) { const e: [1][]const u8 = [b]; eqList(a, e[0..]); }

pub fn testQuestions() {
    const cases: [2]QCase = [
        QCase{ ip: "1.20.0.255", expected: "255.0.20.1.in-addr.arpa PTR" },
        QCase{ ip: "123:4567:89ab:cdef::10", expected: "0.1.0.0.0.0.0.0.0.0.0.0.0.0.0.0.f.e.d.c.b.a.9.8.7.6.5.4.3.2.1.0.ip6.arpa PTR" },
    ];
    for (c of cases) {
        let t = machine.oneServer().start();
        eqList(t.reverse(c.ip).asSlice(), NOTHING[0..]);
        eqList(t.nameInfo(c.ip, 1).asSlice(), NOTHING[0..]);
        eqStr(t.sentOne().question().asSlice(), c.expected);
    }
}

pub fn testNames() {
    const odd: [5][]const u8 = ["a b", "a.b", "a/b", "*", ""];
    let recs: [8]ByteBuf = [
        wire.record(wire.CNAME, 60, wire.name("0/25.test").asSlice()),
        ptr(wire.name("a.test").asSlice()), ptr(wire.name("b.test").asSlice()),
        ByteBuf.init(), ByteBuf.init(), ByteBuf.init(), ByteBuf.init(), ByteBuf.init(),
    ];
    let i: usize = 0;
    while (i < odd.len) : (i += 1) { const s: [1][]const u8 = [odd[i]]; recs[3 + i] = ptr(wire.labels(s[0..]).asSlice()); }
    let t = machine.oneServer().start();
    * = t.reverse("1.1.1.1");
    eqOne(t.answer(t.sentOne(), recs[0..]).asSlice(), "a.test, b.test");
    eqOne(t.nameInfo("1.1.1.1", 80).asSlice(), "2: b.test, http");
    eqOne(t.nameInfo("1.1.1.1", 65535).asSlice(), "3: b.test, 65535");
    eqOne(t.nameInfo("1.1.1.1", 0).asSlice(), "4: b.test, -");
}

pub fn testHostsFileFirst() {
    let t = machine.oneServer().file(HOSTS, "1.1.1.1 a b c").start();
    eqOne(t.reverse("1.1.1.1").asSlice(), "b, c");
    eqOne(t.nameInfo("1.1.1.1", 1).asSlice(), "2: a, 1");
    eqList(t.reverse("2.2.2.2").asSlice(), NOTHING[0..]);
}

pub fn testHostsFileLast() {
    const unusable: [1]ByteBuf = [ptr(wire.name("-a").asSlice())];
    const alias: [1]ByteBuf = [wire.record(wire.CNAME, 60, wire.name("c.test").asSlice())];
    let empty: [0]ByteBuf = undefined;
    const cases: [6]LastCase = [
        LastCase{ code: 0, answers: empty[0..0], err_name: "ENOTFOUND" },
        LastCase{ code: 0, answers: unusable[0..], err_name: "ENOTFOUND" },
        LastCase{ code: 0, answers: alias[0..], err_name: "ENODATA" },
        LastCase{ code: wire.NXDOMAIN, answers: empty[0..0], err_name: "ENOTFOUND" },
        LastCase{ code: wire.NXDOMAIN, answers: alias[0..], err_name: "ENOTFOUND" },
        LastCase{ code: wire.SERVFAIL, answers: empty[0..0], err_name: "ENOTFOUND" },
    ];
    const ips: [2]IpCase = [
        IpCase{ ip: "1.1.1.1", names: "b", host: "a, 1", is_err: false },
        IpCase{ ip: "2.2.2.2", names: "", host: "", is_err: true },
    ];
    for (c of cases) {
        for (ic of ips) {
            let t = machine.oneServer().file(NSSWITCH, "hosts: dns files").file(HOSTS, "1.1.1.1 a b").start();
            * = t.reverse(ic.ip); * = t.nameInfo(ic.ip, 1);
            const q = t.sentOne();
            const rep = wire.reply(q.bytes.asSlice(), c.code, c.answers, empty[0..0], empty[0..0]);
            let fmt_buf: [64]u8 = undefined;
            const host_str = std.fmt.bufPrint(fmt_buf[0..], "2: {s}", .{ if (ic.is_err) c.err_name else ic.host }) catch unreachable;
            const exp: [2][]const u8 = [if (ic.is_err) c.err_name else ic.names, host_str];
            eqList(t.deliver(q, rep.asSlice()).asSlice(), exp[0..]);
        }
    }
}

pub fn testNoReply() {
    let t = machine.oneServer().tries(2).start();
    * = t.reverse("1.1.1.1");
    eqList(t.wait(2000).asSlice(), NOTHING[0..]);
    eqOne(t.wait(4000).asSlice(), "ENOTFOUND");
}
