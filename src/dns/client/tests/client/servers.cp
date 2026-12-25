// Source: bun-v1.5.0 src/dns/client/tests/client/servers.rs | Eco: standalone
// Server selection, timeout backoff, latency tracking, rotation, and probing tests.

import dns from "../../lib.cp";
import machine from "./machine.cp";
import wire from "./wire.cp";

const Family = dns.Family;
const RecordType = dns.RecordType;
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

const FIRST: []const u8 = "10.0.0.1:53";
const SECOND: []const u8 = "10.0.0.2:53";
const THIRD: []const u8 = "10.0.0.3:53";

/// For the number that decides on a probe.
pub const LUCK: u16 = 10;
const NO_LUCK: u16 = 15;
const HOUR: u64 = 3600;
const DAY: u64 = 24 * HOUR;
const NS_PER_MS: u64 = 1_000_000;
const NS_PER_SEC: u64 = 1_000_000_000;

pub struct TimeoutAndSent {
    test: Test,
    sent: std.array_list.Managed(Sent),
    ~init() { _.sent.deinit(); _.test.~init(); }
}

pub struct AskedCase { asked: u64, expected: []const u64 }
pub struct LatencyCase { latency: u64, expected: [2]u64, overtime: u64 }
pub struct OvertimeCase { options: []const u8, repeats: usize }
pub struct MaxTimeoutCase { asked: u64?, max: u64, random: u16, expected: [4]u64 }
pub struct NextCheckCase { asked: u64?, max: u64?, check: u128 }
pub struct FollowLatencyCase { latencies: []const u64, expected: u64 }
pub struct TimeoutAt { seconds: u64, expected: u64 }
pub struct RecentLatencyStep { seconds: u64, latencies: []const u64, timeouts: []const TimeoutAt }
pub struct FailureLimitCase { first: usize, second: usize, best: []const u8 }
pub struct RotateFailStep { random: u16, expected: []const u8 }
pub struct SilentCase { first: []const u64, second: u64, expected: []const u8 }
pub struct ProbeDurationCase { asked: u64, answers: usize, expected: u64 }

fn assertTrue(c: bool) { if (!c) @panic("assertion failed"); }
fn assertEqU64(a: u64, b: u64) { if (a != b) @panic("u64 mismatch"); }
fn assertEqU128(a: u128, b: u128) { if (a != b) @panic("u128 mismatch"); }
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

fn assertEqStrList(actual: []const []const u8, expected: []const []const u8) {
    assertEqUsize(actual.len, expected.len);
    let i: usize = 0;
    while (i < actual.len) : (i += 1) assertEqStr(actual[i], expected[i]);
}

fn assertNothing(actual: []const []const u8) { assertEqStrList(actual, NOTHING[0..]); }
fn assertEq1(actual: []const []const u8, s0: []const u8) { const e: [1][]const u8 = [ s0 ]; assertEqStrList(actual, e[0..]); }
fn assertEq2(actual: []const []const u8, s0: []const u8, s1: []const u8) { const e: [2][]const u8 = [ s0, s1 ]; assertEqStrList(actual, e[0..]); }
fn assertEq3(actual: []const []const u8, s0: []const u8, s1: []const u8, s2: []const u8) { const e: [3][]const u8 = [ s0, s1, s2 ]; assertEqStrList(actual, e[0..]); }
fn assertEq4(actual: []const []const u8, s0: []const u8, s1: []const u8, s2: []const u8, s3: []const u8) { const e: [4][]const u8 = [ s0, s1, s2, s3 ]; assertEqStrList(actual, e[0..]); }
fn assertEqU64_3(a: []const u64, x0: u64, x1: u64, x2: u64) { const e: [3]u64 = [ x0, x1, x2 ]; assertEqU64Slice(a, e[0..]); }
fn assertEqU64_4(a: []const u64, x0: u64, x1: u64, x2: u64, x3: u64) { const e: [4]u64 = [ x0, x1, x2, x3 ]; assertEqU64Slice(a, e[0..]); }

fn setServers0(t: *Test): []const []const u8 { const e: [0][]const u8 = undefined; return t.setServers(e[0..0]); }
fn setServers1(t: *Test, s0: []const u8): []const []const u8 { const s: [1][]const u8 = [ s0 ]; return t.setServers(s[0..]); }
fn setServers2(t: *Test, s0: []const u8, s1: []const u8): []const []const u8 { const s: [2][]const u8 = [ s0, s1 ]; return t.setServers(s[0..]); }
fn setServers3(t: *Test, s0: []const u8, s1: []const u8, s2: []const u8): []const []const u8 { const s: [3][]const u8 = [ s0, s1, s2 ]; return t.setServers(s[0..]); }
fn setUnreach1(t: *Test, s0: []const u8) { const s: [1][]const u8 = [ s0 ]; t.setUnreachable(s[0..]); }
fn answerAsked(t: *Test, q: Sent): []const []const u8 { const a: [1][]const u8 = [ wire.ASKED ]; return t.answer(q, a[0..]); }

fn pushRandomRepeat(t: *Test, val: u16, count: usize) {
    let i: usize = 0;
    while (i < count) : (i += 1) t.world().randoms.pushBack(val);
}

fn allocFmt(allocator: std.mem.Allocator, comptime fmt: []const u8, args: auto): std.array_list.Managed(u8) {
    let buf = std.array_list.Managed(u8).init(allocator);
    buf.writer().print(fmt, args) catch @panic("OOM");
    return move buf;
}

fn askIdx(t: *Test, idx: usize): Sent {
    let name = allocFmt(std.heap.c_allocator, "{d}.test", .{ idx }); defer name.deinit();
    return t.ask(name.items);
}

/// Of each try, with the same number to make up the jitter from.
fn timeouts(move setup: Setup, random: u16): std.array_list.Managed(u64) {
    let test_ctx = setup.start(); defer test_ctx.~init();
    pushRandomRepeat(*test_ctx, random | 1, 99);
    * = test_ctx.ask("a.test");
    let out = std.array_list.Managed(u64).init(std.heap.c_allocator);
    while (!test_ctx.isIdle()) out.append(test_ctx.waitForTimeout()) catch @panic("OOM");
    return move out;
}

pub fn testTimeoutDoublesWithEachRound() {
    let t1 = timeouts(oneServer(), 0); defer t1.deinit();
    assertEqU64_4(t1.items, 2000, 4000, 8000, 16000);

    let t2 = timeouts(oneServer(), std.math.maxInt(u16)); defer t2.deinit();
    assertEqU64_4(t2.items, 2000, 2000, 4000, 8000);

    let t3 = timeouts(oneServer(), std.math.maxInt(u16) / 2); defer t3.deinit();
    assertEqU64_4(t3.items, 2000, 3001, 6001, 12001);

    let t4 = timeouts(twoServers().tries(2), 0); defer t4.deinit();
    assertEqU64_4(t4.items, 2000, 2000, 4000, 4000);
}

pub fn testTimeoutThatWasAskedFor() {
    const exp1: [2]u64 = [ 250, 500 ];
    const exp2: [2]u64 = [ 250, 500 ];
    const exp3: [2]u64 = [ 300, 600 ];
    const exp4: [2]u64 = [ 5000, 10000 ];
    const exp5: [3]u64 = [ 5000, 10000, 1 ];
    const exp6: [3]u64 = [ 5000, 10000, 20000 ];
    const cases: [6]AskedCase = [
        AskedCase{ asked: 1, expected: exp1[0..] },
        AskedCase{ asked: 250, expected: exp2[0..] },
        AskedCase{ asked: 300, expected: exp3[0..] },
        AskedCase{ asked: 5001, expected: exp4[0..] },
        AskedCase{ asked: 10001, expected: exp5[0..] },
        AskedCase{ asked: 31000, expected: exp6[0..] },
    ];
    for (c of cases) {
        let setup = resolvConf("options timeout:3").tries(2);
        let res = timeouts(setup.timeout(c.asked), 0); defer res.deinit();
        assertEqU64Slice(res.items, c.expected);
    }
    let setup = twoServers().tries(1).timeout(7000);
    let res = timeouts(move setup, 0); defer res.deinit();
    assertEqU64_3(res.items, 5000, 5000, 2000);
}

