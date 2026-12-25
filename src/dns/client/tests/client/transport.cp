// Source: bun-v1.5.0 src/dns/client/tests/client/transport.rs | Eco: standalone
// UDP/TCP transport, socket sharing, flow control, strays, framing, and lifecycle tests.

import dns from "../../lib.cp";
import machine from "./machine.cp";
import wire from "./wire.cp";

const Events = dns.Events;
const Family = dns.Family;
const RecordType = dns.RecordType;
const SendResult = dns.SendResult;
const SocketFault = dns.SocketFault;
const Transport = dns.Transport;
const NOTHING = machine.NOTHING;
const Sent = machine.Sent;
const Setup = machine.Setup;
const Test = machine.Test;
const oneServer = machine.oneServer;
const resolvConf = machine.resolvConf;
const shown = machine.shown;
const twoServers = machine.twoServers;

const NS_PER_MS: u64 = 1_000_000;
const NS_PER_SEC: u64 = 1_000_000_000;
const GOOD_STR: []const u8 = "1.1.1.1/60";
const GOOD: [1][]const u8 = [ GOOD_STR ];

pub struct TwoStreamsState {
    test: Test,
    first: Sent,
    second: Sent,
    ~init() { _.test.~init(); }
}

pub struct StreamRepliesState {
    test: Test,
    replies: std.array_list.Managed(u8),
    ~init() { _.replies.deinit(); _.test.~init(); }
}

pub struct BurstStep { ms: u64, count: usize, check: u128 }
pub struct CrowdCase { is_tcp: bool, tries: u32, others: usize, flags: u16, is_final: bool }
pub struct RefusalDelayCase { ms: u64, is_final: bool }
pub struct ManyRefusalCase { flags: []const u16, expected: [4]usize }
pub struct NewSocketStep { name: []const u8, is_full: bool, socket: usize }
pub struct CopiesCase { replies: usize, is_recent: bool }
pub struct UnspecCase { server: []const u8, peer: []const u8 }
pub struct TurnCase { count: usize, expected: [2]usize }
pub struct StreamStep { ms: u64, name: ([]const u8)? }
pub struct NoSocketCase { tries: u32, calls: usize }
pub struct BehindErrorCase { is_tcp: bool, errors: usize, expected: []const u8 }

fn assertTrue(c: bool) { if (!c) @panic("assertion failed"); }
fn assertEqU64(a: u64, b: u64) { if (a != b) @panic("u64 mismatch"); }
fn assertEqU128(a: u128, b: u128) { if (a != b) @panic("u128 mismatch"); }
fn assertEqU16(a: u16, b: u16) { if (a != b) @panic("u16 mismatch"); }
fn assertEqUsize(a: usize, b: usize) { if (a != b) @panic("usize mismatch"); }
fn assertEqBool(a: bool, b: bool) { if (a != b) @panic("bool mismatch"); }
fn assertEqStr(a: []const u8, b: []const u8) { if (!std.mem.eql(u8, a, b)) @panic("string mismatch"); }

fn assertEqU64Slice(a: []const u64, b: []const u64) {
    assertEqUsize(a.len, b.len);
    let i: usize = 0;
    while (i < a.len) : (i += 1) assertEqU64(a[i], b[i]);
}

fn assertEqUsizeSlice(a: []const usize, b: []const usize) {
    assertEqUsize(a.len, b.len);
    let i: usize = 0;
    while (i < a.len) : (i += 1) assertEqUsize(a[i], b[i]);
}

fn assertEqBoolSlice(a: []const bool, b: []const bool) {
    assertEqUsize(a.len, b.len);
    let i: usize = 0;
    while (i < a.len) : (i += 1) assertEqBool(a[i], b[i]);
}

fn assertEqStrList(actual: []const []const u8, expected: []const []const u8) {
    assertEqUsize(actual.len, expected.len);
    let i: usize = 0;
    while (i < actual.len) : (i += 1) assertEqStr(actual[i], expected[i]);
}

fn assertNothing(actual: []const []const u8) { assertEqStrList(actual, NOTHING[0..]); }
fn assertGood(actual: []const []const u8) { assertEqStrList(actual, GOOD[0..]); }
fn assertEq1(actual: []const []const u8, s0: []const u8) { const e: [1][]const u8 = [ s0 ]; assertEqStrList(actual, e[0..]); }
fn assertEq2(actual: []const []const u8, s0: []const u8, s1: []const u8) { const e: [2][]const u8 = [ s0, s1 ]; assertEqStrList(actual, e[0..]); }
fn assertEq3(actual: []const []const u8, s0: []const u8, s1: []const u8, s2: []const u8) { const e: [3][]const u8 = [ s0, s1, s2 ]; assertEqStrList(actual, e[0..]); }
fn assertEq4(actual: []const []const u8, s0: []const u8, s1: []const u8, s2: []const u8, s3: []const u8) { const e: [4][]const u8 = [ s0, s1, s2, s3 ]; assertEqStrList(actual, e[0..]); }
fn assertWatches1(t: *Test, w0: bool) { const e: [1]bool = [ w0 ]; assertEqBoolSlice(t.world().opened.items[0].watches.items, e[0..]); }
fn assertWatches2(t: *Test, w0: bool, w1: bool) { const e: [2]bool = [ w0, w1 ]; assertEqBoolSlice(t.world().opened.items[0].watches.items, e[0..]); }
fn assertWatches3(t: *Test, w0: bool, w1: bool, w2: bool) { const e: [3]bool = [ w0, w1, w2 ]; assertEqBoolSlice(t.world().opened.items[0].watches.items, e[0..]); }
fn setServers1(t: *Test, s0: []const u8): []const []const u8 { const s: [1][]const u8 = [ s0 ]; return t.setServers(s[0..]); }
fn setServers2(t: *Test, s0: []const u8, s1: []const u8): []const []const u8 { const s: [2][]const u8 = [ s0, s1 ]; return t.setServers(s[0..]); }

fn pushSendRepeat(t: *Test, res: SendResult, count: usize) {
    let i: usize = 0;
    while (i < count) : (i += 1) t.world().send_results.pushBack(res);
}

fn pushFullU16Range(t: *Test) {
    let v: u32 = 0;
    while (v <= std.math.maxInt(u16)) : (v += 1) t.world().randoms.pushBack(u16(v));
}

fn allocFmt(allocator: std.mem.Allocator, comptime fmt: []const u8, args: auto): std.array_list.Managed(u8) {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.writer().print(fmt, args) catch @panic("OOM");
    return move buf;
}

fn overTcp(): Setup { return resolvConf("nameserver 10.0.0.1\noptions use-vc"); }

fn good(to: Sent): std.array_list.Managed(u8) {
    let addr = wire.address("1.1.1.1", 60); defer addr.deinit();
    const ans: [1][]const u8 = [ addr.items ];
    const empty: [0][]const u8 = undefined;
    return wire.reply(to.bytes.items, 0, [ ans[0..], empty[0..0], empty[0..0] ]);
}

fn deliverGood(t: *Test, to: Sent): []const []const u8 {
    let g = good(to); defer g.deinit();
    return t.deliver(to, g.items);
}

fn deliverGoodPrefix(t: *Test, to: Sent, prefix_len: usize): []const []const u8 {
    let g = good(to); defer g.deinit();
    return t.deliver(to, g.items[0..prefix_len]);
}

fn arriveGood(t: *Test, socket: usize, to: Sent) {
    let g = good(to); defer g.deinit();
    t.arrive(socket, g.items);
}

fn arriveFramedGood(t: *Test, socket: usize, to: Sent) {
    let g = good(to); defer g.deinit();
    let f = wire.frame(g.items); defer f.deinit();
    t.arrive(socket, f.items);
}

fn arriveEmptyReply(t: *Test, socket: usize, query: Sent, flags: u16) {
    const empty: [0][]const u8 = undefined;
    let rep = wire.reply(query.bytes.items, flags, [ empty[0..0], empty[0..0], empty[0..0] ]); defer rep.deinit();
    t.arrive(socket, rep.items);
}

pub fn testSocketIsSharedWhileItIsBusy() {
    let t1 = oneServer().start(); defer t1.~init();
    const a = t1.ask("a.test");
    const b = t1.ask("b.test");
    assertEqUsize(a.socket, 0);
    assertEqUsize(b.socket, 0);
    assertEq1(deliverGood(*t1, b), "2: 1.1.1.1/60");
    assertTrue(!t1.isIdle());
    assertGood(deliverGood(*t1, a));
    assertTrue(t1.isIdle());
    assertWatches1(*t1, false);
    assertEqUsize(t1.ask("c.test").socket, 1);

    let t2 = resolvConf("search s").start(); defer t2.~init();
    * = t2.lookup("a", Family.inet);
    * = t2.decline(t2.sentOne(), wire.NXDOMAIN);
    assertEqUsize(t2.sentOne().socket, 0);
}

pub fn testOneEventReadsAllThereIs() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    const b = test_ctx.ask("b.test");
    const c = test_ctx.ask("c.test");
    arriveGood(*test_ctx, 0, b);
    assertEq2(deliverGood(*test_ctx, a), "2: 1.1.1.1/60", GOOD_STR);
    assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 3);
    assertEq1(deliverGood(*test_ctx, c), "3: 1.1.1.1/60");
    assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 4);
}

pub fn testEventsWithoutACause() {
    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.start(); defer test_ctx.~init();
        const query = test_ctx.ask("a.test");
        assertNothing(test_ctx.process(0, true, true));
        assertNothing(test_ctx.process(0, false, false));
        assertEqUsize(test_ctx.world().send_calls, 1);
        assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 1);
        assertNothing(shown(test_ctx.client.process(99, Events{})));
        assertGood(deliverGood(*test_ctx, query));
    }
}

pub fn testIdsOnASocketDiffer() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const rands: [5]u16 = [ 7, 8, 7, 8, 9 ];
    for (r of rands) test_ctx.world().randoms.pushBack(r);
    assertEqU16(test_ctx.ask("a.test").id(), 7);
    assertEqU16(test_ctx.ask("b.test").id(), 8);
    assertEqU16(test_ctx.ask("c.test").id(), 9);
}

pub fn testNoRandomNumbers() {
    let variant: usize = 0;
    while (variant < 3) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else if (variant == 1) overTcp() else resolvConf("options rotate");
        setup.world.has_no_randoms = true;
        let test_ctx = setup.start(); defer test_ctx.~init();
        assertEq1(test_ctx.resolve(RecordType.a, "a.test"), "ECONNREFUSED");
        assertTrue(test_ctx.isIdle() && test_ctx.sent().len == 0);

        test_ctx.world().has_no_randoms = false;
        const query = test_ctx.ask("b.test");
        test_ctx.world().has_no_randoms = true;
        assertEq1(test_ctx.resolve(RecordType.a, "c.test"), "3: ECONNREFUSED");
        assertEq1(deliverGood(*test_ctx, query), "2: 1.1.1.1/60");
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testRandomNumbersRunOut() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    test_ctx.world().has_no_randoms = true;
    test_ctx.world().randoms.pushBack(8);
    assertNothing(test_ctx.wait(2000));
    assertEqU16(test_ctx.sentOne().id(), 8);
    assertEq1(test_ctx.resolve(RecordType.a, "b.test"), "2: ECONNREFUSED");
    assertNothing(test_ctx.wait(3999));
    assertEq1(test_ctx.wait(1), "ECONNREFUSED");
    assertTrue(test_ctx.isIdle());
}

