// Source: bun-v1.5.0 src/dns/client/tests/client/records.rs | Eco: standalone

import err_mod from "../../error.cp";
import message from "../../message.cp";
import system_mod from "../../system.cp";
import machine from "./machine.cp";
import wire from "./wire.cp";

const ByteBuf = system_mod.ByteBuf;
const DnsFault = err_mod.DnsFault;
const RecordType = message.RecordType;
const NOTHING = machine.NOTHING;

/// What a reply with these sections makes of a query for `kind`, which has one try.
fn outcome(allocator: std.mem.Allocator, kind: RecordType, flags: u16, a: []const ByteBuf, auth: []const ByteBuf, rest: []const ByteBuf): ByteBuf {
    let t = machine.oneServer(allocator).tries(1).start();
    std.debug.assert(t.resolve(kind, "a.test").eqlSlices(NOTHING));
    const query = t.sentOne();
    const rep = wire.reply(query.bytes.asSlice(), flags, a, auth, rest);
    const answers = t.deliver(query, rep.asSlice());
    std.debug.assert(t.isIdle());
    return answers.concat();
}

fn answered(allocator: std.mem.Allocator, kind: RecordType, answers: []const ByteBuf): ByteBuf {
    const empty: [0]ByteBuf = undefined;
    return outcome(allocator, kind, 0, answers, empty[0..0], empty[0..0]);
}

fn mx(preference: u16, host: []const u8): ByteBuf {
    const prefs: [1]u16 = [ preference ];
    let data = wire.numbers(prefs[0..1]);
    data.extendFromSlice(host);
    return wire.record(wire.MX, 60, data.asSlice());
}

fn srv(host: []const u8): ByteBuf {
    const nums: [3]u16 = [ 1, 2, 3 ];
    let data = wire.numbers(nums[0..3]);
    data.extendFromSlice(host);
    return wire.record(wire.SRV, 60, data.asSlice());
}

fn naptr(strings: [3][]const u8, replacement: []const u8): ByteBuf {
    const nums: [2]u16 = [ 10, 20 ];
    let data = wire.numbers(nums[0..2]);
    for (s of strings) data.extendFromSlice(wire.encodeString(s).asSlice());
    data.extendFromSlice(replacement);
    return wire.record(wire.NAPTR, 60, data.asSlice());
}

fn caa(flags: u8, tag: []const u8, value: []const u8): ByteBuf {
    let data = ByteBuf.init();
    data.push(flags);
    data.extendFromSlice(wire.encodeString(tag).asSlice());
    data.extendFromSlice(value);
    return wire.record(wire.CAA, 60, data.asSlice());
}

fn txt(strings: []const []const u8): ByteBuf {
    let data = ByteBuf.init();
    for (s of strings) data.extendFromSlice(wire.encodeString(s).asSlice());
    return wire.record(wire.TXT, 60, data.asSlice());
}

struct RecordCase { kind: RecordType, raw: ByteBuf, expected: []const u8, ~init() { _.raw.~init(); } }

fn oneOfEach(allocator: std.mem.Allocator): std.array_list.Managed(RecordCase) {
    let list = std.array_list.Managed(RecordCase).init(allocator);
    const txt_parts: [3][]const u8 = [ "a", "", "\x00\xff" ];
    const naptr_parts: [3][]const u8 = [ "u", "E2U", "!a!b!" ];
    const zero_rep: [1]u8 = [ 0 ];
    list.append(RecordCase{ kind: .a, raw: wire.address("1.2.3.4", 60), expected: "1.2.3.4/60" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .aaaa, raw: wire.address("1::2", 61), expected: "1::2/61" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .cname, raw: wire.record(wire.CNAME, 99, wire.name("c.test").asSlice()), expected: "c.test" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .mx, raw: mx(5, wire.name("m.test").asSlice()), expected: "5 m.test" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .ns, raw: wire.record(wire.NS, 60, wire.name("n.test").asSlice()), expected: "n.test" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .txt, raw: txt(txt_parts[0..3]), expected: "[\"a\", \"\", \"\\\\x00\\\\xff\"]" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .srv, raw: srv(wire.name("s.test").asSlice()), expected: "1 2 3 s.test" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .ptr, raw: wire.record(wire.PTR, 60, wire.name("p.test").asSlice()), expected: "p.test" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .naptr, raw: naptr(naptr_parts, zero_rep[0..1]), expected: "10 20 u E2U !a!b! " }) catch @panic("OOM");
    list.append(RecordCase{ kind: .soa, raw: wire.soa(60, 5), expected: "ns.test root.test 1 2 3 4 5" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .tlsa, raw: wire.record(wire.TLSA, 60, "\x03\x01\x02\x00\xff"), expected: "3 1 2 \\x00\\xff" }) catch @panic("OOM");
    list.append(RecordCase{ kind: .caa, raw: caa(128, "issue", "ca.test"), expected: "128 issue ca.test" }) catch @panic("OOM");
    return list;
}