pub fn testTimeoutThatWasAskedForFollowsTheLatency() {
    const cases: [3]LatencyCase = [
        LatencyCase{ latency: 1, expected: [ 250, 500 ], overtime: 500 },
        LatencyCase{ latency: 150, expected: [ 750, 1500 ], overtime: 0 },
        LatencyCase{ latency: 900, expected: [ 4500, 9000 ], overtime: 0 },
    ];
    for (c of cases) {
        let variant: usize = 0;
        while (variant < 2) : (variant += 1) {
            let setup = if (variant == 0) oneServer().timeout(1000) else resolvConf("options timeout:1");
            let test_ctx = setup.tries(2).start(); defer test_ctx.~init();
            test_ctx.warmUp(c.latency);
            pushRandomRepeat(*test_ctx, 1, 9);
            assertEqU64(nextTimeout(*test_ctx), c.expected[0]);
            assertEqU64(test_ctx.waitForTimeout(), c.expected[1]);
            assertEqBool(test_ctx.isIdle(), c.overtime == 0);
            assertTrue(test_ctx.isIdle() || test_ctx.waitForTimeout() == c.overtime);
        }
    }
}

pub fn testOvertime() {
    const cases: [2]OvertimeCase = [
        OvertimeCase{ options: "", repeats: 1 },
        OvertimeCase{ options: "use-vc", repeats: 0 },
    ];
    for (c of cases) {
        let conf_text = allocFmt(std.heap.c_allocator, "options {s}", .{ c.options }); defer conf_text.deinit();
        let test_ctx = resolvConf(conf_text.items).tries(1).timeout(7000).start(); defer test_ctx.~init();
        const slow = test_ctx.ask("a.test");
        * = setServers2(*test_ctx, "127.0.0.1:53", SECOND);
        * = test_ctx.wait(4999);
        assertEqStr(test_ctx.servers()[0], "127.0.0.1:53");
        assertNothing(test_ctx.wait(1));
        assertEqStr(test_ctx.servers()[0], SECOND);
        const sent_items = test_ctx.sent();
        assertEqUsize(sent_items.len, c.repeats);
        for (it of sent_items) {
            assertEqUsize(it.socket, slow.socket);
            assertEqU64(it.id(), slow.id());
        }
        * = setServers1(*test_ctx, "127.0.0.1:53");
        assertEqUsize(test_ctx.ask("a.test").socket, 1);
        * = test_ctx.wait(1999);
        assertEq1(test_ctx.decline(slow, wire.NXDOMAIN), "ENOTFOUND");

        * = test_ctx.wait(3001);
        assertEqUsize(test_ctx.sent().len, c.repeats);
        const other = test_ctx.ask("b.test");
        * = test_ctx.decline(other, wire.NXDOMAIN);
        * = setServers2(*test_ctx, "127.0.0.1:53", SECOND);
        * = setServers2(*test_ctx, "127.0.0.1:53", SECOND);
        assertEq1(test_ctx.wait(2000), "2: ETIMEOUT");
        assertEqStr(test_ctx.servers()[0], "127.0.0.1:53");
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testNoOvertimeForWhatIsNotNeeded() {
    let test_ctx = oneServer().tries(1).timeout(7000).start(); defer test_ctx.~init();
    * = test_ctx.lookup("a.test", Family.unspecified);
    const pair = test_ctx.sentExactly(2);
    let addr = wire.address("1.1.1.1", 9); defer addr.deinit();
    const answers: [1][]const u8 = [ addr.items ];
    * = test_ctx.answer(pair[0], answers[0..]);
    assertEq1(test_ctx.wait(5000), "1.1.1.1/9");
    assertTrue(test_ctx.isIdle());
}

pub fn testLongestTimeoutThatWasAskedFor() {
    const cases: [6]MaxTimeoutCase = [
        MaxTimeoutCase{ asked: null, max: 5000, random: 0, expected: [ 2000, 4000, 5000, 5000 ] },
        MaxTimeoutCase{ asked: null, max: 5000, random: std.math.maxInt(u16), expected: [ 2000, 2000, 2500, 2500 ] },
        MaxTimeoutCase{ asked: null, max: 100, random: 0, expected: [ 100, 100, 100, 100 ] },
        MaxTimeoutCase{ asked: 9000, max: 9000, random: std.math.maxInt(u16), expected: [ 9000, 9000, 9000, 9000 ] },
        MaxTimeoutCase{ asked: 9000, max: 300, random: 0, expected: [ 300, 300, 300, 300 ] },
        MaxTimeoutCase{ asked: 40000, max: 45000, random: std.math.maxInt(u16), expected: [ 40000, 40000, 40000, 40000 ] },
    ];
    for (c of cases) {
        let setup = oneServer();
        setup.timeout_ms = c.asked;
        setup.max_timeout_ms = c.max;
        let res = timeouts(move setup, c.random); defer res.deinit();
        assertEqU64Slice(res.items, c.expected[0..]);
    }
}

pub fn testNextCheck() {
    const cases: [6]NextCheckCase = [
        NextCheckCase{ asked: null, max: null, check: 1000 },
        NextCheckCase{ asked: null, max: 500, check: 500 },
        NextCheckCase{ asked: 1, max: null, check: 250 },
        NextCheckCase{ asked: 700, max: 800, check: 700 },
        NextCheckCase{ asked: 9000, max: null, check: 1000 },
        NextCheckCase{ asked: 9000, max: 300, check: 300 },
    ];
    for (c of cases) {
        let setup = oneServer();
        setup.timeout_ms = c.asked;
        setup.max_timeout_ms = c.max;
        let test_ctx = setup.start(); defer test_ctx.~init();
        assertTrue(test_ctx.client.nextCheck() == null);
        * = test_ctx.tick(7);
        * = test_ctx.ask("a.test");
        assertEqU128(test_ctx.msToNextCheck(), c.check);
        * = test_ctx.tick(200);
        * = test_ctx.ask("b.test");
        assertEqU128(test_ctx.msToNextCheck(), c.check - 200);
        * = test_ctx.tick(u64(c.check) - 200);
        assertEqU128(test_ctx.msToNextCheck(), c.check);
    }
}

pub fn testTimerThatFiresEarlyEndsNothing() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    * = test_ctx.tick(500);
    * = test_ctx.ask("b.test");
    const steps: [5]u64 = [ 500, 1000, 500, 499, 1 ];
    const expected: [5]usize = [ 0, 1, 0, 0, 1 ];
    let counts: [5]usize = [ 0, 0, 0, 0, 0 ];
    let i: usize = 0;
    while (i < 5) : (i += 1) counts[i] = test_ctx.tick(steps[i]).len;
    assertEqUsizeSlice(counts[0..], expected[0..]);
}

pub fn testTimerThatFiresLate() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    assertNothing(test_ctx.tick(1500));
    assertEq1(test_ctx.tick(1500), "ETIMEOUT");
}