pub fn testHalfOfTheIdsFillASocket() {
    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.timeout(5000).start(); defer test_ctx.~init();
        pushFullU16Range(*test_ctx);
        let extra: u16 = 0;
        while (extra < 9) : (extra += 1) test_ctx.world().randoms.pushBack(extra);
        const total: usize = 2 * 32768 + 1;
        const sent = test_ctx.askMany("test", total);
        assertEqUsize(sent.len, total);
        let idx: usize = 0;
        while (idx < total) : (idx += 1) assertEqUsize(sent[idx].socket, idx / 32768);
        assertGood(deliverGood(*test_ctx, sent[0]));
        assertEqUsize(test_ctx.client.cancel().len, 2 * 32768);
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testSocketThatWorksIsKept() {
    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.start(); defer test_ctx.~init();
        let last = test_ctx.ask("first.test");
        let idx: usize = 0;
        while (idx < 300) : (idx += 1) {
            * = test_ctx.wait(200);
            let name = allocFmt(std.heap.c_allocator, "{d}.test", .{ idx }); defer name.deinit();
            const next = test_ctx.ask(name.items);
            assertEqUsize(next.socket, 0);
            assertEqUsize(deliverGood(*test_ctx, last).len, 1);
            last = next;
        }
    }
}

pub fn testBurstGoesOutInParts() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    let idx: usize = 0;
    while (idx < 146) : (idx += 1) {
        let name = allocFmt(std.heap.c_allocator, "{d}.test", .{ idx }); defer name.deinit();
        * = test_ctx.resolve(RecordType.a, name.items);
    }
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    for (it of test_ctx.sent()) sent.append(it) catch @panic("OOM");
    assertEqUsize(sent.items.len, 64);
    test_ctx.world().now_ns += NS_PER_MS;
    * = test_ctx.resolve(RecordType.a, "146.test");

    const steps: [4]BurstStep = [
        BurstStep{ ms: 0, count: 8, check: 2 },
        BurstStep{ ms: 1, count: 64, check: 2 },
        BurstStep{ ms: 1, count: 8, check: 2 },
        BurstStep{ ms: 1, count: 3, check: 996 },
    ];
    for (step of steps) {
        assertNothing(test_ctx.wait(step.ms));
        const more = test_ctx.sent();
        assertEqUsize(more.len, step.count);
        assertEqU128(test_ctx.msToNextCheck(), step.check);
        for (it of more) sent.append(it) catch @panic("OOM");
    }
    assertEqUsize(sent.items.len, 147);
    idx = 0;
    while (idx < 147) : (idx += 1) {
        let exp_q = allocFmt(std.heap.c_allocator, "{d}.test A", .{ idx }); defer exp_q.deinit();
        assertEqStr(sent.items[idx].question(), exp_q.items);
    }
    assertEqUsize(test_ctx.world().opened.items.len, 1);
    const wait_ms: [6]u64 = [ 1995, 1, 1, 1, 1, 1 ];
    const exp_to: [6]usize = [ 0, 64, 8, 64, 8, 3 ];
    let timeouts: [6]usize = [ 0, 0, 0, 0, 0, 0 ];
    idx = 0;
    while (idx < 6) : (idx += 1) timeouts[idx] = test_ctx.wait(wait_ms[idx]).len;
    assertEqUsizeSlice(timeouts[0..], exp_to[0..]);
}

pub fn testRequestsMakeNoRoom() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = test_ctx.askMany("test", 64);
    test_ctx.world().now_ns += 100 * NS_PER_MS;
    const names: [3][]const u8 = [ "a.test", "A.test", "b.test" ];
    for (name of names) * = test_ctx.resolve(RecordType.a, name);
    assertEqUsize(test_ctx.sent().len, 0);
    assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 0);
    * = test_ctx.wait(0);
    assertEqUsize(test_ctx.sent().len, 2);
}

fn resolveManySub(t: *Test, count: usize) {
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        let name = allocFmt(std.heap.c_allocator, "{d}.a.test", .{ idx }); defer name.deinit();
        * = t.resolve(RecordType.a, name.items);
    }
}

pub fn testRepliesMakeRoom() {
    let t1 = oneServer().start(); defer t1.~init();
    const sent1 = t1.askMany("test", 64);
    resolveManySub(*t1, 99);
    t1.world().now_ns += NS_PER_MS;
    const flags_arr: [4]u16 = [ 0, wire.REFUSED, wire.NXDOMAIN, wire.SERVFAIL ];
    let idx: usize = 0;
    while (idx < 4) : (idx += 1) {
        * = t1.decline(sent1[idx], flags_arr[idx]);
        * = t1.sentOne();
    }
    * = t1.wait(1);
    const p1 = t1.sent().len;
    * = t1.wait(1);
    const p2 = t1.sent().len;
    assertEqUsize(p1, 8);
    assertEqUsize(p2, 64);

    let t2 = oneServer().start(); defer t2.~init();
    const sent2 = t2.askMany("test", 100);
    * = t2.wait(9);
    idx = 1;
    while (idx < sent2.len) : (idx += 1) * = t2.decline(sent2[idx], 0);
    resolveManySub(*t2, 99);
    assertEqUsize(t2.sent().len, 64);
}

pub fn testSocketIsKeptForWhatWasHeldBack() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const old = test_ctx.ask("old.test");
    * = test_ctx.ask("older.test");
    * = test_ctx.wait(1);
    * = test_ctx.ask("last.test");
    * = test_ctx.decline(old, 0);
    * = test_ctx.wait(1999);
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    for (it of test_ctx.sent()) sent.append(it) catch @panic("OOM");
    for (it of test_ctx.askMany("test", 63)) sent.append(it) catch @panic("OOM");
    * = test_ctx.resolve(RecordType.a, "a.test");
    for (it of sent.items) arriveGood(*test_ctx, 1, it);
    test_ctx.world().now_ns += NS_PER_MS;
    assertEqUsize(test_ctx.process(1, true, false).len, 64);
    const pair = test_ctx.sentExactly(2);
    assertEqUsize(pair[0].socket, 1);
    assertEqUsize(pair[1].socket, 1);
}

fn withTwoHeldBack(move setup: Setup): Test {
    let test_ctx = setup.start();
    * = test_ctx.askMany("test", 64);
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.resolve(RecordType.a, "b.test");
    return move test_ctx;
}

pub fn testWhatWasHeldBackGoesToTheBestServer() {
    let t1 = withTwoHeldBack(twoServers()); defer t1.~init();
    * = t1.processError(0);
    * = t1.wait(2);
    const sent = t1.sent();
    assertEqUsize(sent.len, 66);
    for (it of sent) assertEqStr(t1.serverOf(it), "10.0.0.2:53");

    let t2 = withTwoHeldBack(oneServer().tries(1)); defer t2.~init();
    assertEqUsize(setServers1(*t2, "10.0.0.9:53").len, 64);
    assertEqUsize(t2.sent().len, 2);

    let t3 = withTwoHeldBack(oneServer()); defer t3.~init();
    const empty_srvs: [0][]const u8 = undefined;
    assertEq2(t3.setServers(empty_srvs[0..0])[64..], "65: ENOSERVER", "66: ENOSERVER");
    assertTrue(t3.isIdle());

    let t4 = withTwoHeldBack(oneServer()); defer t4.~init();
    const ans4 = shown(t4.client.cancel());
    assertEq2(ans4[63..65], "64: ECANCELLED", "65: ECANCELLED");
    assertTrue(ans4.len == 66 && t4.isIdle() && !t4.client.hasRequests());
}

pub fn testWhatWasHeldBackIsNotForgotten() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    * = test_ctx.askMany("test", 63);
    test_ctx.world().send_results.pushBack(SendResult{ ok: 0 });
    test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.failed });
    * = test_ctx.ask("last.test");
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.resolve(RecordType.a, "b.test");
    assertEq2(test_ctx.wait(2)[63..], "64: ECONNREFUSED", "65: ECONNREFUSED");
    assertEqStr(test_ctx.sentOne().question(), "b.test A");
}

pub fn testNothingIsHeldBackForLong() {
    let test_ctx = oneServer().timeout(5000).start(); defer test_ctx.~init();
    const initial = test_ctx.askMany("test", 64);
    let last = initial[initial.len - 1];
    resolveManySub(*test_ctx, 3000);
    let idx: usize = 0;
    while (idx < 1999) : (idx += 1) {
        test_ctx.world().now_ns += NS_PER_MS;
        * = test_ctx.decline(last, 0);
        last = test_ctx.sentOne();
    }
    test_ctx.world().now_ns += NS_PER_MS;
    * = test_ctx.decline(last, 0);
    assertEqUsize(test_ctx.sent().len, 3000 - 1999);
}

pub fn testWhatWasHeldBackKeepsItsTimeout() {
    let test_ctx = oneServer().tries(2).start(); defer test_ctx.~init();
    const sent = test_ctx.askMany("test", 64);
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.resolve(RecordType.a, "b.test");
    for (it of sent) arriveGood(*test_ctx, 0, it);
    assertEqUsize(test_ctx.wait(0).len, 64);
    assertEqUsize(test_ctx.sent().len, 2);
    * = test_ctx.ask("c.test");
    const steps: [5]u64 = [ 250, 500, 1249, 1, 500 ];
    const exp_ans: [5]usize = [ 0, 1, 0, 0, 2 ];
    const exp_sent: [5]usize = [ 1, 0, 0, 2, 0 ];
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        assertEqUsize(test_ctx.wait(steps[i]).len, exp_ans[i]);
        assertEqUsize(test_ctx.sent().len, exp_sent[i]);
    }
}

pub fn testRefusalInACrowd() {
    const cases: [5]CrowdCase = [
        CrowdCase{ is_tcp: false, tries: 4, others: 64, flags: wire.REFUSED, is_final: false },
        CrowdCase{ is_tcp: false, tries: 4, others: 63, flags: wire.REFUSED, is_final: true },
        CrowdCase{ is_tcp: false, tries: 4, others: 64, flags: wire.SERVFAIL, is_final: true },
        CrowdCase{ is_tcp: false, tries: 1, others: 64, flags: wire.REFUSED, is_final: true },
        CrowdCase{ is_tcp: true, tries: 4, others: 64, flags: wire.REFUSED, is_final: true },
    ];
    for (c of cases) {
        let setup = if (c.is_tcp) overTcp() else oneServer().tries(c.tries);
        let test_ctx = setup.start(); defer test_ctx.~init();
        const sent = test_ctx.askMany("test", c.others + 1);
        const last = sent[sent.len - 1];
        assertEqUsize(test_ctx.decline(last, c.flags).len, if (c.is_final) @as(usize, 1) else @as(usize, 0));
        assertEqUsize(test_ctx.sent().len, if (c.is_final) @as(usize, 0) else @as(usize, 1));
    }
}