fn freeCases(cases: *std.array_list.Managed(RecordCase)) { for (*c of cases.items) c.~init(); cases.deinit(); }

fn assertEqStr(actual: ByteBuf, expected: []const u8) { std.debug.assert(std.mem.eql(u8, actual.asSlice(), expected)); }

pub fn testQuery(allocator: std.mem.Allocator) {
    let t = machine.oneServer(allocator).start();
    t.world().randoms.append(0xabcd) catch @panic("OOM");
    * = t.resolve(.caa, "Ab.test");
    const header: [12]u8 = [ 0xab, 0xcd, 1, 0, 0, 1, 0, 0, 0, 0, 0, 0 ];
    let expected = ByteBuf.fromSlice(header[0..12]);
    expected.extendFromSlice("\x02ab\x04test\x00\x01\x01\x00\x01");
    assertEqStr(t.sentOne().bytes, expected.asSlice());
}

pub fn testEachType(allocator: std.mem.Allocator) {
    let cases = oneOfEach(allocator);
    defer freeCases(*cases);
    let all = std.array_list.Managed(ByteBuf).init(allocator);
    defer { for (*b of all.items) b.~init(); all.deinit(); }
    for (c of cases.items) all.append(c.raw.clone()) catch @panic("OOM");
    for (c of cases.items) {
        const pair: [2]ByteBuf = [ c.raw.clone(), c.raw.clone() ];
        defer { pair[0].~init(); pair[1].~init(); }
        let exp_twice = ByteBuf.fromSlice(c.expected);
        exp_twice.extendFromSlice(", ");
        exp_twice.extendFromSlice(c.expected);
        assertEqStr(answered(allocator, c.kind, pair[0..2]), exp_twice.asSlice());
        const single: [1]ByteBuf = [ c.raw.clone() ];
        defer single[0].~init();
        assertEqStr(answered(allocator, c.kind, single[0..1]), c.expected);
        assertEqStr(answered(allocator, c.kind, all.items), c.expected);
    }
}

pub fn testAny(allocator: std.mem.Allocator) {
    let cases = oneOfEach(allocator);
    defer freeCases(*cases);
    let all = std.array_list.Managed(ByteBuf).init(allocator);
    defer { for (*b of all.items) b.~init(); all.deinit(); }
    let expected = machine.StringList.init(allocator);
    for (c of cases.items) {
        all.insert(0, c.raw.clone()) catch @panic("OOM");
        let item = ByteBuf.fromSlice(machine.recordTypeName(c.kind));
        item.push(' ');
        item.extendFromSlice(c.expected);
        expected.push(move item);
    }
    assertEqStr(answered(allocator, .any_type, all.items), expected.join(", ").asSlice());
    const hinfo: [1]ByteBuf = [ wire.record(wire.HINFO, 60, "\x07RFC8482\x00") ];
    defer hinfo[0].~init();
    assertEqStr(answered(allocator, .any_type, hinfo[0..1]), "");
    const empty: [0]ByteBuf = undefined;
    assertEqStr(answered(allocator, .any_type, empty[0..0]), "ENODATA");
    const bad: [1]ByteBuf = [ wire.record(255, 60, "") ];
    defer bad[0].~init();
    assertEqStr(answered(allocator, .any_type, bad[0..1]), "EBADRESP");
}