pub fn testManyRounds() {
    const asked_list: [2]u64? = [ null, std.math.maxInt(u64) ];
    for (asked of asked_list) {
        let setup = oneServer().tries(64);
        setup.timeout_ms = asked;
        let test_ctx = setup.start(); defer test_ctx.~init();
        * = test_ctx.ask("a.test");
        let i: usize = 1;
        while (i < 64) : (i += 1) assertNothing(test_ctx.wait(std.math.maxInt(u64)));
        assertEq1(test_ctx.wait(std.math.maxInt(u64)), "ETIMEOUT");
    }
}

pub fn testRoundsWithAListThatGotShorter() {
    let test_ctx = oneServer().tries(2).start(); defer test_ctx.~init();
    * = setServers3(*test_ctx, FIRST, SECOND, THIRD);
    let query = test_ctx.ask("a.test");
    let i: usize = 0;
    while (i < 5) : (i += 1) {
        assertNothing(test_ctx.wait(4000));
        query = test_ctx.sent()[0];
    }
    * = setServers1(*test_ctx, test_ctx.serverOf(query));
    pushRandomRepeat(*test_ctx, 1, 9);
    * = test_ctx.decline(query, wire.TRUNCATED);
    * = test_ctx.sentOne();
    assertEqU64(test_ctx.waitForTimeout(), 8000);
}

fn answerAfter(test_ctx: *Test, ms: u64, flags: u16) {
    const query = test_ctx.ask("a.test");
    test_ctx.world().now_ns += ms * NS_PER_MS;
    assertEqUsize(test_ctx.decline(query, flags).len, 1);
}

fn nextTimeout(test_ctx: *Test): u64 {
    * = test_ctx.ask("a.test");
    return test_ctx.waitForTimeout();
}

pub fn testTimeoutFollowsTheLatency() {
    const l1: [2]u64 = [ 100, 100 ];
    const l2: [3]u64 = [ 100, 200, 300 ];
    const l3: [3]u64 = [ 0, 0, 0 ];
    const l4: [3]u64 = [ 0, 0, 152 ];
    const l5: [3]u64 = [ 1900, 1900, 1900 ];
    const cases: [5]FollowLatencyCase = [
        FollowLatencyCase{ latencies: l1[0..], expected: 2000 },
        FollowLatencyCase{ latencies: l2[0..], expected: 1000 },
        FollowLatencyCase{ latencies: l3[0..], expected: 250 },
        FollowLatencyCase{ latencies: l4[0..], expected: 255 },
        FollowLatencyCase{ latencies: l5[0..], expected: 5000 },
    ];
    const flags_arr: [3]u16 = [ 0, wire.NXDOMAIN, 0 ];
    for (c of cases) {
        let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
        let i: usize = 0;
        while (i < c.latencies.len) : (i += 1) answerAfter(*test_ctx, c.latencies[i], flags_arr[i]);
        assertEqU64(nextTimeout(*test_ctx), c.expected);
    }

    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    let j: usize = 0;
    while (j < 3) : (j += 1) answerAfter(*test_ctx, 100, wire.REFUSED);
    assertEqU64(nextTimeout(*test_ctx), 2000);
}

fn at(test_ctx: *Test, seconds: u64) {
    test_ctx.world().now_ns = (20 * DAY + seconds) * NS_PER_SEC;
}

pub fn testRecentLatencyComesFirst() {
    let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
    const lat0: [3]u64 = [ 100, 100, 100 ];
    const to0: [0]TimeoutAt = undefined;
    const lat1: [3]u64 = [ 300, 300, 300 ];
    const to1: [1]TimeoutAt = [ TimeoutAt{ seconds: 70, expected: 1500 } ];
    const lat2: [1]u64 = [ 200 ];
    const to2: [2]TimeoutAt = [ TimeoutAt{ seconds: 130, expected: 1500 }, TimeoutAt{ seconds: 180, expected: 1000 } ];
    const lat3: [3]u64 = [ 500, 500, 500 ];
    const to3: [2]TimeoutAt = [ TimeoutAt{ seconds: 1000, expected: 2500 }, TimeoutAt{ seconds: 1800, expected: 1450 } ];
    const lat4: [3]u64 = [ 100, 100, 100 ];
    const to4: [2]TimeoutAt = [ TimeoutAt{ seconds: HOUR + 1800, expected: 500 }, TimeoutAt{ seconds: 2 * HOUR, expected: 1230 } ];
    const lat5: [3]u64 = [ 700, 700, 700 ];
    const to5: [2]TimeoutAt = [ TimeoutAt{ seconds: DAY + 2 * HOUR, expected: 3500 }, TimeoutAt{ seconds: 2 * DAY, expected: 1655 } ];
    const steps: [6]RecentLatencyStep = [
        RecentLatencyStep{ seconds: 0, latencies: lat0[0..], timeouts: to0[0..0] },
        RecentLatencyStep{ seconds: 60, latencies: lat1[0..], timeouts: to1[0..] },
        RecentLatencyStep{ seconds: 120, latencies: lat2[0..], timeouts: to2[0..] },
        RecentLatencyStep{ seconds: 900, latencies: lat3[0..], timeouts: to3[0..] },
        RecentLatencyStep{ seconds: HOUR, latencies: lat4[0..], timeouts: to4[0..] },
        RecentLatencyStep{ seconds: DAY, latencies: lat5[0..], timeouts: to5[0..] },
    ];
    for (step of steps) {
        at(*test_ctx, step.seconds);
        for (ms of step.latencies) answerAfter(*test_ctx, ms, 0);
        for (t of step.timeouts) {
            at(*test_ctx, t.seconds);
            assertEqU64(nextTimeout(*test_ctx), t.expected);
        }
    }
}

pub fn testHowLongLatencyIsRecent() {
    const periods: [4]u64 = [ 60, 900, HOUR, DAY ];
    for (period of periods) {
        let test_ctx = oneServer().tries(1).start(); defer test_ctx.~init();
        at(*test_ctx, 0);
        let i: usize = 0;
        while (i < 3) : (i += 1) answerAfter(*test_ctx, 100, 0);
        at(*test_ctx, period);
        i = 0;
        while (i < 3) : (i += 1) answerAfter(*test_ctx, 300, 0);
        at(*test_ctx, 2 * period - 1);
        assertEqU64(nextTimeout(*test_ctx), 1500);
        assertEqU64(nextTimeout(*test_ctx), 1000);
    }
}

pub fn testServersWithFewerFailuresComeFirst() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = setServers3(*test_ctx, FIRST, SECOND, THIRD);
    let query = test_ctx.ask("a.test");
    let asked = std.array_list.Managed([]const u8).init(std.heap.c_allocator); defer asked.deinit();
    let i: usize = 0;
    while (i < 4) : (i += 1) {
        asked.append(test_ctx.serverOf(query)) catch @panic("OOM");
        test_ctx.breakSocket(query.socket);
        * = test_ctx.process(query.socket, true, false);
        query = test_ctx.sentOne();
        * = test_ctx.wait(1);
    }
    assertEq4(asked.items, FIRST, SECOND, THIRD, FIRST);
    assertEq3(test_ctx.servers(), SECOND, THIRD, FIRST);
    * = test_ctx.decline(query, wire.SERVFAIL);
    assertEq3(test_ctx.servers(), SECOND, THIRD, FIRST);
}

pub fn testServersAtTheLimitTakeTurns() {
    let test_ctx = twoServers().tries(1).start(); defer test_ctx.~init();
    let round: usize = 0;
    while (round < 20) : (round += 1) {
        test_ctx.world().randoms.pushBack(NO_LUCK);
        const query = askIdx(*test_ctx, round);
        assertEqStr(test_ctx.serverOf(query), FIRST);
        * = test_ctx.wait(2000);
        assertEq2(test_ctx.servers(), SECOND, FIRST);
        * = test_ctx.wait(2000);
        * = test_ctx.sent();
    }
}