pub fn testServerThatRefusesWithoutACrowd() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    assertEq1(test_ctx.decline(test_ctx.ask("a.test"), wire.REFUSED), "EREFUSED");
    const cases: [3]RefusalDelayCase = [
        RefusalDelayCase{ ms: 59_999, is_final: true },
        RefusalDelayCase{ ms: 59_999, is_final: true },
        RefusalDelayCase{ ms: 60_000, is_final: false },
    ];
    for (c of cases) {
        * = test_ctx.wait(c.ms - 2);
        const sent = test_ctx.askMany("test", 65);
        assertEqUsize(test_ctx.decline(sent[sent.len - 1], wire.REFUSED).len, if (c.is_final) @as(usize, 1) else @as(usize, 0));
        * = test_ctx.client.cancel();
    }
}

pub fn testManyRefusalsInARow() {
    const r = wire.REFUSED;
    const f0: [5]u16 = [ r, r, r, r, r ];
    const f1: [6]u16 = [ r, r, r, r, r, r ];
    const f2: [7]u16 = [ r, r, r, 0, r, r, r ];
    const f3: [7]u16 = [ r, r, r, r, r, r, 0 ];
    const cases: [4]ManyRefusalCase = [
        ManyRefusalCase{ flags: f0[0..], expected: [ 5, 64, 40, 0 ] },
        ManyRefusalCase{ flags: f1[0..], expected: [ 5, 0, 0, 64 ] },
        ManyRefusalCase{ flags: f2[0..], expected: [ 7, 64, 39, 0 ] },
        ManyRefusalCase{ flags: f3[0..], expected: [ 6, 0, 0, 64 ] },
    ];
    for (c of cases) {
        let test_ctx = oneServer().start(); defer test_ctx.~init();
        const sent = test_ctx.askMany("test", 128);
        resolveManySub(*test_ctx, 104);
        let idx: usize = 0;
        while (idx < c.flags.len) : (idx += 1) * = test_ctx.decline(sent[64 + idx], c.flags[idx]);
        const at_once = test_ctx.sent().len;
        * = test_ctx.wait(50);
        const a = test_ctx.sent().len;
        * = test_ctx.wait(49);
        const b = test_ctx.sent().len;
        * = test_ctx.wait(3);
        const cc = test_ctx.sent().len;
        const actual: [4]usize = [ at_once, a, b, cc ];
        assertEqUsizeSlice(actual[0..], c.expected[0..]);
    }
}

pub fn testStreamsHoldNothingBack() {
    let t1 = withTwoHeldBack(overTcp()); defer t1.~init();
    assertEqUsize(t1.sent().len, 2);

    let t2 = oneServer().start(); defer t2.~init();
    const sent = t2.askMany("test", 64);
    * = t2.resolve(RecordType.a, "a.test");
    * = t2.resolve(RecordType.a, "b.test");
    * = t2.decline(sent[0], wire.TRUNCATED);
    const pair = t2.sentExactly(2);
    assertEqStr(pair[0].question(), "0.test A");
    assertEqStr(pair[1].question(), "a.test A");
}

pub fn testRetiredSocketIsBetterThanNone() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    pushFullU16Range(*test_ctx);
    * = test_ctx.ask("a.test");
    * = test_ctx.wait(1999);
    * = test_ctx.ask("b.test");
    test_ctx.setAllServersUnreachable();
    assertEq1(test_ctx.wait(1), "ETIMEOUT");
    const sent = test_ctx.askMany("test", 32767);
    for (it of sent) assertEqUsize(it.socket, 0);
    assertEqUsize(test_ctx.world().connect_calls, 2);
    assertEqUsize(test_ctx.resolve(RecordType.a, "last.test").len, 1);
}

pub fn testNewSocketSomeTimeAfterThereWasNone() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    const steps: [5]NewSocketStep = [
        NewSocketStep{ name: "a.test", is_full: false, socket: 0 },
        NewSocketStep{ name: "b.test", is_full: false, socket: 0 },
        NewSocketStep{ name: "c.test", is_full: true, socket: 0 },
        NewSocketStep{ name: "d.test", is_full: false, socket: 0 },
        NewSocketStep{ name: "e.test", is_full: false, socket: 1 },
    ];
    for (step of steps) {
        if (step.is_full) test_ctx.setAllServersUnreachable() else test_ctx.clearUnreachable();
        assertEqUsize(test_ctx.ask(step.name).socket, step.socket);
        * = test_ctx.wait(1000);
    }
}

pub fn testNewStreamAsSoonAsThereIsOne() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    * = test_ctx.wait(1);
    * = test_ctx.ask("b.test");
    test_ctx.setAllServersUnreachable();
    * = test_ctx.wait(1999);
    assertEqUsize(test_ctx.sentOne().socket, 0);
    test_ctx.clearUnreachable();
    assertEqUsize(test_ctx.ask("c.test").socket, 1);
}

fn formatLongName(idx: usize): std.array_list.Managed(u8) {
    // 256 bytes with the header, the type, the class and the length.
    return allocFmt(
        std.heap.c_allocator,
        "{d:0>58}.{d:0>58}.{d:0>58}.{d:0>59}",
        .{ idx, @as(usize, 0), @as(usize, 0), @as(usize, 0) },
    );
}

pub fn testStreamThatIsFarBehindIsNoBetterThanNone() {
    let test_ctx = overTcp().tries(1).start(); defer test_ctx.~init();
    test_ctx.world().streams_take_time = true;
    let n0 = formatLongName(0); defer n0.deinit();
    * = test_ctx.resolve(RecordType.a, n0.items);
    * = test_ctx.wait(1);
    let n1 = formatLongName(1); defer n1.deinit();
    * = test_ctx.resolve(RecordType.a, n1.items);
    test_ctx.setAllServersUnreachable();
    assertEq1(test_ctx.wait(1999), "ETIMEOUT");
    let idx: usize = 2;
    while (idx < 32768) : (idx += 1) {
        let name = formatLongName(idx); defer name.deinit();
        assertNothing(test_ctx.resolve(RecordType.a, name.items));
    }
    assertEq1(test_ctx.resolve(RecordType.a, "last.test"), "32769: ECONNREFUSED");
}

pub fn testTimeoutsFromBeforeThereWasNoSocket() {
    let setup = oneServer().tries(1);
    setup.timeout_ms = 300;
    let test_ctx = setup.start(); defer test_ctx.~init();
    * = test_ctx.ask("first.test");
    test_ctx.setAllServersUnreachable();
    let idx: usize = 1;
    while (idx < 90) : (idx += 1) {
        * = test_ctx.wait(10);
        let name = allocFmt(std.heap.c_allocator, "{d}.test", .{ idx }); defer name.deinit();
        assertEqUsize(test_ctx.ask(name.items).socket, 0);
        assertEqUsize(test_ctx.world().connect_calls, 1 + idx / 30);
    }
}

pub fn testRetiredSocketIsBetterThanTooMany() {
    let setup = oneServer().tries(1).timeout(600_000);
    setup.max_timeout_ms = setup.timeout_ms;
    let test_ctx = setup.start(); defer test_ctx.~init();
    test_ctx.warmUp(1);
    let idx: usize = 0;
    while (idx < 300) : (idx += 1) {
        let name = allocFmt(std.heap.c_allocator, "{d}.test", .{ idx }); defer name.deinit();
        assertEqUsize(test_ctx.ask(name.items).socket, 3 + (if (idx < 255) idx else 255));
        * = test_ctx.wait(250);
        * = test_ctx.sent();
    }
    * = test_ctx.wait(600_000 - 300 * 250);
    assertEqUsize(test_ctx.ask("last.test").socket, 3 + 256);
}

pub fn testSocketMakesWayForThatOfTheRetries() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    test_ctx.world().socket_limit = 1;
    * = test_ctx.wait(2000);
    assertEqUsize(test_ctx.sentOne().socket, 1);
}

fn askWithServer(test_ctx: *Test, name: []const u8, server: u16): Sent {
    test_ctx.world().randoms.pushBack(server);
    return test_ctx.ask(name);
}

pub fn testNumberOfAClosedSocketComesBack() {
    let t1 = resolvConf("nameserver 10.0.0.1 10.0.0.2\noptions rotate").start(); defer t1.~init();
    * = t1.decline(askWithServer(*t1, "a.test", 0), wire.REFUSED);
    * = askWithServer(*t1, "b.test", 1);
    assertEqStr(t1.serverOf(askWithServer(*t1, "c.test", 0)), "10.0.0.1:53");

    let t2 = oneServer().start(); defer t2.~init();
    * = t2.decline(t2.ask("a.test"), wire.TRUNCATED);
    * = t2.decline(t2.sentOne(), wire.REFUSED);
    * = t2.ask("b.test");
    * = t2.wait(1000);
    * = t2.decline(t2.ask("c.test"), wire.TRUNCATED);
    assertTrue(t2.transportOf(t2.sentOne()) == Transport.tcp);
}

pub fn testSameQuestionIsAskedOnce() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const query = test_ctx.ask("a.test");
    assertNothing(test_ctx.resolve(RecordType.a, "A.tEst."));
    assertNothing(test_ctx.lookup("a.test", Family.inet));
    assertEqUsize(test_ctx.sent().len, 0);
    assertEq3(test_ctx.decline(query, wire.REFUSED), "EREFUSED", "2: EREFUSED", "3: EREFUSED");
    assertTrue(test_ctx.isIdle());
    * = test_ctx.ask("a.test");
}

pub fn testSameQuestionAfterATimeout() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    assertNothing(test_ctx.wait(2000));
    const old = test_ctx.sentOne();
    const new_q = test_ctx.ask("a.test");
    assertNothing(test_ctx.resolve(RecordType.a, "a.test"));
    assertEqUsize(test_ctx.sent().len, 0);
    assertEq2(deliverGood(*test_ctx, new_q), "2: 1.1.1.1/60", "3: 1.1.1.1/60");
    let addr2 = wire.address("2.2.2.2", 99); defer addr2.deinit();
    const ans2: [1][]const u8 = [ addr2.items ];
    assertEq1(test_ctx.answer(old, ans2[0..]), "2.2.2.2/99");
    assertEq1(test_ctx.resolve(RecordType.a, "a.test"), "4: 1.1.1.1/60");
    * = test_ctx.wait(60_000);
    * = test_ctx.ask("a.test");
}

