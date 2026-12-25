// Source: bun-v1.5.0 src/dns/client/tests/client/cache.rs | Eco: standalone
import dns_client from "../../lib.cp";
import system from "../../system.cp";
import machine from "./machine.cp";
import servers from "./servers.cp";
import wire from "./wire.cp";

const Family = dns_client.Family; const RecordType = dns_client.RecordType;
const ByteBuf = system.ByteBuf; const IpAddr = system.IpAddr;
const NOTHING = machine.NOTHING; const Test = machine.Test; const LUCK = servers.LUCK;

struct TtlCase { ttl: u32, expected: u64 }
struct SleepCase { request: usize, wall_clock_age: i64, left: usize }

fn eqStr(a: []const u8, b: []const u8) { if (!std.mem.eql(u8, a, b)) @panic("cache mismatch"); }
fn eqList(a: []const ByteBuf, b: []const []const u8) {
    if (a.len != b.len) @panic("cache list len");
    let i: usize = 0;
    while (i < a.len) : (i += 1) eqStr(a[i].asSlice(), b[i]);
}
fn eqOne(a: []const ByteBuf, b: []const u8) { const e: [1][]const u8 = [b]; eqList(a, e[0..]); }

fn isCached(t: *Test, name: []const u8): bool {
    const cached = !t.resolve(.a, name).isEmpty();
    * = t.client.cancel(); * = t.sent();
    return cached;
}

/// For how many seconds a reply makes a query unnecessary.
fn lifetime(flags: u16, answers: []const ByteBuf, authorities: []const ByteBuf, rest: []const ByteBuf): u64 {
    let t = machine.oneServer().start();
    const query = t.ask("a.test");
    const rep = wire.reply(query.bytes.asSlice(), flags, answers, authorities, rest);
    if (t.deliver(query, rep.asSlice()).len() != 1) @panic("expected 1 reply");
    let seconds: u64 = 0;
    while (isCached(*t, "a.test")) { * = t.wait(1000); seconds += 1; }
    return seconds;
}

pub fn testRepliesAge() {
    let t = machine.oneServer().start();
    const query = t.ask("a.test");
    const ans: [2]ByteBuf = [wire.address("1.1.1.1", 60), wire.address("2.2.2.2", 90)];
    * = t.answer(query, ans[0..]);
    eqOne(t.resolve(.a, "a.test").asSlice(), "2: 1.1.1.1/60, 2.2.2.2/90");
    * = t.wait(59_999);
    eqOne(t.resolve(.a, "A.tEsT.").asSlice(), "3: 1.1.1.1/1, 2.2.2.2/31");
    eqOne(t.lookup("a.test", .inet).asSlice(), "4: 1.1.1.1/1, 2.2.2.2/31");
    eqList(t.resolve(.aaaa, "a.test").asSlice(), NOTHING[0..]);
    eqList(t.resolve(.a, "b.test").asSlice(), NOTHING[0..]);
    * = t.wait(1);
    if (isCached(*t, "a.test")) @panic("expected expired");
}

pub fn testPositive() {
    let empty: [0]ByteBuf = undefined;
    const alias = wire.record(wire.CNAME, 5, wire.name("c.test").asSlice());
    const a9: [1]ByteBuf = [wire.address("1.1.1.1", 9)];
    const s1a: [1]ByteBuf = [wire.soa(1, 1)]; const s1b: [1]ByteBuf = [wire.soa(1, 1)];
    if (lifetime(0, a9[0..], s1a[0..], s1b[0..]) != 9) @panic("lifetime 9");
    const p1: [2]ByteBuf = [wire.address("1.1.1.1", 9), alias.clone()];
    const p2: [2]ByteBuf = [wire.address("1.1.1.1", 9), wire.soa(5, 9)];
    if (lifetime(0, p1[0..], empty[0..0], empty[0..0]) != 5) @panic("lifetime 5 alias");
    if (lifetime(0, p2[0..], empty[0..0], empty[0..0]) != 5) @panic("lifetime 5 soa");
    const cases: [4]TtlCase = [
        TtlCase{ ttl: 0, expected: 0 }, TtlCase{ ttl: 1, expected: 1 },
        TtlCase{ ttl: 9999, expected: 3600 }, TtlCase{ ttl: std.math.maxInt(u32), expected: 3600 },
    ];
    for (c of cases) {
        const rec: [1]ByteBuf = [wire.address("1.1.1.1", c.ttl)];
        if (lifetime(0, rec[0..], empty[0..0], empty[0..0]) != c.expected) @panic("ttl clamp");
    }
}