pub fn testDataThatEndsEarly(allocator: std.mem.Allocator) {
    let cases = oneOfEach(allocator);
    defer freeCases(*cases);
    const pad_bytes: [64]u8 = @splat(0);
    for (c of cases.items) {
        // What follows a string of TXT, the tag of CAA or a byte of the data of TLSA is optional.
        const shortest: usize = switch (c.kind) {
            .txt => 2, .tlsa => 4, .caa => 7, else => c.raw.len() - 12,
        };
        let len: usize = 0;
        while (len < shortest) : (len += 1) {
            const cut = wire.record(@intFromEnum(c.kind), 60, c.raw.asSlice()[12 .. 12 + len]);
            const padding = wire.record(wire.HINFO, 60, pad_bytes[0..64]);
            const asked_kinds: [2]RecordType = [ c.kind, .any_type ];
            for (asked of asked_kinds) {
                const recs: [2]ByteBuf = [ cut.clone(), padding.clone() ];
                defer { recs[0].~init(); recs[1].~init(); }
                assertEqStr(answered(allocator, asked, recs[0..2]), "EBADRESP");
            }
        }
    }
}

pub fn testMessageThatEndsEarly(allocator: std.mem.Allocator) {
    let cases = oneOfEach(allocator);
    defer freeCases(*cases);
    for (c of cases.items) {
        let len: usize = 0;
        while (len < c.raw.len()) : (len += 1) {
            const part: [1]ByteBuf = [ ByteBuf.fromSlice(c.raw.asSlice()[0..len]) ];
            defer part[0].~init();
            assertEqStr(answered(allocator, c.kind, part[0..1]), "EBADRESP");
        }
    }
}

pub fn testWhatFollows(allocator: std.mem.Allocator) {
    const long_a_data: [5]u8 = @splat(1);
    const long_a: [1]ByteBuf = [ wire.record(@intFromEnum(RecordType.a), 60, long_a_data[0..5]) ];
    defer long_a[0].~init();
    assertEqStr(answered(allocator, .a, long_a[0..1]), "EBADRESP");

    const long_aaaa_data: [17]u8 = @splat(1);
    const long_aaaa: [1]ByteBuf = [ wire.record(@intFromEnum(RecordType.aaaa), 60, long_aaaa_data[0..17]) ];
    defer long_aaaa[0].~init();
    assertEqStr(answered(allocator, .aaaa, long_aaaa[0..1]), "EBADRESP");

    let trailing = wire.address("6.7.8.9", 60);
    const tail: [3]u8 = [ 0xff, 0xff, 0xff ];
    trailing.extendFromSlice(tail[0..3]);
    const tr_arr: [1]ByteBuf = [ move trailing ];
    defer tr_arr[0].~init();
    assertEqStr(answered(allocator, .a, tr_arr[0..1]), "6.7.8.9/60");
}

pub fn testOnlyWhatWasAskedForIsRead(allocator: std.mem.Allocator) {
    const other_kinds: [13]u16 = [
        wire.NS, wire.SOA, wire.PTR, wire.HINFO, wire.MX, wire.TXT,
        wire.AAAA, wire.SRV, wire.NAPTR, wire.OPT, wire.TLSA, wire.CAA, 65280,
    ];
    let answers = std.array_list.Managed(ByteBuf).init(allocator);
    defer { for (*b of answers.items) b.~init(); answers.deinit(); }
    for (k of other_kinds) answers.append(wire.record(k, 60, "")) catch @panic("OOM");
    answers.append(wire.address("1.2.3.4", 60)) catch @panic("OOM");
    assertEqStr(answered(allocator, .a, answers.items), "1.2.3.4/60");

    const good: [1]ByteBuf = [ wire.address("1.2.3.4", 60) ];
    defer good[0].~init();
    const cut_bytes: [1]u8 = [ 0xc0 ];
    const cut: [1]ByteBuf = [ ByteBuf.fromSlice(cut_bytes[0..1]) ];
    defer cut[0].~init();
    const empty: [0]ByteBuf = undefined;

    assertEqStr(outcome(allocator, .a, 0, good[0..1], cut[0..1], empty[0..0]), "1.2.3.4/60");
    assertEqStr(outcome(allocator, .a, 0, good[0..1], empty[0..0], cut[0..1]), "1.2.3.4/60");
    assertEqStr(outcome(allocator, .a, wire.NXDOMAIN, empty[0..0], cut[0..1], empty[0..0]), "ENOTFOUND");
    assertEqStr(outcome(allocator, .a, 0, empty[0..0], good[0..1], good[0..1]), "ENODATA");
    assertEqStr(outcome(allocator, .a, 0, good[0..1], good[0..1], empty[0..0]), "1.2.3.4/60");
}