/// The times at which the first query was sent again, with one more request every millisecond.
fn repeats(move test_ctx: Test, ms: u64): std.array_list.Managed(u64) {
    let t = move test_ctx; defer t.~init();
    const first = t.ask("a.test");
    let out = std.array_list.Managed(u64).init(std.heap.c_allocator);
    let m: u64 = 1;
    while (m < ms) : (m += 1) {
        t.world().now_ns += NS_PER_MS;
        assertNothing(t.resolve(RecordType.a, "A.test"));
        const sent = t.sent();
        for (it of sent) {
            assertTrue(std.mem.eql(u8, it.bytes.items, first.bytes.items));
            assertEqUsize(it.socket, first.socket);
        }
        if (sent.len > 0) out.append(m) catch @panic("OOM");
    }
    return move out;
}

pub fn testSameQuestionSomeTimeLater() {
    let r1 = repeats(oneServer().start(), 160); defer r1.deinit();
    const exp_r: [4]u64 = [ 10, 20, 40, 80 ];
    assertEqU64Slice(r1.items, exp_r[0..]);
    let r2 = repeats(overTcp().start(), 160); defer r2.deinit();
    assertEqUsize(r2.items.len, 0);

    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    const query = test_ctx.ask("a.test");
    * = test_ctx.wait(250);
    * = test_ctx.ask("a.test");
    assertEqUsize(deliverGood(*test_ctx, query).len, 2);
    assertTrue(test_ctx.isIdle());

    * = test_ctx.ask("b.test");
    * = test_ctx.wait(1999);
    * = test_ctx.ask("b.test");
    assertEq2(test_ctx.wait(1), "3: ETIMEOUT", "4: ETIMEOUT");

    * = test_ctx.ask("c.test");
    * = test_ctx.wait(1999);
    test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.failed });
    assertEq2(test_ctx.resolve(RecordType.a, "c.test"), "5: ECONNREFUSED", "6: ECONNREFUSED");
}

pub fn testRepeatsTakeRoom() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = test_ctx.askMany("test", 63);
    * = test_ctx.wait(250);
    assertEqStr(test_ctx.ask("0.test").question(), "0.test A");
    * = test_ctx.resolve(RecordType.a, "1.test");
    assertEqUsize(test_ctx.sent().len, 0);
}

pub fn testSameQuestionAsOneThatWasJustAnswered() {
    let t1 = resolvConf("search s t").start(); defer t1.~init();
    const others: [2]([]const u8)? = [ null, "other.test" ];
    for (other_opt of others) {
        * = t1.lookup("a", Family.inet);
        const first = t1.sentOne();
        const second = t1.ask("a.t");
        if (name := other_opt) * = t1.ask(name);
        arriveEmptyReply(*t1, first.socket, first, wire.NXDOMAIN);
        assertEqUsize(t1.decline(second, wire.REFUSED).len, 2);
        assertEqUsize(t1.sent().len, 0);
    }

    let t2 = resolvConf("search s t\nnameserver 10.0.0.1 10.0.0.2\noptions rotate").start(); defer t2.~init();
    const rands: [4]u16 = [ 0, 7, 1, 8 ];
    for (r of rands) t2.world().randoms.pushBack(r);
    * = t2.lookup("a", Family.inet);
    const first2 = t2.sentOne();
    const second2 = t2.ask("a.t");
    arriveEmptyReply(*t2, first2.socket, first2, wire.NXDOMAIN);
    t2.breakSocket(second2.socket);
    * = t2.wait(2000);
    assertEqStr(t2.sentOne().question(), "a.t A");
}

/// How many datagrams that answer nothing `socket` puts up with.
fn straysLeft(test_ctx: *Test, socket: usize): usize {
    let count: usize = 0;
    while (true) {
        test_ctx.arrive(socket, "");
        * = test_ctx.process(socket, true, false);
        if (!test_ctx.world().opened.items[socket].is_open) break;
        count += 1;
    }
    return count;
}

pub fn testTooManyDatagramsThatAnswerNothing() {
    let t1 = twoServers().start(); defer t1.~init();
    * = t1.askMany("test", 2);
    assertEqUsize(straysLeft(*t1, 0), 32);
    const pair = t1.sentExactly(2);
    assertEqStr(t1.serverOf(pair[0]), "10.0.0.2:53");
    assertEqStr(t1.serverOf(pair[1]), "10.0.0.2:53");

    let t2 = oneServer().start(); defer t2.~init();
    const sent = t2.askMany("test", 3);
    let unknown = good(sent[0]); defer unknown.deinit();
    unknown.items[0] ^= 0x80;
    let i: usize = 0;
    while (i < 5) : (i += 1) t2.arriveFrom(0, unknown.items, "10.0.0.2:53");
    i = 0;
    while (i < 6) : (i += 1) t2.arrive(0, unknown.items);
    i = 0;
    while (i < 7) : (i += 1) t2.arrive(0, sent[0].bytes.items);
    assertEqUsize(deliverGood(*t2, sent[1]).len, 1);
    assertEqUsize(straysLeft(*t2, 0), 32 - 5 - 6);

    let t3 = overTcp().start(); defer t3.~init();
    const query = t3.ask("a.test");
    i = 0;
    while (i < 999) : (i += 1) * = t3.deliver(query, "");
    assertGood(deliverGood(*t3, query));
}

pub fn testLateRepliesAreExpected() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const sent = test_ctx.askMany("test", 5);
    * = test_ctx.wait(1000);
    * = test_ctx.ask("a.test");
    * = test_ctx.wait(1000);
    let g0 = good(sent[0]); defer g0.deinit();
    let i: usize = 0;
    while (i < 99) : (i += 1) * = test_ctx.deliver(sent[0], g0.items);
    assertEqUsize(straysLeft(*test_ctx, 0), 32 + 5);
}

/// Keeps the socket for the second server open.
fn secondServerIsSlow(): Test {
    let test_ctx = twoServers().start();
    let round: usize = 0;
    while (round < 3) : (round += 1) pushFullU16Range(*test_ctx);
    * = test_ctx.lookup("slow.test", Family.inet);
    * = test_ctx.decline(test_ctx.sentOne(), wire.SERVFAIL);
    * = test_ctx.sentOne();
    return move test_ctx;
}

/// Returns the query for AAAA that the lookup did not wait for.
fn abandonIpv6(test_ctx: *Test): Sent {
    * = test_ctx.lookup("a.test", Family.unspecified);
    const pair = test_ctx.sentExactly(2);
    * = test_ctx.decline(pair[1], wire.SERVFAIL);
    if (test_ctx.msToNextCheck() == 2) * = test_ctx.wait(2);
    const elsewhere = test_ctx.sentOne();
    let addr = wire.address("1.1.1.1", 0); defer addr.deinit();
    const ans: [1][]const u8 = [ addr.items ];
    assertEqUsize(test_ctx.answer(pair[0], ans[0..]).len, 1);
    return elsewhere;
}

pub fn testRepliesToAbandonedQueriesAreExpected() {
    let t1 = secondServerIsSlow(); defer t1.~init();
    const abandoned = abandonIpv6(*t1);
    let i: usize = 0;
    while (i < 99) : (i += 1) * = t1.decline(abandoned, 0);
    assertEqUsize(straysLeft(*t1, abandoned.socket), 32);

    const copies_list: [2]usize = [ 0, 1 ];
    for (copies of copies_list) {
        let test_ctx = secondServerIsSlow(); defer test_ctx.~init();
        let ab_list = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer ab_list.deinit();
        i = 0;
        while (i < 33) : (i += 1) ab_list.append(abandonIpv6(*test_ctx)) catch @panic("OOM");
        i = 0;
        while (i < 16384) : (i += 1) * = test_ctx.decline(test_ctx.ask("b.test"), 0);
        let k: usize = 0;
        const total = 33 * (1 + copies);
        while (k < total) : (k += 1) * = test_ctx.decline(ab_list.items[k % 33], 0);
        assertEqBool(test_ctx.world().opened.items[ab_list.items[0].socket].is_open, copies == 0);
    }
}

pub fn testIdOfAnAbandonedQueryStaysTaken() {
    let t1 = secondServerIsSlow(); defer t1.~init();
    const abandoned = abandonIpv6(*t1);
    * = t1.lookup("b.test", Family.inet);
    t1.world().randoms.pushFront(abandoned.id());
    * = t1.decline(t1.sentOne(), wire.SERVFAIL);
    const next = t1.sentOne();
    assertTrue(next.socket == abandoned.socket && next.id() != abandoned.id());

    let t2 = secondServerIsSlow(); defer t2.~init();
    let same_socket: usize = 0;
    let i: usize = 0;
    while (i < 32768) : (i += 1) {
        if (abandonIpv6(*t2).socket == abandoned.socket) same_socket += 1;
    }
    assertEqUsize(same_socket, 32767);
}

pub fn testCopiesOfAReplyThatLeftNothingToWaitFor() {
    const flags_list: [2]bool = [ false, true ];
    for (was_busy of flags_list) {
        let test_ctx = resolvConf("search s").start(); defer test_ctx.~init();
        if (was_busy) {
            for (it of test_ctx.askMany("test", 2)) * = test_ctx.decline(it, 0);
        }
        * = test_ctx.lookup("a", Family.inet);
        const first = test_ctx.sentOne();
        let i: usize = 0;
        while (i < 34) : (i += 1) * = test_ctx.decline(first, wire.NXDOMAIN);
        assertEqBool(test_ctx.world().opened.items[first.socket].is_open, was_busy);
    }
}

pub fn testCopiesOfRepliesAreExpected() {
    const cases: [4]CopiesCase = [
        CopiesCase{ replies: 1, is_recent: true },
        CopiesCase{ replies: 8193, is_recent: true },
        CopiesCase{ replies: 16384, is_recent: true },
        CopiesCase{ replies: 16385, is_recent: false },
    ];
    for (c of cases) {
        let test_ctx = oneServer().start(); defer test_ctx.~init();
        pushFullU16Range(*test_ctx);
        * = test_ctx.ask("slow.test");
        const first = test_ctx.ask("first.test");
        * = test_ctx.decline(first, 0);
        let i: usize = 1;
        while (i < c.replies) : (i += 1) * = test_ctx.decline(test_ctx.ask("a.test"), 0);
        i = 0;
        while (i < 33) : (i += 1) * = test_ctx.decline(first, 0);
        assertEqBool(test_ctx.world().opened.items[0].is_open, c.is_recent);
    }
}

fn xorCopy(src: []const u8, at_idx: usize, mask: u8): std.array_list.Managed(u8) {
    let msg = std.array_list.Managed(u8).init(std.heap.c_allocator);
    msg.appendSlice(src) catch @panic("OOM");
    msg.items[at_idx] ^= mask;
    return move msg;
}

