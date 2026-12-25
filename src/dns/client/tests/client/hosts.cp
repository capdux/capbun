// Source: bun-v1.5.0 src/dns/client/tests/client/hosts.rs | Eco: standalone
import dns_client from "../../lib.cp";
import system from "../../system.cp";
import machine from "./machine.cp";

const Family = dns_client.Family; const FileStamp = dns_client.FileStamp; const ByteBuf = system.ByteBuf;
const HOSTS = machine.HOSTS; const NSSWITCH = machine.NSSWITCH; const Setup = machine.Setup; const Test = machine.Test;

struct HostExpect { host: []const u8, expected: []const u8 }
struct StampWait { seconds: i64, reads: usize }

fn hosts(text: []const u8): Test { return Setup.default().file(NSSWITCH, "hosts: files").file(HOSTS, text).start(); }
fn addresses(text: []const u8, host: []const u8): ByteBuf {
    let t = hosts(text);
    const list = t.lookup(host, .inet);
    let out = ByteBuf.init();
    for (item of list.asSlice()) out.extendFromSlice(item.asSlice());
    return move out;
}
fn eqStr(a: []const u8, b: []const u8) { if (!std.mem.eql(u8, a, b)) @panic("hosts mismatch"); }
fn eqOne(a: []const ByteBuf, b: []const u8) { if (a.len != 1) @panic("hosts len"); eqStr(a[0].asSlice(), b); }

pub fn testSyntax() {
    const text = "# 9.9.9.9 a\n\n\x00\xff\n 1.1.1.1\ta  B\r\n2.2.2.2 c # d\n3.3.3.3 e#f g\n4.4.4.4\n5.5.5 h\n5.5.5.05 h\nh 5.5.5.5\n6.6.6.6 \xe9 i! j\n7.7.7.7 k";
    const good: [7]HostExpect = [
        HostExpect{ host: "a", expected: "1.1.1.1/0" }, HostExpect{ host: "A", expected: "1.1.1.1/0" },
        HostExpect{ host: "b", expected: "1.1.1.1/0" }, HostExpect{ host: "c", expected: "2.2.2.2/0" },
        HostExpect{ host: "e", expected: "3.3.3.3/0" }, HostExpect{ host: "j", expected: "6.6.6.6/0" },
        HostExpect{ host: "k", expected: "7.7.7.7/0" },
    ];
    for (c of good) eqStr(addresses(text, c.host).asSlice(), c.expected);
    const bad: [7][]const u8 = ["a.", "d", "f", "g", "h", "i!", ""];
    for (h of bad) eqStr(addresses(text, h).asSlice(), "ENOTFOUND");
}

pub fn testLongNames() {
    const fits: [255]u8 = @splat('a');
    const long_name: [256]u8 = @splat('a');
    let text = ByteBuf.fromSlice("1.1.1.1 ");
    text.extendFromSlice(fits[0..]); text.push(' '); text.extendFromSlice(long_name[0..]);
    eqStr(addresses(text.asSlice(), fits[0..]).asSlice(), "1.1.1.1/0");
    eqStr(addresses(text.asSlice(), long_name[0..]).asSlice(), "ENOTFOUND");
    let t = hosts(text.asSlice());
    eqOne(t.reverse("1.1.1.1").asSlice(), fits[0..]);
}

pub fn testNamesOnSeveralLines() {
    const text = "1.1.1.1 a\n1.1.1.1 b A\n2.2.2.2 b\n3.3.3.3 C\n3.3.3.3 a c\n::4 a";
    eqStr(addresses(text, "a").asSlice(), "1.1.1.1/0, 3.3.3.3/0");
    eqStr(addresses(text, "b").asSlice(), "1.1.1.1/0, 2.2.2.2/0");
    eqStr(addresses(text, "c").asSlice(), "3.3.3.3/0");
    let t1 = hosts(text); eqOne(t1.lookup("a", .inet6).asSlice(), "::4/0");
    let t2 = hosts(text); eqOne(t2.lookup("b", .inet6).asSlice(), "ENOTFOUND");
    let t3 = hosts(text); eqOne(t3.lookup("a", .unspecified).asSlice(), "1.1.1.1/0, 3.3.3.3/0, ::4/0");
    let t4 = hosts(text); eqOne(t4.reverse("1.1.1.1").asSlice(), "b");
    let t5 = hosts(text); eqOne(t5.reverse("2.2.2.2").asSlice(), "b");
    let t6 = hosts(text); eqOne(t6.nameInfo("3.3.3.3", 80).asSlice(), "C, http");
    let t7 = hosts(text); eqOne(t7.reverse("4.4.4.4").asSlice(), "ENOTFOUND");
    let t8 = hosts("1.1.1.1 a b c b"); eqOne(t8.reverse("1.1.1.1").asSlice(), "b, c");
}