fn amongOtherTypes(missing: RecordType): []const u8 {
    return switch (missing) {
        .a, .aaaa, .cname, .ns, .ptr => "ENODATA",
        .soa => "EBADRESP",
        .mx, .txt, .srv, .naptr, .tlsa, .caa, .any_type => "",
    };
}

pub fn testClasses(allocator: std.mem.Allocator) {
    let cases = oneOfEach(allocator);
    defer freeCases(*cases);
    for (c of cases.items) {
        const missing = amongOtherTypes(c.kind);
        const in_chaos = if (c.kind == .txt || c.kind == .caa) c.expected else missing;
        const r_chaos: [1]ByteBuf = [ wire.resource(wire.ASKED[0..], @intFromEnum(c.kind), wire.CHAOS, 60, c.raw.asSlice()[12..]) ];
        defer r_chaos[0].~init();
        assertEqStr(answered(allocator, c.kind, r_chaos[0..1]), in_chaos);
        const r_other: [1]ByteBuf = [ wire.resource(wire.ASKED[0..], @intFromEnum(c.kind), 4, 60, c.raw.asSlice()[12..]) ];
        defer r_other[0].~init();
        assertEqStr(answered(allocator, c.kind, r_other[0..1]), missing);
    }
}

pub fn testOwnerNamesAreSkipped(allocator: std.mem.Allocator) {
    const ip_bytes: [4]u8 = [ 1, 2, 3, 4 ];
    const o1: [1]u8 = [ 0 ];
    const o2_parts: [1][]const u8 = [ "a b\x00" ];
    const o2 = wire.labels(o2_parts[0..1]);
    const o3: [4]u8 = [ 1, 'x', 0xc0, 12 ];
    const owners: [3][]const u8 = [ o1[0..1], o2.asSlice(), o3[0..4] ];
    for (owner of owners) {
        const rec: [1]ByteBuf = [ wire.resource(owner, wire.A, wire.IN, 60, ip_bytes[0..4]) ];
        defer rec[0].~init();
        assertEqStr(answered(allocator, .a, rec[0..1]), "1.2.3.4/60");
    }
    const reserveds: [3]u8 = [ 0x40, 0x80, 0xbf ];
    for (reserved of reserveds) {
        const bad_owner: [2]u8 = [ reserved, 0 ];
        const rec: [1]ByteBuf = [ wire.resource(bad_owner[0..2], wire.A, wire.IN, 60, ip_bytes[0..4]) ];
        defer rec[0].~init();
        assertEqStr(answered(allocator, .a, rec[0..1]), "EBADRESP");
    }
}

pub fn testNothingOfTheType(allocator: std.mem.Allocator) {
    let cases = oneOfEach(allocator);
    defer freeCases(*cases);
    const alias: [1]ByteBuf = [ wire.record(wire.CNAME, 60, wire.name("c.test").asSlice()) ];
    defer alias[0].~init();
    const empty: [0]ByteBuf = undefined;
    for (c of cases.items) {
        const expected = switch (c.kind) {
            .a, .aaaa => "",
            .cname => "c.test",
            else => amongOtherTypes(c.kind),
        };
        assertEqStr(answered(allocator, c.kind, alias[0..1]), expected);
        assertEqStr(answered(allocator, c.kind, empty[0..0]), "ENODATA");
    }
}