pub fn testMessagesThatAnswerNothing() {
    const positions: [7]usize = [ 1, 2, 2, 2, 13, 21, 23 ];
    const masks: [7]u8 = [ 1, 0x80, 0x08, 0x40, 3, 3, 2 ];
    const trunc_lens: [5]usize = [ 0, 1, 3, 11, 23 ];

    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.tries(1).start(); defer test_ctx.~init();
        const query = test_ctx.ask("a.test");
        let whole = good(query); defer whole.deinit();

        let i: usize = 0;
        while (i < 7) : (i += 1) {
            let msg = xorCopy(whole.items, positions[i], masks[i]); defer msg.deinit();
            assertNothing(test_ctx.deliver(query, msg.items));
            assertEqUsize(test_ctx.sent().len, 0);
        }
        for (len of trunc_lens) {
            assertNothing(test_ctx.deliver(query, whole.items[0..len]));
            assertEqUsize(test_ctx.sent().len, 0);
        }
        let flipped_case = xorCopy(whole.items, 13, 0x20); defer flipped_case.deinit();
        assertGood(test_ctx.deliver(query, flipped_case.items));
    }
}

pub fn testSenders() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    const query = test_ctx.ask("a.test");
    let gq = good(query); defer gq.deinit();
    const senders: [4][]const u8 = [ "10.0.0.2:53", "10.0.0.1:54", "10.0.0.1:0", "[::ffff:10.0.0.1]:53" ];
    for (sender of senders) {
        test_ctx.arriveFrom(0, gq.items, sender);
        assertNothing(test_ctx.process(0, true, false));
    }
    assertGood(test_ctx.deliver(query, gq.items));
}

pub fn testUnspecifiedAddressIsThisMachine() {
    const cases: [2]UnspecCase = [
        UnspecCase{ server: "0.0.0.0:54", peer: "127.0.0.1:54" },
        UnspecCase{ server: "[::]:54", peer: "[::1]:54" },
    ];
    for (c of cases) {
        let test_ctx = oneServer().start(); defer test_ctx.~init();
        * = setServers1(*test_ctx, c.server);
        const query = test_ctx.ask("a.test");
        assertEqStr(test_ctx.serverOf(query), c.peer);
        assertEq1(test_ctx.servers(), c.server);
        assertGood(deliverGood(*test_ctx, query));
    }
}

pub fn testReadingTakesTurnsWithTheEventLoop() {
    const cases: [2]TurnCase = [
        TurnCase{ count: 4095, expected: [ 2, 0 ] },
        TurnCase{ count: 4096, expected: [ 0, 2 ] },
    ];
    for (c of cases) {
        let t1 = oneServer().start(); defer t1.~init();
        const a = t1.ask("a.test");
        const b = t1.ask("b.test");
        const cc = t1.ask("c.test");
        t1.arrive(0, a.bytes.items[0..2]);
        let gc = good(cc); defer gc.deinit();
        let i: usize = 0;
        while (i < c.count) : (i += 1) t1.arrive(0, gc.items);
        arriveGood(*t1, 0, a);
        arriveGood(*t1, 0, b);
        const first = t1.process(0, true, false);
        const second = t1.process(0, true, false);
        const actual1: [2]usize = [ first.len - 1, second.len ];
        assertEqUsizeSlice(actual1[0..], c.expected[0..]);
        for (it of first) assertTrue(std.mem.endsWith(u8, it, GOOD_STR));
        for (it of second) assertTrue(std.mem.endsWith(u8, it, GOOD_STR));

        let t2 = oneServer().start(); defer t2.~init();
        * = t2.askMany("test", 4090);
        * = t2.wait(1);
        const a2 = t2.ask("a.test");
        const b2 = t2.ask("b.test");
        * = t2.wait(1999);
        i = 0;
        while (i < c.count) : (i += 1) t2.arrive(0, "");
        arriveGood(*t2, 0, a2);
        arriveGood(*t2, 0, b2);
        const actual2: [2]usize = [ t2.process(0, true, false).len, t2.process(0, true, false).len ];
        assertEqUsizeSlice(actual2[0..], c.expected[0..]);

        let st = twoOnAStream(); defer st.~init();
        let zeros = std.array_list.Managed(u8).init(std.heap.c_allocator); defer zeros.deinit();
        zeros.appendNTimes(0, std.math.maxInt(u16)) catch @panic("OOM");
        let long_frame = wire.frame(zeros.items); defer long_frame.deinit();
        let empty_frame = wire.frame(""); defer empty_frame.deinit();
        let combined = std.array_list.Managed(u8).init(std.heap.c_allocator); defer combined.deinit();
        i = 0;
        while (i < c.count) : (i += 1) combined.appendSlice(empty_frame.items) catch @panic("OOM");
        combined.appendSlice(long_frame.items) catch @panic("OOM");
        combined.appendSlice(st.replies.items) catch @panic("OOM");
        st.test.arrive(0, combined.items);
        const actual3: [2]usize = [ st.test.process(0, true, false).len, st.test.process(0, true, false).len ];
        assertEqUsizeSlice(actual3[0..], c.expected[0..]);
    }
}

pub fn testReplyThatCannotBeRead() {
    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.tries(2).start(); defer test_ctx.~init();
        const a = test_ctx.ask("a.test");
        const b = test_ctx.ask("b.test");
        assertNothing(deliverGoodPrefix(*test_ctx, a, 30));
        const again = test_ctx.sentOne();
        assertEqStr(again.question(), a.question());
        assertEqUsize(again.socket, 0);
        assertEq1(deliverGood(*test_ctx, b), "2: 1.1.1.1/60");
        assertEq1(deliverGoodPrefix(*test_ctx, again, 30), "EBADRESP");
        assertTrue(test_ctx.isIdle());
    }

    let t2 = twoServers().start(); defer t2.~init();
    * = deliverGoodPrefix(*t2, t2.ask("a.test"), 30);
    assertEqStr(t2.serverOf(t2.sentOne()), "10.0.0.2:53");
}

pub fn testReplyWithoutOneQuestion() {
    const counts: [2]u8 = [ 0, 2 ];
    for (count of counts) {
        let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
        const query = test_ctx.ask("a.test");
        let msg = good(query); defer msg.deinit();
        msg.items[5] = count;
        assertEq1(test_ctx.deliver(query, msg.items), "EBADRESP");
    }

    let t2 = oneServer().tries(1).start(); defer t2.~init();
    const q2 = t2.ask("a.test");
    let header_msg = good(q2); defer header_msg.deinit();
    header_msg.items[5] = 0;
    header_msg.shrinkRetainingCapacity(12);
    assertEq1(t2.deliver(q2, header_msg.items), "EBADRESP");

    let t3 = oneServer().tries(1).start(); defer t3.~init();
    const q3 = t3.ask("a.test");
    let full = good(q3); defer full.deinit();
    full.items[5] = 0;
    let answer_only = std.array_list.Managed(u8).init(std.heap.c_allocator); defer answer_only.deinit();
    answer_only.appendSlice(full.items[0..12]) catch @panic("OOM");
    answer_only.appendSlice(full.items[24..]) catch @panic("OOM");
    assertEq1(t3.deliver(q3, answer_only.items), "EBADRESP");
}

pub fn testTruncated() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    const query = test_ctx.ask("a.test");
    const asked_ans: [1][]const u8 = [ wire.ASKED ];
    const empty: [0][]const u8 = undefined;
    let half = wire.reply(query.bytes.items, wire.TRUNCATED, [ asked_ans[0..], empty[0..0], empty[0..0] ]); defer half.deinit();
    assertNothing(test_ctx.deliver(query, half.items));
    const again = test_ctx.sentOne();
    assertTrue(test_ctx.transportOf(again) == Transport.tcp);
    assertEqStr(again.question(), query.question());
    assertEqUsize(test_ctx.openSockets(), 1);

    let addr = wire.address("1.1.1.1", 60); defer addr.deinit();
    const good_ans: [1][]const u8 = [ addr.items ];
    let still = wire.reply(again.bytes.items, wire.TRUNCATED, [ good_ans[0..], empty[0..0], empty[0..0] ]); defer still.deinit();
    assertGood(test_ctx.deliver(again, still.items));
    assertTrue(test_ctx.isIdle());
    assertTrue(test_ctx.transportOf(test_ctx.ask("a.test")) == Transport.udp);
}

pub fn testTruncatedAmongOthers() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    const b = test_ctx.ask("b.test");
    * = test_ctx.ask("c.test");
    arriveEmptyReply(*test_ctx, 0, a, wire.TRUNCATED);
    * = test_ctx.decline(b, wire.TRUNCATED);
    const pair = test_ctx.sentExactly(2);
    assertEqStr(pair[0].question(), a.question());
    assertEqStr(pair[1].question(), b.question());
    assertEqUsize(test_ctx.ask("d.test").socket, 0);
}

pub fn testRefusalsAreFinal() {
    const codes: [4]u16 = [ wire.FORMERR, wire.SERVFAIL, wire.NXDOMAIN, wire.REFUSED ];
    for (code of codes) {
        let test_ctx = twoServers().start(); defer test_ctx.~init();
        assertEqUsize(test_ctx.decline(test_ctx.ask("a.test"), code).len, 1);
        assertEq2(test_ctx.servers(), "10.0.0.1:53", "10.0.0.2:53");
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testEachDatagramHasAnIdAndASocketOfItsOwn() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    let tries = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer tries.deinit();
    tries.append(test_ctx.ask("a.test")) catch @panic("OOM");
    const slow = test_ctx.ask("b.test");
    assertNothing(test_ctx.wait(1999));
    assertEqUsize(test_ctx.sent().len, 0);
    * = deliverGood(*test_ctx, slow);
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        assertNothing(test_ctx.wait(60_000));
        tries.append(test_ctx.sentOne()) catch @panic("OOM");
        assertEqUsize(test_ctx.openSockets(), 1);
    }
    let unique_ids: usize = 0;
    i = 0;
    while (i < 4) : (i += 1) {
        assertEqUsize(tries.items[i].socket, i);
        let dup = false;
        let j: usize = 0;
        while (j < i) : (j += 1) {
            if (tries.items[j].id() == tries.items[i].id()) dup = true;
        }
        if (!dup) unique_ids += 1;
    }
    assertEqUsize(unique_ids, 4);
    let g2 = good(tries.items[2]); defer g2.deinit();
    assertNothing(test_ctx.deliver(tries.items[3], g2.items));
    assertEq1(test_ctx.wait(60_000), "ETIMEOUT");
    assertTrue(test_ctx.isIdle());
}

pub fn testSocketWithATimeoutServesThoseItHas() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    * = test_ctx.wait(1000);
    const b = test_ctx.ask("b.test");
    * = test_ctx.wait(1000);
    assertEqUsize(test_ctx.sentOne().socket, 1);
    assertEqUsize(test_ctx.ask("c.test").socket, 1);
    assertNothing(deliverGood(*test_ctx, a));
    assertEq1(deliverGood(*test_ctx, b), "2: 1.1.1.1/60");
    assertEqUsize(test_ctx.openSockets(), 1);
}