pub fn testServersAtTheLimitTakeTurnsInNoTime() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    answerAfter(*test_ctx, 0, wire.NXDOMAIN);
    let idx: usize = 0;
    while (idx < 20) : (idx += 1) * = askIdx(*test_ctx, idx);
    * = test_ctx.wait(2000);
    * = test_ctx.sent();
    test_ctx.setUnreachableSkippingFirst();
    assertNothing(test_ctx.wait(2000));
    assertEqUsize(test_ctx.sent().len, 20);
}

pub fn testFailuresAreCountedUpToALimit() {
    const cases: [5]FailureLimitCase = [
        FailureLimitCase{ first: 1, second: 1, best: FIRST },
        FailureLimitCase{ first: 2, second: 1, best: SECOND },
        FailureLimitCase{ first: 16, second: 15, best: SECOND },
        FailureLimitCase{ first: 17, second: 16, best: FIRST },
        FailureLimitCase{ first: 64, second: 64, best: FIRST },
    ];
    for (c of cases) {
        let test_ctx = twoServers().tries(1).start(); defer test_ctx.~init();
        * = test_ctx.askMany("test", c.first);
        * = test_ctx.wait(2000);
        const again = test_ctx.sent();
        for (it of again) assertEqStr(test_ctx.serverOf(it), SECOND);
        let i: usize = c.second;
        while (i < again.len) : (i += 1) * = test_ctx.decline(again[i], wire.REFUSED);
        * = test_ctx.wait(2000);
        assertEqStr(test_ctx.servers()[0], c.best);
        * = setServers2(*test_ctx, SECOND, FIRST);
        assertEqStr(test_ctx.servers()[0], c.best);
    }
}

/// What timed out at the first of `servers` has been sent to the second.
fn afterManyTimeouts(options: []const u8, servers: []const []const u8): TimeoutAndSent {
    let conf_text = allocFmt(std.heap.c_allocator, "options {s}", .{ options }); defer conf_text.deinit();
    let test_ctx = resolvConf(conf_text.items).start();
    * = test_ctx.setServers(servers[0..1]);
    let idx: usize = 0;
    while (idx < 20) : (idx += 1) * = askIdx(*test_ctx, idx);
    * = test_ctx.setServers(servers);
    * = test_ctx.wait(2000);
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator);
    for (it of test_ctx.sent()) sent.append(it) catch @panic("OOM");
    assertEqStr(test_ctx.serverOf(sent.items[0]), servers[1]);
    return TimeoutAndSent{ test: move test_ctx, sent: move sent };
}

/// Returns the server that got all of `sent` once more.
fn sentAgain(test_ctx: *Test, sent: *std.array_list.Managed(Sent)): []const u8 {
    const again = test_ctx.sent();
    assertEqUsize(again.len, sent.items.len);
    for (it of again) assertEqUsize(it.socket, again[0].socket);
    sent.clearRetainingCapacity();
    for (it of again) sent.append(it) catch @panic("OOM");
    return test_ctx.serverOf(sent.items[0]);
}

fn breakSocketOf(test_ctx: *Test, sent: *std.array_list.Managed(Sent)): []const u8 {
    test_ctx.breakSocket(sent.items[0].socket);
    assertNothing(test_ctx.process(sent.items[0].socket, true, false));
    return sentAgain(test_ctx, sent);
}

pub fn testSecondFailureOfASocketLeadsToAnotherServer() {
    const opt_list: [2][]const u8 = [ "", "rotate" ];
    const counts: [2]usize = [ 20, 21 ];
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    for (options of opt_list) {
        let way: usize = 0;
        while (way < 2) : (way += 1) {
            let state = afterManyTimeouts(options, two_srvs[0..]); defer state.~init();
            assertEqStr(breakSocketOf(*state.test, *state.sent), SECOND);
            if (way == 0) {
                assertNothing(state.test.processError(state.sent.items[0].socket));
            } else {
                state.test.world().send_results.pushBack(dns.SendResult{ fault: SocketFault.failed });
                assertNothing(state.test.resolve(RecordType.a, "a.test"));
            }
            const again = state.test.sent();
            assertEqUsize(again.len, counts[way]);
            for (it of again) assertEqStr(state.test.serverOf(it), FIRST);
            assertEq2(state.test.servers(), SECOND, FIRST);
        }
    }
}

pub fn testSocketsThatFailTogether() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    * = test_ctx.askMany("test", 20);
    * = test_ctx.wait(2000);
    const sent = test_ctx.sent();
    let idx: usize = 0;
    while (idx < 3) : (idx += 1) * = test_ctx.decline(sent[idx], wire.TRUNCATED);
    const stream = test_ctx.sentExactly(3)[0];
    * = test_ctx.decline(stream, wire.NXDOMAIN);
    * = test_ctx.wait(1);
    * = test_ctx.ask("a.test");
    const sockets: [2]usize = [ stream.socket, sent[0].socket ];
    const expected_counts: [2]usize = [ 2, 18 ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        assertNothing(test_ctx.processError(sockets[i]));
        const again = test_ctx.sent();
        assertEqUsize(again.len, expected_counts[i]);
        for (it of again) assertEqStr(test_ctx.serverOf(it), SECOND);
    }
}

pub fn testAnswersToOthersGiveNoThirdChance() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let state = afterManyTimeouts("", two_srvs[0..]); defer state.~init();
    * = state.test.decline(state.sent.orderedRemove(0), wire.TRUNCATED);
    * = state.test.decline(state.sent.orderedRemove(0), wire.TRUNCATED);
    const others = state.test.sent();
    const expected: [2][]const u8 = [ SECOND, FIRST ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        * = state.test.decline(others[i], wire.NXDOMAIN);
        assertEqStr(breakSocketOf(*state.test, *state.sent), expected[i]);
    }
}

pub fn testSecondChanceIsForAStreamThatHasWorked() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let s1 = afterManyTimeouts("use-vc", two_srvs[0..]); defer s1.~init();
    assertEqStr(breakSocketOf(*s1.test, *s1.sent), FIRST);

    let s2 = afterManyTimeouts("use-vc", two_srvs[0..]); defer s2.~init();
    * = s2.test.decline(s2.sent.orderedRemove(0), wire.NXDOMAIN);
    assertEqStr(breakSocketOf(*s2.test, *s2.sent), SECOND);
    assertEqStr(breakSocketOf(*s2.test, *s2.sent), FIRST);
}

pub fn testServersTakeTurnsAtFailingSockets() {
    const three_srvs: [3][]const u8 = [ FIRST, SECOND, THIRD ];
    let state = afterManyTimeouts("", three_srvs[0..]); defer state.~init();
    const expected: [7][]const u8 = [ THIRD, SECOND, THIRD, FIRST, SECOND, THIRD, SECOND ];
    for (exp of expected) assertEqStr(breakSocketOf(*state.test, *state.sent), exp);

    let owned = std.array_list.Managed(std.array_list.Managed(u8)).init(std.heap.c_allocator);
    defer {
        for (*item of owned.items) item.deinit();
        owned.deinit();
    }
    let slices = std.array_list.Managed([]const u8).init(std.heap.c_allocator); defer slices.deinit();
    let port: usize = 1;
    while (port <= 70) : (port += 1) {
        let s = allocFmt(std.heap.c_allocator, "10.0.0.1:{d}", .{ port });
        slices.append(s.items) catch @panic("OOM");
        owned.append(move s) catch @panic("OOM");
    }
    let big = afterManyTimeouts("", slices.items); defer big.~init();
    let k: usize = 2;
    while (k < slices.items.len) : (k += 1) assertEqStr(breakSocketOf(*big.test, *big.sent), slices.items[k]);
    k = 1;
    while (k < slices.items.len) : (k += 1) assertEqStr(breakSocketOf(*big.test, *big.sent), slices.items[k]);
}