pub fn testManyNamesForAnAddress() {
    let lines = ByteBuf.init();
    let expected = ByteBuf.init();
    let i: usize = 0;
    while (i < 200) : (i += 1) {
        let nb: [16]u8 = undefined;
        const n = std.fmt.bufPrint(nb[0..], "h{d}", .{ i }) catch unreachable;
        if (i > 0) lines.extendFromSlice("\n0.0.0.0 ");
        lines.extendFromSlice(n);
        if (i >= 1 && i <= 100) {
            if (i > 1) expected.extendFromSlice(", ");
            expected.extendFromSlice(n);
        }
    }
    let text = ByteBuf.fromSlice("0.0.0.0 ");
    text.extendFromSlice(lines.asSlice()); text.extendFromSlice("\n0.0.0.0 "); text.extendFromSlice(lines.asSlice());
    let t = hosts(text.asSlice());
    eqOne(t.reverse("0.0.0.0").asSlice(), expected.asSlice());
    const sample: [4][]const u8 = ["h0", "h100", "h101", "h199"];
    for (n of sample) eqStr(addresses(text.asSlice(), n).asSlice(), "0.0.0.0/0");
    let text2 = ByteBuf.fromSlice("1.1.1.1 a\n");
    text2.extendFromSlice(text.asSlice()); text2.extendFromSlice(" a\n2.2.2.2 a\n0.0.0.0 a");
    eqStr(addresses(text2.asSlice(), "a").asSlice(), "1.1.1.1/0, 0.0.0.0/0, 2.2.2.2/0");
}

pub fn testReadAgainWhenItChanges() {
    let t = hosts("1.1.1.1 a");
    let step: usize = 0;
    while (step < 5) : (step += 1) {
        * = t.lookup("a", .inet); * = t.reverse("1.1.1.1");
        if (t.world().hosts_reads != step + 1) @panic("hosts_reads mismatch");
        if (stamp := t.world().stampMut(HOSTS)) {
            if (step == 0) stamp.modified += 1 else if (step == 1) stamp.modified -= 1
            else if (step == 2) stamp.size += 1 else if (step == 3) stamp.inode += 1 else stamp.device += 1;
        }
    }
}

pub fn testChangesWithinASecond() {
    let t = hosts("1.1.1.1 a");
    t.world().write(HOSTS, "2.2.2.2 a");
    eqOne(t.lookup("a", .inet).asSlice(), "2.2.2.2/0");
    t.world().write(HOSTS, "3.3.3.3 a");
    t.world().wall_clock += 1;
    eqOne(t.lookup("a", .inet).asSlice(), "2: 3.3.3.3/0");
    * = t.lookup("a", .inet);
    if (t.world().hosts_reads != 2) @panic("expected 2 hosts_reads");
}

pub fn testFileFromTheFuture() {
    let t = hosts("");
    t.world().write(HOSTS, "1.1.1.1 a");
    t.world().wall_clock -= 1;
    * = t.lookup("a", .inet); * = t.lookup("a", .inet);
    if (t.world().hosts_reads != 1) @panic("expected 1 hosts_read");
}

pub fn testFileThatComesAndGoes() {
    let t = hosts("1.1.1.1 a");
    eqOne(t.lookup("a", .inet).asSlice(), "1.1.1.1/0");
    const saved = t.world().removeFile(HOSTS).?;
    eqOne(t.lookup("a", .inet).asSlice(), "2: ENOTFOUND");
    t.world().insertFile(HOSTS, null, saved.stamp);
    eqOne(t.lookup("a", .inet).asSlice(), "3: ENOTFOUND");
    t.world().insertFile(HOSTS, saved.text, saved.stamp);
    eqOne(t.lookup("a", .inet).asSlice(), "4: 1.1.1.1/0");
    t.world().write(HOSTS, "2.2.2.2 a");
    eqOne(t.lookup("a", .inet).asSlice(), "5: 2.2.2.2/0");
    * = t.world().removeFile(HOSTS);
    eqOne(t.lookup("a", .inet).asSlice(), "6: ENOTFOUND");
}

pub fn testFileWithoutAStamp() {
    let t = hosts("1.1.1.1 a");
    t.world().has_no_stamps = true;
    t.world().wall_clock = 600;
    const steps: [3]StampWait = [StampWait{ seconds: 0, reads: 1 }, StampWait{ seconds: 59, reads: 1 }, StampWait{ seconds: 1, reads: 2 }];
    for (s of steps) {
        t.world().wall_clock += s.seconds;
        if (t.lookup("a", .inet).len() != 1) @panic("expected 1 result");
        if (!t.sent().isEmpty()) @panic("expected no sent queries");
        if (t.world().hosts_reads != s.reads) @panic("hosts_reads mismatch");
    }
}