/// The first try, which has timed out, and the second.
fn onTwoStreams(tries: u32): TwoStreamsState {
    let test_ctx = overTcp().tries(tries).start();
    const first = test_ctx.ask("a.test");
    assertNothing(test_ctx.wait(2000));
    const second = test_ctx.sentOne();
    assertEqUsize(first.socket, 0);
    assertEqUsize(second.socket, 1);
    return TwoStreamsState{ test: move test_ctx, first: first, second: second };
}

pub fn testLateReplyOnAStream() {
    const flags_list: [2]bool = [ true, false ];
    for (is_late of flags_list) {
        let st = onTwoStreams(2); defer st.~init();
        const answered = if (is_late) st.first else st.second;
        assertGood(deliverGood(*st.test, answered));
        assertTrue(st.test.isIdle());
    }

    let st2 = onTwoStreams(2); defer st2.~init();
    assertNothing(deliverGoodPrefix(*st2.test, st2.first, 30));
    assertEqUsize(st2.test.sent().len, 0);
    assertGood(deliverGood(*st2.test, st2.second));

    let st3 = onTwoStreams(2); defer st3.~init();
    assertEq1(shown(st3.test.client.cancel()), "ECANCELLED");
    assertTrue(st3.test.isIdle());
}

pub fn testLateReplyThatHasArrived() {
    let st = onTwoStreams(2); defer st.~init();
    * = setServers2(*st.test, "10.0.0.1:53", "10.0.0.2:53");
    arriveFramedGood(*st.test, 0, st.first);
    assertGood(st.test.wait(9000));
    assertEqStr(st.test.servers()[0], "10.0.0.1:53");

    let t2 = twoServers().tries(1).start(); defer t2.~init();
    * = t2.ask("other.test");
    * = t2.decline(t2.ask("a.test"), wire.TRUNCATED);
    const first = t2.sentOne();
    * = t2.wait(2000);
    const pair = t2.sentExactly(2);
    t2.breakSocket(pair[1].socket);
    arriveFramedGood(*t2, first.socket, first);
    assertEq2(t2.wait(2000), "2: 1.1.1.1/60", "ETIMEOUT");
}

pub fn testTwoStreamsAreEnoughForAWhile() {
    const ms_arr: [2]u64 = [ 4999, 5000 ];
    const sock_arr: [2]usize = [ 1, 2 ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let st = onTwoStreams(9); defer st.~init();
        * = st.test.wait(ms_arr[i]);
        const again = st.test.sentOne();
        assertEqUsize(again.socket, sock_arr[i]);
        assertEqBool(again.id() == st.second.id(), sock_arr[i] == 1);
        assertEqUsize(st.test.ask("b.test").socket, sock_arr[i]);
        assertGood(deliverGood(*st.test, st.first));
    }

    let st2 = onTwoStreams(9); defer st2.~init();
    const steps: [7]StreamStep = [
        StreamStep{ ms: 4000, name: null },
        StreamStep{ ms: 8000, name: "b.test" },
        StreamStep{ ms: 2000, name: null },
        StreamStep{ ms: 4000, name: null },
        StreamStep{ ms: 8000, name: null },
        StreamStep{ ms: 5000, name: "c.test" },
        StreamStep{ ms: 2000, name: null },
    ];
    const exp_socks: [7]usize = [ 1, 2, 2, 3, 4, 4, 5 ];
    let actual: [7]usize = [ 0, 0, 0, 0, 0, 0, 0 ];
    i = 0;
    while (i < 7) : (i += 1) {
        * = st2.test.wait(steps[i].ms);
        actual[i] = st2.test.sentOne().socket;
        if (name := steps[i].name) * = st2.test.ask(name);
    }
    assertEqUsizeSlice(actual[0..], exp_socks[0..]);
}

pub fn testAnotherStreamOnceTheFirstIsGone() {
    const flags_list: [2]bool = [ false, true ];
    for (has_other of flags_list) {
        let st = onTwoStreams(9); defer st.~init();
        * = setServers2(*st.test, "10.0.0.1:53", "10.0.0.2:53");
        st.test.breakSocket(0);
        assertNothing(st.test.process(0, true, false));
        assertEqUsize(st.test.sent().len, 0);
        if (has_other) {
            * = st.test.ask("b.test");
            * = st.test.sent();
        }
        * = setServers1(*st.test, "10.0.0.1:53");
        * = st.test.sent();
        * = st.test.wait(60_000);
        const next: usize = 2 + (if (has_other) @as(usize, 1) else @as(usize, 0));
        for (it of st.test.sent()) assertEqUsize(it.socket, next);
    }
}

pub fn testPlaceOfALateTryIsTaken() {
    let st1 = onTwoStreams(9); defer st1.~init();
    * = st1.test.processError(0);
    * = st1.test.ask("b.test");
    * = st1.test.wait(4000);
    st1.test.world().randoms.pushBack(1);
    st1.test.world().randoms.pushBack(st1.first.id());
    const pair = st1.test.sentExactly(2);
    assertEqUsize(pair[0].socket, 2);
    assertEqUsize(pair[1].socket, 2);

    let st2 = onTwoStreams(9); defer st2.~init();
    * = st2.test.processError(0);
    * = setServers2(*st2.test, "10.0.0.2:53", "10.0.0.1:53");
    st2.test.world().randoms.pushBack(1);
    st2.test.world().randoms.pushBack(st2.first.id());
    const other = st2.test.ask("b.test");
    assertEqU16(other.id(), st2.first.id());
    * = st2.test.wait(4000);
    const sent = st2.test.sent();
    const again = sent[sent.len - 1];
    assertEqStr(again.question(), st2.first.question());
    assertTrue(again.id() != st2.first.id());
    assertGood(deliverGood(*st2.test, st2.second));
    assertEq1(deliverGood(*st2.test, other), "2: 1.1.1.1/60");
}

pub fn testLateTryAtAServerThatGoes() {
    let st = onTwoStreams(9); defer st.~init();
    assertNothing(setServers1(*st.test, "10.0.0.2:53"));
    assertEqStr(st.test.sentOne().question(), "a.test A");
}

pub fn testEndOfAStreamWithNothingButLateTries() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    * = test_ctx.decline(test_ctx.ask("a.test"), wire.TRUNCATED);
    const first = test_ctx.sentOne();
    * = test_ctx.wait(2000);
    * = test_ctx.wait(2000);
    assertEqStr(test_ctx.servers()[0], "10.0.0.1:53");
    * = test_ctx.processError(test_ctx.sent()[0].socket);
    * = setServers2(*test_ctx, "10.0.0.2:53", "10.0.0.1:53");
    assertEqStr(test_ctx.servers()[0], "10.0.0.1:53");
    assertGood(deliverGood(*test_ctx, first));
}

pub fn testNoSecondStream() {
    let way: usize = 0;
    while (way < 2) : (way += 1) {
        let test_ctx = overTcp().tries(3).start(); defer test_ctx.~init();
        const first = test_ctx.ask("a.test");
        * = test_ctx.wait(1);
        * = test_ctx.ask("b.test");
        test_ctx.world().now_ns -= NS_PER_MS;
        if (way == 0) {
            * = test_ctx.wait(2000);
            * = test_ctx.processError(test_ctx.sentOne().socket);
        } else {
            test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.failed });
            * = test_ctx.wait(2000);
        }
        const again = test_ctx.sentOne();
        assertEqUsize(again.socket, 0);
        assertEqU16(again.id(), first.id());
        * = test_ctx.wait(1);
        assertEqUsize(test_ctx.sentOne().socket, 0);
        assertNothing(test_ctx.wait(4000));
        const pair = test_ctx.sentExactly(2);
        assertEqUsize(pair[0].socket, 2);
        assertEqUsize(pair[1].socket, 2);
        assertEqUsize(test_ctx.wait(8000).len, 2);
    }
}

pub fn testStreamThatFailsOnItsOwnAccount() {
    let st1 = onTwoStreams(2); defer st1.~init();
    * = st1.test.decline(st1.test.ask("b.test"), 0);
    assertEq1(st1.test.processError(1), "ECONNREFUSED");

    let st2 = onTwoStreams(2); defer st2.~init();
    * = st2.test.ask("b.test");
    * = st2.test.decline(st2.first, 0x0800);
    st2.test.breakSocket(0);
    * = st2.test.process(0, true, false);
    assertEq1(st2.test.processError(1), "ECONNREFUSED");

    let t3 = overTcp().tries(2).start(); defer t3.~init();
    pushFullU16Range(*t3);
    * = t3.askMany("test", 32768);
    * = t3.wait(2000);
    assertEqUsize(t3.processError(1).len, 32768);

    let t4 = overTcp().tries(2).start(); defer t4.~init();
    const a = t4.ask("a.test");
    * = t4.ask("b.test");
    * = t4.wait(2000);
    * = t4.askMany("test", 0);
    * = t4.decline(a, 0);
    assertEq1(t4.processError(1), "2: ECONNREFUSED");
}

pub fn testRetiredStreamThatWorks() {
    const worked_list: [2]bool = [ false, true ];
    const exp_list: [2]usize = [ 0, 1 ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let test_ctx = overTcp().start(); defer test_ctx.~init();
        const a = test_ctx.ask("a.test");
        * = test_ctx.ask("b.test");
        * = test_ctx.ask("c.test");
        * = test_ctx.wait(2000);
        const triple = test_ctx.sentExactly(3);
        if (worked_list[i]) * = test_ctx.decline(triple[1], 0);
        * = test_ctx.decline(a, 0);
        assertEqUsize(test_ctx.ask("d.test").socket, exp_list[i]);
        * = test_ctx.wait(4000);
        for (it of test_ctx.sent()) assertEqUsize(it.socket, exp_list[i]);
    }

    let t2 = overTcp().tries(1).start(); defer t2.~init();
    * = t2.ask("a.test");
    * = t2.wait(1);
    const b = t2.ask("b.test");
    * = t2.ask("c.test");
    assertEq1(t2.wait(1999), "ETIMEOUT");
    * = t2.decline(b, 0);
    assertEqUsize(t2.ask("d.test").socket, 0);
}

pub fn testStreamThatConnectsLate() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    test_ctx.world().streams_take_time = true;
    * = test_ctx.resolve(RecordType.a, "a.test");
    const waits: [2]u64 = [ 2000, 4000 ];
    for (ms of waits) {
        * = test_ctx.wait(ms);
        assertEqUsize(test_ctx.openSockets(), 2);
    }
    * = test_ctx.process(0, false, true);
    assertGood(deliverGood(*test_ctx, test_ctx.sentOne()));
    assertTrue(test_ctx.isIdle());
}

pub fn testTimeoutOnAStreamThatHasWorkedSince() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    const b = test_ctx.ask("b.test");
    * = test_ctx.wait(1);
    assertGood(deliverGood(*test_ctx, a));
    * = test_ctx.ask("c.test");
    * = test_ctx.wait(1999);
    const again = test_ctx.sentOne();
    assertEqUsize(again.socket, 0);
    assertEqU16(again.id(), b.id());
    * = test_ctx.wait(1);
    assertEqUsize(test_ctx.sentOne().socket, 1);
}