pub fn testTimeoutLeadsToTheBest() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let s1 = afterManyTimeouts("", two_srvs[0..]); defer s1.~init();
    * = breakSocketOf(*s1.test, *s1.sent);
    * = breakSocketOf(*s1.test, *s1.sent);
    * = s1.test.wait(4000);
    assertEqStr(sentAgain(*s1.test, *s1.sent), SECOND);

    let s2 = afterManyTimeouts("", two_srvs[0..]); defer s2.~init();
    * = s2.test.wait(2000);
    * = s2.test.client.cancel();
    * = s2.test.sent();
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    sent.append(s2.test.ask("a.test")) catch @panic("OOM");
    const waits: [2]u64 = [ 2000, 4000 ];
    for (ms of waits) {
        assertEqStr(breakSocketOf(*s2.test, *sent), SECOND);
        * = s2.test.wait(ms);
        assertEqStr(sentAgain(*s2.test, *sent), FIRST);
    }
}

pub fn testWhatDoesNotUseUpTheSecondChance() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let way: usize = 0;
    while (way < 3) : (way += 1) {
        let state = afterManyTimeouts("", two_srvs[0..]); defer state.~init();
        if (way == 0) {
            let i: usize = 1;
            while (i < state.sent.items.len) : (i += 1) * = state.test.decline(state.sent.items[i], wire.NXDOMAIN);
            * = state.test.wait(2000);
        } else if (way == 1) {
            * = answerAsked(*state.test, state.sent.items[0]);
        } else {
            * = breakSocketOf(*state.test, *state.sent);
            * = state.test.decline(state.sent.items[0], wire.NXDOMAIN);
        }
        * = state.test.client.cancel();
        * = state.test.sent();
        let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
        sent.append(state.test.ask("a.test")) catch @panic("OOM");
        assertEqStr(breakSocketOf(*state.test, *sent), SECOND);
        assertEqStr(breakSocketOf(*state.test, *sent), FIRST);
    }
}

pub fn testBestOfTheOthers() {
    const three_srvs: [3][]const u8 = [ FIRST, SECOND, THIRD ];
    let state = afterManyTimeouts("", three_srvs[0..]); defer state.~init();
    * = breakSocketOf(*state.test, *state.sent);
    * = state.test.wait(2000);
    * = state.test.client.cancel();
    * = state.test.sent();
    assertEq3(state.test.servers(), SECOND, FIRST, THIRD);
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    sent.append(state.test.ask("a.test")) catch @panic("OOM");
    assertEqStr(breakSocketOf(*state.test, *sent), FIRST);
}

pub fn testRotateAfterAFailureOfASocket() {
    let test_ctx = resolvConf("nameserver 10.0.0.1 10.0.0.2 10.0.0.3 10.0.0.4\noptions rotate").start(); defer test_ctx.~init();
    test_ctx.world().randoms.pushBack(0);
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    sent.append(test_ctx.ask("a.test")) catch @panic("OOM");
    const steps: [5]RotateFailStep = [
        RotateFailStep{ random: 0, expected: SECOND },
        RotateFailStep{ random: 1, expected: "10.0.0.4:53" },
        RotateFailStep{ random: 0, expected: THIRD },
        RotateFailStep{ random: 2, expected: "10.0.0.4:53" },
        RotateFailStep{ random: 1, expected: SECOND },
    ];
    for (step of steps) {
        test_ctx.world().randoms.pushBack(step.random);
        assertEqStr(breakSocketOf(*test_ctx, *sent), step.expected);
    }
}

pub fn testRotateAtTheLimit() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    const exp0: [2][]const u8 = [ FIRST, SECOND ];
    const exp1: [1][]const u8 = [ SECOND ];
    let way: usize = 0;
    while (way < 2) : (way += 1) {
        let state = afterManyTimeouts("rotate", two_srvs[0..]); defer state.~init();
        * = state.test.wait(2000);
        * = state.test.client.cancel();
        * = state.test.sent();
        state.test.world().randoms.pushBack(NO_LUCK);
        state.test.world().randoms.pushBack(0);
        let query = state.test.ask("a.test");
        assertEqStr(state.test.serverOf(query), FIRST);
        const expected: []const []const u8 = if (way == 0) exp0[0..] else exp1[0..];
        for (exp of expected) {
            state.test.world().randoms.pushBack(1);
            if (way == 0) * = state.test.processError(query.socket) else * = answerAsked(*state.test, query);
            query = state.test.sentOne();
            assertEqStr(state.test.serverOf(query), exp);
        }
    }
}

pub fn testNoSocketForTheBest() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let state = afterManyTimeouts("", two_srvs[0..]); defer state.~init();
    * = state.test.client.cancel();
    setUnreach1(*state.test, SECOND);
    assertEq1(state.test.resolve(RecordType.a, "a.test"), "21: ECONNREFUSED");
    state.test.clearUnreachable();
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    sent.append(state.test.ask("a.test")) catch @panic("OOM");
    assertEqStr(breakSocketOf(*state.test, *sent), FIRST);
}

pub fn testNoSocketForTheOtherServer() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let state = afterManyTimeouts("", two_srvs[0..]); defer state.~init();
    setUnreach1(*state.test, FIRST);
    const before = state.test.world().connect_calls;
    let i: usize = 0;
    while (i < 4) : (i += 1) assertEqStr(breakSocketOf(*state.test, *state.sent), SECOND);
    assertEqUsize(state.test.world().connect_calls - before, 5);

    let test_ctx = twoServers().tries(64).start(); defer test_ctx.~init();
    setUnreach1(*test_ctx, SECOND);
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    let idx: usize = 0;
    while (idx < 20) : (idx += 1) sent.append(askIdx(*test_ctx, idx)) catch @panic("OOM");
    i = 0;
    while (i < 30) : (i += 1) * = breakSocketOf(*test_ctx, *sent);
    assertEqUsize(test_ctx.world().connect_calls, 61);
}

pub fn testEndOfAConnectionThatWorked() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    const opt_list: [2][]const u8 = [ "", "use-vc" ];
    for (options of opt_list) {
        let state = afterManyTimeouts(options, two_srvs[0..]); defer state.~init();
        let i: usize = 0;
        while (i < 3) : (i += 1) {
            * = state.test.decline(state.sent.orderedRemove(0), wire.NXDOMAIN);
            assertEqStr(breakSocketOf(*state.test, *state.sent), SECOND);
        }
    }

    let s2 = afterManyTimeouts("", two_srvs[0..]); defer s2.~init();
    * = breakSocketOf(*s2.test, *s2.sent);
    * = s2.test.decline(s2.sent.orderedRemove(0), wire.TRUNCATED);
    * = s2.test.sentOne();
    assertEqStr(breakSocketOf(*s2.test, *s2.sent), SECOND);

    let s3 = afterManyTimeouts("use-vc", two_srvs[0..]); defer s3.~init();
    const expected: [2][]const u8 = [ SECOND, FIRST ];
    for (exp of expected) {
        * = answerAsked(*s3.test, s3.sent.items[0]);
        * = s3.test.sentOne();
        assertEqStr(breakSocketOf(*s3.test, *s3.sent), exp);
    }
}