pub fn testNegative() {
    let empty: [0]ByteBuf = undefined;
    const c_name = wire.name("c.test"); const n_name = wire.name("n.test");
    const codes: [2]u16 = [0, wire.NXDOMAIN];
    for (code of codes) {
        const s79: [1]ByteBuf = [wire.soa(7, 9)];
        if (lifetime(code, empty[0..0], s79[0..], empty[0..0]) != 7) @panic("neg soa 7,9");
        const ns_s97: [2]ByteBuf = [wire.record(wire.NS, 1, n_name.asSlice()), wire.soa(9, 7)];
        if (lifetime(code, empty[0..0], ns_s97[0..], empty[0..0]) != 7) @panic("neg ns+soa");
        const al: [1]ByteBuf = [wire.record(wire.CNAME, 5, c_name.asSlice())];
        const s99: [1]ByteBuf = [wire.soa(9, 9)];
        if (lifetime(code, al[0..], s99[0..], empty[0..0]) != 5) @panic("neg cname+soa");
        const sbig: [1]ByteBuf = [wire.soa(9999, 9999)];
        if (lifetime(code, empty[0..0], sbig[0..], empty[0..0]) != 3600) @panic("neg clamp");
        if (lifetime(code, al[0..], empty[0..0], empty[0..0]) != 0) @panic("neg no soa");
        const ns1: [1]ByteBuf = [wire.record(wire.NS, 1, n_name.asSlice())];
        if (lifetime(code, empty[0..0], ns1[0..], s99[0..]) != 0) @panic("neg soa in rest");
        let too_long = ByteBuf.fromSlice(wire.ASKED[0..]);
        const nums: [5]u16 = [wire.NS, wire.IN, 0, 9, 999];
        too_long.extendFromSlice(wire.numbers(nums[0..]).asSlice());
        const bad_auth: [2]ByteBuf = [too_long.clone(), wire.soa(9, 9)];
        if (lifetime(code, empty[0..0], bad_auth[0..], empty[0..0]) != 0) @panic("neg too_long");
        const zeros: [22]u8 = @splat(0);
        let len: usize = 0;
        while (len < 22) : (len += 1) {
            const cut: [1]ByteBuf = [wire.record(wire.SOA, 9, zeros[0..len])];
            if (lifetime(code, empty[0..0], cut[0..], empty[0..0]) != 0) @panic("neg cut soa");
        }
    }
    const a9: [1]ByteBuf = [wire.address("1.1.1.1", 9)];
    if (lifetime(wire.NXDOMAIN, a9[0..], empty[0..0], empty[0..0]) != 0) @panic("nxdomain with ans");
    const err_codes: [3]u16 = [wire.FORMERR, wire.SERVFAIL, wire.REFUSED];
    for (code of err_codes) {
        const s99: [1]ByteBuf = [wire.soa(9, 9)];
        if (lifetime(code, a9[0..], s99[0..], empty[0..0]) != 0) @panic("error rcode cached");
    }
}

pub fn testExpiredReplyMakesWay() {
    const pauses: [2]u64 = [1000, 9000];
    for (ms of pauses) {
        let t = machine.oneServer().start();
        const a1: [1]ByteBuf = [wire.address("1.1.1.1", 1)]; * = t.answer(t.ask("a.test"), a1[0..]);
        * = t.wait(ms);
        const a2: [1]ByteBuf = [wire.address("2.2.2.2", 5)]; * = t.answer(t.ask("a.test"), a2[0..]);
        eqOne(t.resolve(.a, "a.test").asSlice(), "3: 2.2.2.2/5");
    }
}

pub fn testExpiredReplyMakesWayForOneThatTookLonger() {
    let t = machine.oneServer().start();
    * = t.ask("a.test"); * = t.wait(2000);
    const old_q = t.sentOne(); const new_q = t.ask("a.test");
    const a1: [1]ByteBuf = [wire.address("1.1.1.1", 1)]; * = t.answer(new_q, a1[0..]);
    * = t.wait(1000);
    const a2: [1]ByteBuf = [wire.address("2.2.2.2", 60)]; * = t.answer(old_q, a2[0..]);
    eqOne(t.resolve(.a, "a.test").asSlice(), "3: 2.2.2.2/60");
}

pub fn testEachReplyHasItsOwnTime() {
    let t = machine.oneServer().start();
    let idx: u32 = 0;
    while (idx < 400) : (idx += 1) {
        let buf: [32]u8 = undefined;
        const host = std.fmt.bufPrint(buf[0..], "{d}.test", .{ idx }) catch unreachable;
        const ans: [1]ByteBuf = [wire.address("1.1.1.1", 5 + (idx % 2))];
        * = t.answer(t.ask(host), ans[0..]);
    }
    * = t.wait(5000);
    let check: u32 = 0;
    while (check < 400) : (check += 1) {
        let buf: [32]u8 = undefined;
        const host = std.fmt.bufPrint(buf[0..], "{d}.test", .{ check }) catch unreachable;
        if (isCached(*t, host) != ((check % 2) == 1)) @panic("individual ttl mismatch");
    }
}