pub fn testWhatHasArrivedIsNotLate() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    * = test_ctx.wait(1000);
    const b = test_ctx.ask("b.test");
    arriveGood(*test_ctx, b.socket, b);
    test_ctx.world().now_ns += 9 * NS_PER_SEC;
    assertEq2(deliverGood(*test_ctx, a), "2: 1.1.1.1/60", GOOD_STR);

    const c = test_ctx.ask("c.test");
    arriveGood(*test_ctx, c.socket, c);
    assertEq1(test_ctx.wait(9000), "3: 1.1.1.1/60");
}

pub fn testOneLastLookAtEachSocket() {
    let test_ctx = resolvConf("nameserver 10.0.0.1 10.0.0.2\noptions rotate").start(); defer test_ctx.~init();
    const names: [3][]const u8 = [ "a.test", "b.test", "c.test" ];
    const srvs: [3]u16 = [ 0, 1, 0 ];
    let i: usize = 0;
    while (i < 3) : (i += 1) {
        test_ctx.world().randoms.pushBack(srvs[i]);
        * = test_ctx.ask(names[i]);
    }
    * = test_ctx.wait(2000);
    assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 1);
    assertEqUsize(test_ctx.world().opened.items[1].receive_calls, 1);
}

pub fn testEventsAlsoLookAtTheClock() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    const b = test_ctx.ask("b.test");
    test_ctx.world().now_ns += 2 * NS_PER_SEC;
    assertEq2(deliverGood(*test_ctx, b), "2: 1.1.1.1/60", "ETIMEOUT");
}

pub fn testTimeoutsComeInOrder() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    * = test_ctx.ask("b.test");
    * = test_ctx.wait(1);
    * = test_ctx.ask("c.test");
    assertEq3(test_ctx.wait(9999), "ETIMEOUT", "2: ETIMEOUT", "3: ETIMEOUT");
}

pub fn testNoSocket() {
    const cases: [3]NoSocketCase = [
        NoSocketCase{ tries: 1, calls: 2 },
        NoSocketCase{ tries: 3, calls: 6 },
        NoSocketCase{ tries: std.math.maxInt(u32), calls: 128 },
    ];
    for (c of cases) {
        let test_ctx = twoServers().tries(c.tries).start(); defer test_ctx.~init();
        test_ctx.setAllServersUnreachable();
        assertEq1(test_ctx.resolve(RecordType.a, "a.test"), "ECONNREFUSED");
        assertEqUsize(test_ctx.world().connect_calls, c.calls);
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testAllTriesThatTakeTime() {
    let setup = oneServer().tries(200);
    setup.max_timeout_ms = 10;
    let test_ctx = setup.start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    let i: usize = 1;
    while (i < 200) : (i += 1) assertNothing(test_ctx.wait(10));
    assertEq1(test_ctx.wait(10), "ETIMEOUT");
}

pub fn testTriesThatTakeNoTimeCountInARow() {
    let setup = oneServer().tries(1000);
    setup.max_timeout_ms = 10;
    let test_ctx = setup.start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    let round: usize = 0;
    while (round < 3) : (round += 1) {
        pushSendRepeat(*test_ctx, SendResult{ fault: SocketFault.failed }, 63);
        assertNothing(test_ctx.wait(10));
    }
    pushSendRepeat(*test_ctx, SendResult{ fault: SocketFault.failed }, 64);
    assertEq1(test_ctx.wait(10), "ECONNREFUSED");
}

pub fn testNextServerIfThereIsNoSocket() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    const unreach: [1][]const u8 = [ "10.0.0.1:53" ];
    test_ctx.setUnreachable(unreach[0..]);
    assertEqStr(test_ctx.serverOf(test_ctx.ask("a.test")), "10.0.0.2:53");
}

pub fn testSendFails() {
    let t1 = twoServers().start(); defer t1.~init();
    * = t1.ask("a.test");
    t1.world().send_results.pushBack(SendResult{ fault: SocketFault.failed });
    assertNothing(t1.resolve(RecordType.a, "b.test"));
    const pair = t1.sentExactly(2);
    assertEqStr(pair[0].question(), "a.test A");
    assertEqStr(pair[1].question(), "b.test A");
    assertEqStr(t1.serverOf(pair[0]), "10.0.0.2:53");
    assertEqUsize(t1.openSockets(), 1);

    let t2 = oneServer().start(); defer t2.~init();
    pushSendRepeat(*t2, SendResult{ fault: SocketFault.failed }, 4);
    assertEq1(t2.resolve(RecordType.a, "a.test"), "ECONNREFUSED");
    assertTrue(t2.isIdle());
}

pub fn testReceiveFails() {
    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.tries(2).start(); defer test_ctx.~init();
        * = test_ctx.ask("a.test");
        const b = test_ctx.ask("b.test");
        * = test_ctx.ask("c.test");
        * = test_ctx.ask("d.test");
        assertEq1(deliverGood(*test_ctx, b), "2: 1.1.1.1/60");
        test_ctx.breakSocket(0);
        assertNothing(test_ctx.process(0, true, false));
        const again = test_ctx.sentExactly(3);
        assertEqStr(again[0].question(), "a.test A");
        assertEqStr(again[1].question(), "c.test A");
        assertEqStr(again[2].question(), "d.test A");
        test_ctx.breakSocket(1);
        assertEq3(test_ctx.process(1, true, false), "ECONNREFUSED", "3: ECONNREFUSED", "4: ECONNREFUSED");
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testRepliesBeforeAFailureCount() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    * = test_ctx.ask("b.test");
    arriveGood(*test_ctx, 0, a);
    test_ctx.breakSocket(0);
    assertEq2(test_ctx.process(0, true, false), GOOD_STR, "2: ECONNREFUSED");
}

pub fn testErrorOnASocket() {
    const flags_list: [2]bool = [ false, true ];
    for (streams_take_time of flags_list) {
        let test_ctx = overTcp().tries(1).start(); defer test_ctx.~init();
        test_ctx.world().streams_take_time = streams_take_time;
        * = test_ctx.resolve(RecordType.a, "a.test");
        assertEq1(test_ctx.processError(0), "ECONNREFUSED");
        assertTrue(test_ctx.isIdle());
    }

    let t2 = twoServers().start(); defer t2.~init();
    arriveGood(*t2, 0, t2.ask("a.test"));
    assertGood(t2.processError(0));
    assertEq2(t2.servers(), "10.0.0.1:53", "10.0.0.2:53");

    let t3 = resolvConf("search s").start(); defer t3.~init();
    * = t3.lookup("a", Family.inet);
    arriveEmptyReply(*t3, 0, t3.sentOne(), wire.NXDOMAIN);
    assertNothing(t3.processError(0));
    assertEqUsize(t3.sentOne().socket, 1);
}

pub fn testRepliesBehindAnError() {
    const cases: [3]BehindErrorCase = [
        BehindErrorCase{ is_tcp: false, errors: 1, expected: GOOD_STR },
        BehindErrorCase{ is_tcp: false, errors: 2, expected: "ECONNREFUSED" },
        BehindErrorCase{ is_tcp: true, errors: 1, expected: "ECONNREFUSED" },
    ];
    for (c of cases) {
        let setup = if (c.is_tcp) overTcp() else oneServer();
        let test_ctx = setup.tries(1).start(); defer test_ctx.~init();
        const a = test_ctx.ask("a.test");
        * = test_ctx.ask("b.test");
        let i: usize = 0;
        while (i < c.errors) : (i += 1) test_ctx.breakSocket(0);
        assertEq2(deliverGood(*test_ctx, a), c.expected, "2: ECONNREFUSED");
    }

    let t2 = twoServers().start(); defer t2.~init();
    const query = t2.ask("a.test");
    t2.breakSocket(0);
    assertGood(deliverGood(*t2, query));
    assertEq2(t2.servers(), "10.0.0.1:53", "10.0.0.2:53");
    assertTrue(t2.isIdle());
}

pub fn testLastErrorIsReported() {
    let test_ctx = oneServer().tries(2).start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    test_ctx.breakSocket(0);
    * = test_ctx.process(0, true, false);
    assertEq1(test_ctx.wait(60_000), "ETIMEOUT");
}

pub fn testDatagramsWaitForRoom() {
    const results: [3]SendResult = [
        SendResult{ fault: SocketFault.would_block },
        SendResult{ ok: 0 },
        SendResult{ fault: SocketFault.would_block },
    ];
    const starts: [2]usize = [ 0, 1 ];
    const events_arr: [2]usize = [ 2, 1 ];
    const names: [3][]const u8 = [ "a.test", "b.test", "c.test" ];
    let c_idx: usize = 0;
    while (c_idx < 2) : (c_idx += 1) {
        let test_ctx = oneServer().start(); defer test_ctx.~init();
        pushSendRepeat(*test_ctx, SendResult{ fault: SocketFault.would_block }, 3);
        for (name of names) assertNothing(test_ctx.resolve(RecordType.a, name));
        assertEqStr(test_ctx.ask("d.test").question(), "d.test A");
        let i: usize = starts[c_idx];
        while (i < results.len) : (i += 1) test_ctx.world().send_results.pushBack(results[i]);
        i = 0;
        while (i < events_arr[c_idx]) : (i += 1) * = test_ctx.process(0, false, true);
        assertGood(deliverGood(*test_ctx, test_ctx.sentExactly(1)[0]));
        * = test_ctx.process(0, false, true);
        const pair = test_ctx.sentExactly(2);
        assertEqStr(pair[0].question(), "b.test A");
        assertEqStr(pair[1].question(), "c.test A");
        assertWatches2(*test_ctx, true, false);
    }
}

pub fn testDatagramsThatAWritableSocketDoesNotTakeAreLost() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    pushSendRepeat(*test_ctx, SendResult{ fault: SocketFault.would_block }, 6);
    const names: [3][]const u8 = [ "a.test", "b.test", "c.test" ];
    for (name of names) * = test_ctx.resolve(RecordType.a, name);
    assertNothing(test_ctx.process(0, false, true));
    assertWatches1(*test_ctx, true);
    assertNothing(test_ctx.process(0, false, true));
    assertEqStr(test_ctx.sentExactly(1)[0].question(), "c.test A");
    assertWatches2(*test_ctx, true, false);
    * = test_ctx.wait(2000);
    assertEqUsize(test_ctx.sent().len, 3);
}

pub fn testDatagramThatWaitsForTooLong() {
    const first_results: [2]SendResult = [
        SendResult{ fault: SocketFault.would_block },
        SendResult{ ok: 0 },
    ];
    for (first of first_results) {
        let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
        test_ctx.world().send_results.pushBack(first);
        test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.would_block });
        * = test_ctx.resolve(RecordType.a, "a.test");
        * = test_ctx.sent();
        * = test_ctx.wait(1);
        * = test_ctx.resolve(RecordType.a, "b.test");
        assertEq1(test_ctx.wait(1999), "ETIMEOUT");
        * = test_ctx.process(0, false, true);
        assertEqStr(test_ctx.sentOne().question(), "b.test A");
    }
}