pub fn testStreamAfterAFailureOfASocket() {
    let t1 = oneServer().start(); defer t1.~init();
    const p1: [1]u64 = [ 5000 ];
    timeOut(*t1, p1[0..]);
    * = setServers2(*t1, FIRST, SECOND);
    let sent1 = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent1.deinit();
    sent1.append(t1.ask("b.test")) catch @panic("OOM");
    * = breakSocketOf(*t1, *sent1);
    * = breakSocketOf(*t1, *sent1);
    t1.world().randoms.pushBack(NO_LUCK);
    answerAfter(*t1, 0, wire.NXDOMAIN);
    * = t1.decline(sent1.items[0], wire.TRUNCATED);
    assertEqStr(t1.serverOf(t1.sentOne()), FIRST);

    let t2 = oneServer().start(); defer t2.~init();
    let sent2 = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent2.deinit();
    sent2.append(t2.ask("a.test")) catch @panic("OOM");
    let i: usize = 0;
    while (i < 3) : (i += 1) * = breakSocketOf(*t2, *sent2);
    * = t2.client.cancel();
    * = t2.ask("b.test");
    * = setServers2(*t2, FIRST, SECOND);
    let sent3 = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent3.deinit();
    sent3.append(t2.ask("c.test")) catch @panic("OOM");
    assertEqStr(breakSocketOf(*t2, *sent3), SECOND);
    assertEqStr(breakSocketOf(*t2, *sent3), SECOND);
    * = t2.wait(2000);
    * = t2.sentOne();
    * = t2.decline(sent3.items[0], wire.TRUNCATED);
    assertEqStr(t2.serverOf(t2.sentOne()), SECOND);
}

pub fn testMalformedReplyLeadsToAServerThatIsAsGood() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    const b = test_ctx.ask("b.test");
    const answers: [1][]const u8 = [ wire.ASKED ];
    const empty: [0][]const u8 = undefined;
    let rep = wire.reply(a.bytes.items, 0, [ answers[0..], empty[0..0], empty[0..0] ]); defer rep.deinit();
    test_ctx.arrive(a.socket, rep.items);
    assertEq1(test_ctx.decline(b, wire.NXDOMAIN), "2: ENOTFOUND");
    assertEq2(test_ctx.servers(), FIRST, SECOND);
    assertEqStr(test_ctx.serverOf(test_ctx.sentOne()), SECOND);

    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let state = afterManyTimeouts("", two_srvs[0..]); defer state.~init();
    let query = state.sent.items[0];
    let i: usize = 0;
    while (i < 6) : (i += 1) {
        assertNothing(answerAsked(*state.test, query));
        query = state.test.sentOne();
        assertEqStr(state.test.serverOf(query), SECOND);
    }
    assertEq1(answerAsked(*state.test, query), "EBADRESP");
}

/// Some queries to the only server time out, and some more after each pause.
fn timeOut(test_ctx: *Test, pauses: []const u64) {
    let step: usize = 0;
    while (step <= pauses.len) : (step += 1) {
        const ms: u64 = if (step == 0) 2000 else pauses[step - 1];
        * = test_ctx.wait(ms - 2000);
        let idx: usize = 0;
        while (idx < 3) : (idx += 1) * = askIdx(test_ctx, idx);
        * = test_ctx.wait(2000);
        * = test_ctx.client.cancel();
        * = test_ctx.sent();
    }
}

pub fn testServerThatHasLongBeenSilentGetsNoExtraTurn() {
    const f0: [2]u64 = [ 2500, 2500 ];
    const f1: [2]u64 = [ 2500, 2501 ];
    const f2: [2]u64 = [ 3000, 3000 ];
    const f3: [2]u64 = [ 3000, 3001 ];
    const f4: [1]u64 = [ HOUR * 1000 ];
    const f5: [2]u64 = [ HOUR * 1000, 2000 ];
    const cases: [6]SilentCase = [
        SilentCase{ first: f0[0..], second: 0, expected: FIRST },
        SilentCase{ first: f1[0..], second: 0, expected: SECOND },
        SilentCase{ first: f2[0..], second: 1000, expected: FIRST },
        SilentCase{ first: f3[0..], second: 1000, expected: SECOND },
        SilentCase{ first: f4[0..], second: 0, expected: FIRST },
        SilentCase{ first: f5[0..], second: 0, expected: SECOND },
    ];
    for (c of cases) {
        let test_ctx = oneServer().start(); defer test_ctx.~init();
        timeOut(*test_ctx, c.first);
        * = setServers2(*test_ctx, FIRST, SECOND);
        let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
        sent.append(test_ctx.ask("b.test")) catch @panic("OOM");
        assertEqStr(breakSocketOf(*test_ctx, *sent), SECOND);
        test_ctx.world().now_ns += c.second * NS_PER_MS;
        assertEqStr(breakSocketOf(*test_ctx, *sent), c.expected);
    }
}

pub fn testServerThatIsNotSilentGetsNoExtraTurn() {
    const empty_pauses: [0]u64 = undefined;
    let way: usize = 0;
    while (way < 2) : (way += 1) {
        let test_ctx = oneServer().start(); defer test_ctx.~init();
        timeOut(*test_ctx, empty_pauses[0..0]);
        const query = test_ctx.ask("a.test");
        if (way == 0) * = test_ctx.processError(query.socket) else * = answerAsked(*test_ctx, query);
        * = test_ctx.client.cancel();
        * = test_ctx.sent();
        * = setServers2(*test_ctx, FIRST, SECOND);
        let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
        sent.append(test_ctx.ask("b.test")) catch @panic("OOM");
        assertEqStr(breakSocketOf(*test_ctx, *sent), SECOND);
        assertEqStr(breakSocketOf(*test_ctx, *sent), SECOND);
    }
}

pub fn testAnswerEndsAnOutage() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const p1: [2]u64 = [ 4000, 4000 ];
    const p2: [1]u64 = [ 4000 ];
    timeOut(*test_ctx, p1[0..]);
    answerAfter(*test_ctx, 0, wire.NXDOMAIN);
    timeOut(*test_ctx, p2[0..]);
    * = setServers2(*test_ctx, FIRST, SECOND);
    let sent = std.array_list.Managed(Sent).init(std.heap.c_allocator); defer sent.deinit();
    sent.append(test_ctx.ask("b.test")) catch @panic("OOM");
    assertEqStr(breakSocketOf(*test_ctx, *sent), SECOND);
    assertEqStr(breakSocketOf(*test_ctx, *sent), FIRST);
}

pub fn testNewListAfterAFailureOfASocket() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    let state = afterManyTimeouts("", two_srvs[0..]); defer state.~init();
    * = setServers2(*state.test, SECOND, FIRST);
    * = breakSocketOf(*state.test, *state.sent);
    * = breakSocketOf(*state.test, *state.sent);
    assertNothing(setServers2(*state.test, THIRD, "10.0.0.4:53"));
    assertEqStr(sentAgain(*state.test, *state.sent), THIRD);
}

fn askWithRandoms(test_ctx: *Test, name: []const u8, randoms: []const u16): []const u8 {
    for (r of randoms) test_ctx.world().randoms.pushBack(r);
    return test_ctx.serverOf(test_ctx.ask(name));
}