pub fn testResponseCodes(allocator: std.mem.Allocator) {
    const expected_codes: [5][]const u8 = [ "EFORMERR", "ESERVFAIL", "ENOTFOUND", "ENOTIMP", "EREFUSED" ];
    const answers: [1]ByteBuf = [ wire.address("1.2.3.4", 60) ];
    defer answers[0].~init();
    const empty: [0]ByteBuf = undefined;
    let code: usize = 1;
    while (code < 16) : (code += 1) {
        const exp = if (code - 1 < expected_codes.len) expected_codes[code - 1] else "ESERVFAIL";
        assertEqStr(outcome(allocator, .a, u16(code), empty[0..0], empty[0..0], empty[0..0]), exp);
        assertEqStr(outcome(allocator, .a, u16(code), answers[0..1], empty[0..0], empty[0..0]), exp);
    }
}

pub fn testTimeToLive(allocator: std.mem.Allocator) {
    const c_name = wire.name("c.test");
    const answers: [4]ByteBuf = [
        wire.record(wire.CNAME, 30, c_name.asSlice()), wire.address("1.1.1.1", 60),
        wire.record(wire.CNAME, 20, c_name.asSlice()), wire.address("2.2.2.2", 10),
    ];
    defer { for (*b of answers) b.~init(); }
    assertEqStr(answered(allocator, .a, answers[0..4]), "1.1.1.1/20, 2.2.2.2/10");

    const extremes: [4]ByteBuf = [
        wire.address("::", 0), wire.address("::", 0x7fff_ffff),
        wire.address("::", 0x8000_0000), wire.address("::", std.math.maxInt(u32)),
    ];
    defer { for (*b of extremes) b.~init(); }
    assertEqStr(answered(allocator, .aaaa, extremes[0..4]), "::/0, ::/2147483647, ::/2147483647, ::/2147483647");
}

pub fn testAsManyAsFit(allocator: std.mem.Allocator) {
    let t = machine.oneServer(allocator).start();
    const query = t.ask("a.test");
    const count = (@as(usize, std.math.maxInt(u16)) - query.bytes.len()) / 16;
    let recs = std.array_list.Managed(ByteBuf).init(allocator);
    defer { for (*b of recs.items) b.~init(); recs.deinit(); }
    let expected = ByteBuf.init();
    let i: usize = 0;
    while (i < count) : (i += 1) {
        recs.append(wire.address("1.2.3.4", 60)) catch @panic("OOM");
        if (i > 0) expected.extendFromSlice(", ");
        expected.extendFromSlice("1.2.3.4/60");
    }
    const answers = t.answer(query, recs.items);
    std.debug.assert(answers.len() == 1);
    assertEqStr(answers.items.items[0], expected.asSlice());
}