pub fn testNewerDatagramTakesTheRoom() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    pushSendRepeat(*test_ctx, SendResult{ fault: SocketFault.would_block }, 2);
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.process(0, false, true);
    * = test_ctx.ask("b.test");
    test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.would_block });
    * = test_ctx.process(0, false, true);
    * = test_ctx.process(0, false, true);
    assertEqStr(test_ctx.sentOne().question(), "a.test A");
}

pub fn testReplyToADatagramThatWaits() {
    let test_ctx = oneServer().tries(2).start(); defer test_ctx.~init();
    const rands: [3]u16 = [ 7, 8, 7 ];
    for (r of rands) test_ctx.world().randoms.pushBack(r);
    const a = test_ctx.ask("a.test");
    * = test_ctx.wait(1);
    * = test_ctx.ask("b.test");
    test_ctx.setAllServersUnreachable();
    test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.would_block });
    assertNothing(test_ctx.wait(1999));
    assertWatches2(*test_ctx, false, true);
    assertGood(deliverGood(*test_ctx, a));
    * = test_ctx.process(0, false, true);
    assertEqUsize(test_ctx.sent().len, 0);
    assertWatches3(*test_ctx, false, true, false);
}

pub fn testFlushFails() {
    let variant: usize = 0;
    while (variant < 2) : (variant += 1) {
        let setup = if (variant == 0) oneServer() else overTcp();
        let test_ctx = setup.tries(1).start(); defer test_ctx.~init();
        const a = test_ctx.ask("a.test");
        test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.would_block });
        test_ctx.world().send_results.pushBack(SendResult{ fault: SocketFault.failed });
        * = test_ctx.resolve(RecordType.a, "b.test");
        if (variant == 0) arriveGood(*test_ctx, 0, a) else arriveFramedGood(*test_ctx, 0, a);
        assertEq2(test_ctx.process(0, true, true), GOOD_STR, "2: ECONNREFUSED");
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testStreamThatDoesNotConnect() {
    let test_ctx = overTcp().tries(1).start(); defer test_ctx.~init();
    test_ctx.world().streams_take_time = true;
    * = test_ctx.resolve(RecordType.a, "a.test");
    assertNothing(test_ctx.process(0, true, false));
    assertEq1(test_ctx.wait(2000), "ETIMEOUT");
    assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 0);
}

pub fn testStreamThatIsStillConnecting() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    test_ctx.world().streams_take_time = true;
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.resolve(RecordType.a, "b.test");
    assertEqUsize(test_ctx.world().send_calls, 0);
    * = test_ctx.process(0, false, true);
    assertEqUsize(test_ctx.sent().len, 2);
    assertEqUsize(test_ctx.world().send_calls, 1);
    assertEqUsize(test_ctx.ask("c.test").socket, 0);
    assertWatches2(*test_ctx, true, false);
}

pub fn testStreamWithoutRoom() {
    const results: [2]SendResult = [
        SendResult{ fault: SocketFault.would_block },
        SendResult{ ok: 25 },
    ];
    for (result of results) {
        let test_ctx = overTcp().start(); defer test_ctx.~init();
        test_ctx.world().send_results.pushBack(result);
        * = test_ctx.resolve(RecordType.a, "a.test");
        * = test_ctx.resolve(RecordType.a, "b.test");
        assertEqUsize(test_ctx.world().send_calls, 1);
        * = test_ctx.process(0, false, true);
        const pair = test_ctx.sentExactly(2);
        assertEqStr(pair[0].question(), "a.test A");
        assertEqStr(pair[1].question(), "b.test A");
        assertWatches2(*test_ctx, true, false);
    }
}

pub fn testStreamThatTakesAByteAtATime() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    pushSendRepeat(*test_ctx, SendResult{ ok: 1 }, 51);
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.resolve(RecordType.a, "b.test");
    let i: usize = 0;
    while (i < 51) : (i += 1) assertNothing(test_ctx.process(0, false, true));
    const pair = test_ctx.sentExactly(2);
    assertEqStr(pair[0].question(), "a.test A");
    assertEqStr(pair[1].question(), "b.test A");
    assertWatches2(*test_ctx, true, false);
}

fn twoOnAStream(): StreamRepliesState {
    let test_ctx = overTcp().tries(1).start();
    let replies = std.array_list.Managed(u8).init(std.heap.c_allocator);
    const names: [2][]const u8 = [ "a.test", "b.test" ];
    for (name of names) {
        let g = good(test_ctx.ask(name)); defer g.deinit();
        let framed = wire.frame(g.items); defer framed.deinit();
        replies.appendSlice(framed.items) catch @panic("OOM");
    }
    return StreamRepliesState{ test: move test_ctx, replies: move replies };
}

pub fn testStreamInPieces() {
    let probe_st = twoOnAStream();
    const total_len = probe_st.replies.items.len;
    probe_st.~init();

    let piece_size: usize = 1;
    while (piece_size <= total_len) : (piece_size += 1) {
        let st = twoOnAStream(); defer st.~init();
        let answers = std.array_list.Managed([]const u8).init(std.heap.c_allocator); defer answers.deinit();
        let offset: usize = 0;
        while (offset < st.replies.items.len) {
            const end = @min(offset + piece_size, st.replies.items.len);
            st.test.arrive(0, st.replies.items[offset..end]);
            for (ans of st.test.process(0, true, false)) answers.append(ans) catch @panic("OOM");
            offset = end;
        }
        assertEq2(answers.items, GOOD_STR, "2: 1.1.1.1/60");
        assertTrue(st.test.isIdle());
    }
}

pub fn testStreamIsReadOnce() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    const rands: [3]u16 = [ 7, 8, 7 ];
    for (r of rands) test_ctx.world().randoms.pushBack(r);
    const a = test_ctx.ask("a.test");
    * = test_ctx.ask("b.test");
    assertEq1(test_ctx.decline(a, wire.REFUSED), "EREFUSED");
    assertEqUsize(test_ctx.world().opened.items[0].receive_calls, 1);
    assertEq1(deliverGood(*test_ctx, test_ctx.ask("a.test")), "3: 1.1.1.1/60");
}

pub fn testStreamThatEnds() {
    let probe_st = twoOnAStream();
    const total_len = probe_st.replies.items.len;
    probe_st.~init();

    let end: usize = 1;
    while (end < total_len) : (end += 1) {
        let st = twoOnAStream(); defer st.~init();
        st.test.arrive(0, st.replies.items[0..end]);
        st.test.breakSocket(0);
        let answers = std.array_list.Managed([]const u8).init(std.heap.c_allocator); defer answers.deinit();
        for (ans of st.test.process(0, true, false)) answers.append(ans) catch @panic("OOM");
        for (ans of st.test.process(0, true, false)) answers.append(ans) catch @panic("OOM");
        const first: []const u8 = if (end < total_len / 2) "ECONNREFUSED" else GOOD_STR;
        assertEq2(answers.items, first, "2: ECONNREFUSED");
    }
}

pub fn testStreamWithMoreThanOneReadTakes() {
    let test_ctx = overTcp().start(); defer test_ctx.~init();
    let stream = std.array_list.Managed(u8).init(std.heap.c_allocator); defer stream.deinit();
    const names: [4][]const u8 = [ "a.test", "b.test", "c.test", "d.test" ];
    const empty: [0][]const u8 = undefined;
    for (name of names) {
        const query = test_ctx.ask(name);
        let pad_bytes = std.array_list.Managed(u8).init(std.heap.c_allocator); defer pad_bytes.deinit();
        pad_bytes.appendNTimes(0, usize(std.math.maxInt(u16)) - 52) catch @panic("OOM");
        let padding = wire.record(wire.HINFO, 60, pad_bytes.items); defer padding.deinit();
        let addr = wire.address("1.1.1.1", 60); defer addr.deinit();
        const ans: [2][]const u8 = [ addr.items, padding.items ];
        let msg = wire.reply(query.bytes.items, 0, [ ans[0..], empty[0..0], empty[0..0] ]); defer msg.deinit();
        assertEqUsize(msg.items.len, usize(std.math.maxInt(u16)));
        let framed = wire.frame(msg.items); defer framed.deinit();
        stream.appendSlice(framed.items) catch @panic("OOM");
    }
    test_ctx.arrive(0, stream.items);
    assertEqUsize(test_ctx.process(0, true, false).len + test_ctx.process(0, true, false).len, 4);
}

fn localFor(test_ctx: *Test, server: []const u8, local: []const u8): []const u8 {
    test_ctx.setLocalIp(local);
    * = test_ctx.client.cancel();
    * = setServers1(test_ctx, server);
    return test_ctx.localOfSocket(test_ctx.ask("a.test").socket);
}

pub fn testLocalAddress() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    assertEqStr(localFor(*test_ctx, "10.0.0.1:53", "1::1"), "");
    assertEqStr(localFor(*test_ctx, "[2::2]:53", "1.1.1.1"), "1::1");
    assertEqStr(localFor(*test_ctx, "10.0.0.1:53", "::"), "1.1.1.1");
    assertEqStr(localFor(*test_ctx, "[2::2]:53", "0.0.0.0"), "");
    assertEqStr(localFor(*test_ctx, "10.0.0.1:53", "::"), "");
}

fn oneRequestOfEachKind(): Test {
    let test_ctx = oneServer().start();
    * = test_ctx.resolve(RecordType.a, "a.test");
    * = test_ctx.lookup("b.test", Family.unspecified);
    * = test_ctx.reverse("1.1.1.1");
    * = test_ctx.nameInfo("2.2.2.2", 1);
    const five = test_ctx.sentExactly(5);
    * = test_ctx.decline(five[0], wire.TRUNCATED);
    let addr = wire.address("1.1.1.1", 60); defer addr.deinit();
    const ans: [1][]const u8 = [ addr.items ];
    * = test_ctx.answer(five[1], ans[0..]);
    assertTrue(test_ctx.client.hasRequests());
    * = test_ctx.sent();
    return move test_ctx;
}

pub fn testCancel() {
    let test_ctx = oneRequestOfEachKind(); defer test_ctx.~init();
    assertEq4(shown(test_ctx.client.cancel()), "2: ECANCELLED", "3: ECANCELLED", "4: ECANCELLED", "ECANCELLED");
    assertTrue(test_ctx.isIdle() && !test_ctx.client.hasRequests() && test_ctx.sent().len == 0);
    assertNothing(shown(test_ctx.client.cancel()));
    * = test_ctx.ask("a.test");
}

pub fn testClose() {
    let test_ctx = oneRequestOfEachKind(); defer test_ctx.~init();
    assertEq4(shown(test_ctx.client.close()), "2: EDESTRUCTION", "3: EDESTRUCTION", "4: EDESTRUCTION", "EDESTRUCTION");
}