pub fn testRotate() {
    let test_ctx = resolvConf("nameserver 10.0.0.1 10.0.0.2 10.0.0.3\noptions rotate").start(); defer test_ctx.~init();
    const exp_first: [4][]const u8 = [ FIRST, SECOND, THIRD, FIRST ];
    let i: u16 = 0;
    while (i < 4) : (i += 1) {
        let name = allocFmt(std.heap.c_allocator, "a{d}", .{ i }); defer name.deinit();
        const r1: [1]u16 = [ i ];
        assertEqStr(askWithRandoms(*test_ctx, name.items, r1[0..]), exp_first[i]);
    }
    test_ctx.breakSocket(1);
    * = test_ctx.process(1, true, false);
    * = test_ctx.sent();
    const exp_second: [3][]const u8 = [ FIRST, THIRD, FIRST ];
    i = 0;
    while (i < 3) : (i += 1) {
        let name = allocFmt(std.heap.c_allocator, "b{d}", .{ i }); defer name.deinit();
        const r2: [2]u16 = [ NO_LUCK, i ];
        assertEqStr(askWithRandoms(*test_ctx, name.items, r2[0..]), exp_second[i]);
    }
    assertEqUsize(setServers0(*test_ctx).len, 7);
    assertEq1(test_ctx.resolve(RecordType.a, "a.test"), "8: ENOSERVER");
}

/// The first of two servers failed `ms` ago.
pub fn afterAFailure(ms: u64): Test {
    let test_ctx = twoServers().start();
    * = test_ctx.ask("a.test");
    test_ctx.breakSocket(0);
    * = test_ctx.process(0, true, false);
    * = test_ctx.decline(test_ctx.sentOne(), wire.NXDOMAIN);
    * = test_ctx.wait(ms);
    return move test_ctx;
}

pub fn testProbe() {
    let test_ctx = afterAFailure(5000); defer test_ctx.~init();
    test_ctx.world().randoms.pushBack(LUCK);
    * = test_ctx.resolve(RecordType.a, "b.test");
    const pair = test_ctx.sentExactly(2);
    assertEqStr(test_ctx.serverOf(pair[0]), SECOND);
    assertEqStr(test_ctx.serverOf(pair[1]), FIRST);
    assertEqStr(pair[0].question(), pair[1].question());

    test_ctx.world().randoms.pushBack(LUCK);
    const next = test_ctx.ask("c.test");
    assertEq1(test_ctx.decline(next, wire.REFUSED), "3: EREFUSED");
    assertEq1(test_ctx.decline(pair[0], wire.REFUSED), "2: EREFUSED");
    assertTrue(!test_ctx.isIdle() && !test_ctx.client.hasRequests());

    assertNothing(test_ctx.decline(pair[1], wire.REFUSED));
    assertEq2(test_ctx.servers(), FIRST, SECOND);
    assertTrue(test_ctx.isIdle());
}

pub fn testProbeDoesNotLast() {
    const cases: [3]ProbeDurationCase = [
        ProbeDurationCase{ asked: 3000, answers: 0, expected: 3000 },
        ProbeDurationCase{ asked: 9000, answers: 0, expected: 5000 },
        ProbeDurationCase{ asked: 9000, answers: 3, expected: 500 },
    ];
    for (c of cases) {
        let setup = twoServers();
        setup.timeout_ms = c.asked;
        let test_ctx = setup.start(); defer test_ctx.~init();
        let i: usize = 0;
        while (i < c.answers) : (i += 1) answerAfter(*test_ctx, 100, 0);
        const query = test_ctx.ask("a.test");
        test_ctx.breakSocket(query.socket);
        * = test_ctx.process(query.socket, true, false);
        * = test_ctx.decline(test_ctx.sentOne(), wire.NXDOMAIN);
        * = test_ctx.wait(5000);
        const pair = askWithLuck(2, *test_ctx);
        * = test_ctx.decline(pair[0], wire.REFUSED);
        * = test_ctx.wait(c.expected - 1);
        assertTrue(!test_ctx.isIdle());
        * = test_ctx.wait(1);
        assertTrue(test_ctx.isIdle());
    }
}

pub fn testProbeIsForOneThatFailed() {
    let test_ctx = afterAFailure(6000); defer test_ctx.~init();
    * = setServers3(*test_ctx, FIRST, SECOND, THIRD);
    test_ctx.world().randoms.pushBack(LUCK);
    * = test_ctx.resolve(RecordType.a, "b.test");
    const pair = test_ctx.sentExactly(2);
    assertEqStr(test_ctx.serverOf(pair[0]), SECOND);
    assertEqStr(test_ctx.serverOf(pair[1]), FIRST);
}

pub fn testProbeNextToARetry() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    const a = test_ctx.ask("a.test");
    * = test_ctx.ask("b.test");
    * = test_ctx.wait(2000);
    const pair = test_ctx.sentExactly(2);
    assertEqStr(pair[0].question(), a.question());
    * = test_ctx.decline(pair[0], wire.REFUSED);
    * = test_ctx.decline(pair[1], wire.REFUSED);
    * = test_ctx.wait(5000);

    test_ctx.world().randoms.pushBack(NO_LUCK);
    * = test_ctx.ask("c.test");
    * = test_ctx.wait(2000);
    const pair2 = test_ctx.sentExactly(2);
    assertEqStr(test_ctx.serverOf(pair2[0]), SECOND);
    assertEqStr(test_ctx.serverOf(pair2[1]), FIRST);
    assertTrue(test_ctx.transportOf(pair2[1]) == Transport.udp);
    assertNothing(test_ctx.decline(pair2[1], wire.REFUSED));
    * = test_ctx.wait(2000);
    assertEqStr(test_ctx.serverOf(test_ctx.sentOne()), FIRST);
}

pub fn testProbeOverAStream() {
    const two_srvs: [2][]const u8 = [ FIRST, SECOND ];
    const opt_list: [2][]const u8 = [ "use-vc", "" ];
    let way: usize = 0;
    while (way < 2) : (way += 1) {
        let state = afterManyTimeouts(opt_list[way], two_srvs[0..]); defer state.~init();
        * = state.test.client.cancel();
        * = state.test.wait(5000);
        if (way == 0) {
            state.test.world().randoms.pushBack(LUCK);
            * = state.test.resolve(RecordType.a, "a.test");
        } else {
            const names: [2][]const u8 = [ "a.test", "b.test" ];
            let other: Sent = undefined;
            for (name of names) {
                state.test.world().randoms.pushBack(NO_LUCK);
                * = state.test.decline(state.test.ask(name), wire.TRUNCATED);
                other = state.test.sentOne();
            }
            * = state.test.decline(other, wire.NXDOMAIN);
            * = state.test.processError(other.socket);
        }
        const pair = state.test.sentExactly(2);
        assertEqStr(state.test.serverOf(pair[0]), SECOND);
        assertEqStr(state.test.serverOf(pair[1]), FIRST);
        assertTrue(state.test.transportOf(pair[0]) == Transport.tcp);
        assertTrue(state.test.transportOf(pair[1]) == Transport.tcp);
    }
}

pub fn testNoProbe() {
    const ms_arr: [2]u64 = [ 4999, 5000 ];
    const rand_arr: [2]u16 = [ LUCK, NO_LUCK ];
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        let test_ctx = afterAFailure(ms_arr[i]); defer test_ctx.~init();
        test_ctx.world().randoms.pushBack(rand_arr[i]);
        * = test_ctx.ask("b.test");
    }

    let t2 = afterAFailure(5000); defer t2.~init();
    * = setServers3(*t2, FIRST, SECOND, THIRD);
    t2.world().randoms.pushBack(NO_LUCK);
    * = t2.ask("b.test");
    * = t2.wait(2000);
    assertEqStr(t2.serverOf(t2.sentOne()), THIRD);

    let t3 = oneServer().tries(1).start(); defer t3.~init();
    * = t3.ask("a.test");
    * = t3.wait(2000);
    * = t3.wait(5000);
    t3.world().randoms.pushBack(LUCK);
    * = t3.ask("b.test");
}