pub fn testTextFields(allocator: std.mem.Allocator) {
    const r0: [1]ByteBuf = [ naptr([ "", "", "\xc3\xa9 ~" ], wire.ASKED[0..]) ];
    defer r0[0].~init();
    assertEqStr(answered(allocator, .naptr, r0[0..1]), "10 20   \\xc3\\xa9 ~ a.test");

    const bad_naptrs: [4][3][]const u8 = [
        [ "\xc3\xa9", "", "" ], [ "", "\xc3\xa9", "" ], [ "\n", "", "" ], [ "", "\n", "" ],
    ];
    for (parts of bad_naptrs) {
        const rec: [1]ByteBuf = [ naptr(parts, wire.ASKED[0..]) ];
        defer rec[0].~init();
        assertEqStr(answered(allocator, .naptr, rec[0..1]), "EBADRESP");
    }
    const controls: [3][]const u8 = [ "\x00", "\x1f", "\x7f" ];
    for (ctrl of controls) {
        const rn: [1]ByteBuf = [ naptr([ "", "", ctrl ], wire.ASKED[0..]) ];
        defer rn[0].~init();
        assertEqStr(answered(allocator, .naptr, rn[0..1]), "EBADRESP");
        const rc: [1]ByteBuf = [ caa(0, ctrl, "") ];
        defer rc[0].~init();
        assertEqStr(answered(allocator, .caa, rc[0..1]), "EBADRESP");
    }
    const c1: [1]ByteBuf = [ caa(0, "issue", "") ]; defer c1[0].~init();
    assertEqStr(answered(allocator, .caa, c1[0..1]), "0 issue ");
    const c2: [1]ByteBuf = [ caa(0, "a", "\x00\xff") ]; defer c2[0].~init();
    assertEqStr(answered(allocator, .caa, c2[0..1]), "0 a \\x00\\xff");
    const empty_s: [1][]const u8 = [ "" ];
    const t1: [1]ByteBuf = [ txt(empty_s[0..1]) ]; defer t1[0].~init();
    assertEqStr(answered(allocator, .txt, t1[0..1]), "[\"\"]");
    const t2: [1]ByteBuf = [ wire.record(wire.TXT, 60, "\x01a\x02b") ]; defer t2[0].~init();
    assertEqStr(answered(allocator, .txt, t2[0..1]), "EBADRESP");
    const c3: [1]ByteBuf = [ caa(0, "", "x") ]; defer c3[0].~init();
    assertEqStr(answered(allocator, .caa, c3[0..1]), "EBADRESP");
    const c4: [1]ByteBuf = [ caa(0, "\xe9", "x") ]; defer c4[0].~init();
    assertEqStr(answered(allocator, .caa, c4[0..1]), "EBADRESP");
}

fn makeHostRecord(kind: RecordType, host: []const u8): ByteBuf {
    return switch (kind) {
        .cname => wire.record(wire.CNAME, 60, host),
        .ns => wire.record(wire.NS, 60, host),
        .mx => mx(1, host),
        .srv => srv(host),
        else => unreachable,
    };
}

pub fn testTargetsAreHosts(allocator: std.mem.Allocator) {
    const good = wire.name("_a-1.b-.test");
    const odd_parts: [2][]const u8 = [ "a b", "test" ];
    const odd1 = wire.labels(odd_parts[0..2]);
    const odd2 = wire.name("-a.test");
    const odd3_parts: [1][]const u8 = [ "a.b" ];
    const odd3 = wire.labels(odd3_parts[0..1]);
    const odds: [3][]const u8 = [ odd1.asSlice(), odd2.asSlice(), odd3.asSlice() ];

    const kinds: [4]RecordType = [ .cname, .ns, .mx, .srv ];
    const prefixes: [4][]const u8 = [ "", "", "1 ", "1 2 3 " ];
    let ki: usize = 0;
    while (ki < 4) : (ki += 1) {
        const kind = kinds[ki];
        const before = prefixes[ki];
        for (odd_host of odds) {
            const single: [1]ByteBuf = [ makeHostRecord(kind, odd_host) ];
            defer single[0].~init();
            assertEqStr(answered(allocator, kind, single[0..1]), "EBADRESP");
            let left = ByteBuf.fromSlice(before);
            left.extendFromSlice("_a-1.b-.test");
            const pair1: [2]ByteBuf = [ makeHostRecord(kind, good.asSlice()), makeHostRecord(kind, odd_host) ];
            defer { pair1[0].~init(); pair1[1].~init(); }
            assertEqStr(answered(allocator, kind, pair1[0..2]), left.asSlice());
            const pair2: [2]ByteBuf = [ makeHostRecord(kind, odd_host), makeHostRecord(kind, good.asSlice()) ];
            defer { pair2[0].~init(); pair2[1].~init(); }
            assertEqStr(answered(allocator, kind, pair2[0..2]), if (kind == .cname) "EBADRESP" else left.asSlice());
        }
        const r_dash: [1]ByteBuf = [ makeHostRecord(kind, wire.name("a.-b").asSlice()) ];
        defer r_dash[0].~init();
        let exp_dash = ByteBuf.fromSlice(before);
        exp_dash.extendFromSlice("a.-b");
        assertEqStr(answered(allocator, kind, r_dash[0..1]), exp_dash.asSlice());

        const root_host: [1]u8 = [ 0 ];
        const r_root: [1]ByteBuf = [ makeHostRecord(kind, root_host[0..1]) ];
        defer r_root[0].~init();
        assertEqStr(answered(allocator, kind, r_root[0..1]), before);

        const wilds: [2][]const u8 = [ "*.test", "0/25.test" ];
        for (text of wilds) {
            const rw: [1]ByteBuf = [ makeHostRecord(kind, wire.name(text).asSlice()) ];
            defer rw[0].~init();
            assertEqStr(answered(allocator, kind, rw[0..1]), if (kind == .cname) text else "EBADRESP");
        }
    }
    const any_odd: [1]ByteBuf = [ wire.record(wire.NS, 60, odd1.asSlice()) ];
    defer any_odd[0].~init();
    assertEqStr(answered(allocator, .any_type, any_odd[0..1]), "");
}