pub fn testNewServersStartOver() {
    let t = machine.oneServer().start();
    const a1: [1]ByteBuf = [wire.address("1.1.1.1", 9)]; * = t.answer(t.ask("a.test"), a1[0..]);
    const svrs: [1][]const u8 = ["10.0.0.1:53"]; * = t.setServers(svrs[0..]);
    if (isCached(*t, "a.test")) @panic("expected cleared on setServers");
}

pub fn testStartsOverWhenItIsFull() {
    const lens: [2]usize = [64_935, 65_125];
    for (pad_len of lens) {
        let t = machine.oneServer().start();
        let pad_bytes = ByteBuf.init(); pad_bytes.reserveExact(pad_len);
        let z: usize = 0;
        while (z < pad_len) : (z += 1) pad_bytes.push(0);
        const padding = wire.record(wire.HINFO, 3600, pad_bytes.asSlice());
        let idx: u32 = 0;
        while (idx < 300) : (idx += 1) {
            let buf: [32]u8 = undefined;
            const host = std.fmt.bufPrint(buf[0..], "{d}.test", .{ idx }) catch unreachable;
            const ans: [2]ByteBuf = [wire.address("1.1.1.1", 999 - idx), padding.clone()];
            * = t.answer(t.ask(host), ans[0..]);
        }
        let check: u32 = 0;
        while (check < 300) : (check += 1) {
            let buf: [32]u8 = undefined;
            const host = std.fmt.bufPrint(buf[0..], "{d}.test", .{ check }) catch unreachable;
            if (isCached(*t, host) != (check >= 257)) @panic("eviction boundary");
        }
    }
}

pub fn testReplyToAProbeIsNotKept() {
    let t = servers.afterAFailure(5000);
    t.world().pushRandom(LUCK);
    * = t.resolve(.a, "b.test");
    const pair = t.sentExactly(2);
    const a1: [1]ByteBuf = [wire.address("1.1.1.1", 9)];
    eqList(t.answer(pair[1], a1[0..]).asSlice(), NOTHING[0..]);
    eqList(t.resolve(.a, "b.test").asSlice(), NOTHING[0..]);
    const a2: [1]ByteBuf = [wire.address("2.2.2.2", 9)];
    const exp1: [2][]const u8 = ["2: 2.2.2.2/9", "3: 2.2.2.2/9"];
    eqList(t.answer(pair[0], a2[0..]).asSlice(), exp1[0..]);
    eqOne(t.resolve(.a, "b.test").asSlice(), "4: 2.2.2.2/9");
}

pub fn testNewLocalAddressEmptiesTheCache() {
    let t = machine.oneServer().start();
    const a1: [1]ByteBuf = [wire.address("1.1.1.1", 9)]; * = t.answer(t.ask("a.test"), a1[0..]);
    const local_ip: IpAddr = .v4([10, 0, 0, 9]);
    t.client.setLocalIp(local_ip);
    if (isCached(*t, "a.test")) @panic("expected cleared on setLocalIp");
}

pub fn testRepliesAgeWhileTheMachineSleeps() {
    let t = machine.oneServer().start();
    const a1: [1]ByteBuf = [wire.address("1.1.1.1", 60)]; * = t.answer(t.ask("a.test"), a1[0..]);
    * = t.wait(5000);
    const cases: [5]SleepCase = [
        SleepCase{ request: 2, wall_clock_age: std.math.minInt(i64), left: 55 },
        SleepCase{ request: 3, wall_clock_age: -99, left: 55 },
        SleepCase{ request: 4, wall_clock_age: 6, left: 55 },
        SleepCase{ request: 5, wall_clock_age: 7, left: 54 },
        SleepCase{ request: 6, wall_clock_age: 60, left: 1 },
    ];
    for (c of cases) {
        t.world().wall_clock = c.wall_clock_age +| 10;
        let buf: [64]u8 = undefined;
        const exp_s = std.fmt.bufPrint(buf[0..], "{d}: 1.1.1.1/{d}", .{ c.request, c.left }) catch unreachable;
        eqOne(t.resolve(.a, "a.test").asSlice(), exp_s);
    }
    const clocks: [2]i64 = [71, std.math.maxInt(i64)];
    for (wc of clocks) {
        t.world().wall_clock = wc;
        const a2: [1]ByteBuf = [wire.address("2.2.2.2", 60)]; * = t.answer(t.ask("a.test"), a2[0..]);
        if (!isCached(*t, "a.test")) @panic("expected cached after sleep");
    }
    * = t.wait(59_000);
    if (!isCached(*t, "a.test")) @panic("expected cached at 59s");
}