/// The query and the probe.
fn askWithLuck(comptime N: usize, test_ctx: *Test): [N]Sent {
    test_ctx.world().randoms.pushBack(LUCK);
    * = test_ctx.resolve(RecordType.a, "b.test");
    return test_ctx.sentExactly(N);
}

pub fn testProbeForTheFirstOfTwoThatFailed() {
    let t1 = afterAFailure(1000); defer t1.~init();
    * = setServers3(*t1, FIRST, SECOND, THIRD);
    * = t1.processError(t1.ask("c.test").socket);
    * = t1.sentOne();
    * = askWithLuck(1, *t1);
    * = t1.client.cancel();
    * = t1.wait(4000);
    * = askWithLuck(2, *t1);

    let t2 = afterAFailure(0); defer t2.~init();
    let old = t2.ask("c.test");
    const new_q = t2.ask("d.test");
    * = t2.decline(old, wire.TRUNCATED);
    old = t2.sentOne();
    * = t2.wait(1000);
    * = t2.processError(old.socket);
    assertEqStr(t2.serverOf(t2.sentOne()), FIRST);
    * = t2.decline(new_q, wire.NXDOMAIN);
    * = t2.client.cancel();
    * = t2.wait(4000);
    * = askWithLuck(2, *t2);
}

pub fn testNoRoomForAProbe() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    * = test_ctx.wait(1999);
    setUnreach1(*test_ctx, FIRST);
    * = test_ctx.askMany("test", 63);
    * = test_ctx.wait(1);
    * = test_ctx.askMany("a.test", 63);
    * = setServers2(*test_ctx, FIRST, SECOND);
    test_ctx.world().now_ns += 5 * NS_PER_SEC;
    const next_check = test_ctx.client.nextCheck();
    * = askWithLuck(1, *test_ctx);
    assertTrue(test_ctx.client.nextCheck() == next_check);
}

pub fn testProbeThatFails() {
    let way: usize = 0;
    while (way < 4) : (way += 1) {
        let test_ctx = afterAFailure(5000); defer test_ctx.~init();
        const pair = askWithLuck(2, *test_ctx);
        * = test_ctx.decline(pair[0], wire.REFUSED);
        if (way == 0) {
            assertNothing(test_ctx.wait(2000));
        } else if (way == 1) {
            assertNothing(test_ctx.decline(pair[1], wire.TRUNCATED));
        } else if (way == 2) {
            assertNothing(answerAsked(*test_ctx, pair[1]));
        } else {
            test_ctx.breakSocket(pair[1].socket);
            assertNothing(test_ctx.process(pair[1].socket, true, false));
        }
        assertTrue(test_ctx.isIdle() && test_ctx.sent().len == 0);
        assertEq2(test_ctx.servers(), SECOND, FIRST);
    }
}

pub fn testProbeThatIsCalledOff() {
    let test_ctx = afterAFailure(5000); defer test_ctx.~init();
    * = askWithLuck(2, *test_ctx);
    assertEq1(shown(test_ctx.client.cancel()), "2: ECANCELLED");
    assertTrue(test_ctx.isIdle());
    * = test_ctx.wait(4999);
    * = askWithLuck(1, *test_ctx);
    * = test_ctx.client.cancel();
    * = test_ctx.wait(1);
    * = askWithLuck(2, *test_ctx);
    assertNothing(setServers1(*test_ctx, SECOND));
    assertTrue(test_ctx.sent().len == 0 && test_ctx.client.hasRequests());
    assertEqUsize(test_ctx.openSockets(), 1);
}

pub fn testNewList() {
    let test_ctx = oneServer().start(); defer test_ctx.~init();
    const list1: [6][]const u8 = [ SECOND, "[1::1]:0", SECOND, "10.0.0.2:54", "10.0.0.2:0", "[1::1]:53" ];
    * = test_ctx.setServers(list1[0..]);
    assertEq3(test_ctx.servers(), SECOND, "[1::1]:53", "10.0.0.2:54");
    * = setServers3(*test_ctx, "10.0.0.2:54", FIRST, SECOND);
    assertEq3(test_ctx.servers(), "10.0.0.2:54", FIRST, SECOND);
}

pub fn testServerThatStaysKeepsItsHistory() {
    let t1 = afterAFailure(0); defer t1.~init();
    * = setServers3(*t1, FIRST, THIRD, SECOND);
    assertEq3(t1.servers(), THIRD, SECOND, FIRST);

    let t2 = resolvConf("nameserver fe80::1%eth0").start(); defer t2.~init();
    const query = t2.ask("a.test");
    assertEqStr(t2.serverOf(query), "[fe80::1%7]:53");
    assertNothing(setServers2(*t2, FIRST, "[fe80::1]:53"));
    assertEq2(t2.servers(), FIRST, "[fe80::1%7]:53");
    assertEqUsize(t2.sent().len, 0);
    assertEq1(t2.decline(query, wire.REFUSED), "EREFUSED");
}

pub fn testServerThatIsBackTakesItsPlace() {
    let test_ctx = afterAFailure(5000); defer test_ctx.~init();
    * = setServers3(*test_ctx, SECOND, FIRST, THIRD);
    const pair = askWithLuck(2, *test_ctx);
    assertEq3(test_ctx.servers(), SECOND, THIRD, FIRST);
    * = test_ctx.decline(pair[1], wire.REFUSED);
    assertEq3(test_ctx.servers(), SECOND, FIRST, THIRD);
}

pub fn testQueriesLeaveAServerThatGoes() {
    let test_ctx = twoServers().start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    * = test_ctx.wait(1000);
    * = test_ctx.ask("b.test");
    * = test_ctx.wait(1000);
    * = test_ctx.sentOne();
    assertNothing(setServers1(*test_ctx, THIRD));
    const pair = test_ctx.sentExactly(2);
    assertEqStr(pair[0].question(), "b.test A");
    assertEqStr(pair[1].question(), "a.test A");
    assertEqStr(test_ctx.serverOf(pair[0]), THIRD);
    assertEqUsize(test_ctx.openSockets(), 1);
}

pub fn testShorterListThanTheTriesWereCountedFor() {
    let test_ctx = twoServers().tries(64).start(); defer test_ctx.~init();
    * = test_ctx.ask("a.test");
    let i: usize = 0;
    while (i < 100) : (i += 1) assertNothing(test_ctx.wait(std.math.maxInt(u64)));
    const sent = test_ctx.sent();
    const query = sent[sent.len - 1];
    assertNothing(setServers1(*test_ctx, test_ctx.serverOf(query)));
    assertNothing(test_ctx.decline(query, wire.TRUNCATED));
    assertEq1(test_ctx.decline(test_ctx.sentOne(), wire.REFUSED), "EREFUSED");
}

pub fn testNoServers() {
    let t1 = oneServer().start(); defer t1.~init();
    * = t1.ask("a.test");
    t1.breakSocket(0);
    * = t1.process(0, true, false);
    * = t1.resolve(RecordType.a, "b.test");
    assertEq2(setServers0(*t1), "ECONNREFUSED", "2: ETIMEOUT");
    assertNothing(t1.servers());
    assertEq1(t1.resolve(RecordType.a, "a.test"), "3: ENOSERVER");
    assertTrue(t1.isIdle());

    let t2 = resolvConf("search s").start(); defer t2.~init();
    * = t2.lookup("h", Family.unspecified);
    const pair = t2.sentExactly(2);
    * = t2.decline(pair[0], wire.NXDOMAIN);
    * = t2.ask("b.test");
    assertEq2(setServers0(*t2), "2: ETIMEOUT", "ENOSERVER");
}