/// RFC 6763 §4.1
pub fn testServiceInstance(allocator: std.mem.Allocator) {
    const parts: [2][]const u8 = [ "My Printer", "_ipp" ];
    const instance: [1]ByteBuf = [ wire.record(wire.PTR, 60, wire.labels(parts[0..2]).asSlice()) ];
    defer instance[0].~init();
    assertEqStr(answered(allocator, .ptr, instance[0..1]), "My Printer._ipp");
    assertEqStr(answered(allocator, .any_type, instance[0..1]), "PTR My Printer._ipp");
}

struct JsErrorCase { fault: DnsFault, errno: i32, code: []const u8 }

pub fn testErrorsForJavascript() {
    const cases: [21]JsErrorCase = [
        JsErrorCase{ fault: .ENODATA, errno: 1, code: "DNS_ENODATA" }, JsErrorCase{ fault: .EFORMERR, errno: 2, code: "DNS_EFORMERR" },
        JsErrorCase{ fault: .ESERVFAIL, errno: 3, code: "DNS_ESERVFAIL" }, JsErrorCase{ fault: .ENOTFOUND, errno: 4, code: "DNS_ENOTFOUND" },
        JsErrorCase{ fault: .ENOTIMP, errno: 5, code: "DNS_ENOTIMP" }, JsErrorCase{ fault: .EREFUSED, errno: 6, code: "DNS_EREFUSED" },
        JsErrorCase{ fault: .EBADQUERY, errno: 7, code: "DNS_EBADQUERY" }, JsErrorCase{ fault: .EBADNAME, errno: 8, code: "DNS_EBADNAME" },
        JsErrorCase{ fault: .EBADFAMILY, errno: 9, code: "DNS_EBADFAMILY" }, JsErrorCase{ fault: .EBADRESP, errno: 10, code: "DNS_EBADRESP" },
        JsErrorCase{ fault: .ECONNREFUSED, errno: 11, code: "DNS_ECONNREFUSED" }, JsErrorCase{ fault: .ETIMEOUT, errno: 12, code: "DNS_ETIMEOUT" },
        JsErrorCase{ fault: .ENOMEM, errno: 15, code: "DNS_ENOMEM" }, JsErrorCase{ fault: .EDESTRUCTION, errno: 16, code: "DNS_EDESTRUCTION" },
        JsErrorCase{ fault: .EBADSTR, errno: 17, code: "DNS_EBADSTR" }, JsErrorCase{ fault: .EBADFLAGS, errno: 18, code: "DNS_EBADFLAGS" },
        JsErrorCase{ fault: .EBADHINTS, errno: 20, code: "DNS_EBADHINTS" }, JsErrorCase{ fault: .ECANCELLED, errno: 24, code: "DNS_ECANCELLED" },
        JsErrorCase{ fault: .ESERVICE, errno: 25, code: "DNS_ESERVICE" }, JsErrorCase{ fault: .ENOSERVER, errno: 26, code: "DNS_ENOSERVER" },
        JsErrorCase{ fault: .EAI_AGAIN, errno: -3001, code: "DNS_EAI_AGAIN" },
    ];
    for (c of cases) {
        std.debug.assert(@intFromEnum(c.fault) == c.errno);
        std.debug.assert(std.mem.eql(u8, c.fault.code(), c.code));
    }
}
