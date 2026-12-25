// Source: bun-v1.5.0 src/dns/client/tests/client/names.rs | Eco: standalone
import dns_client from "../../lib.cp";
import system from "../../system.cp";
import machine from "./machine.cp";
import wire from "./wire.cp";

const RecordType = dns_client.RecordType; const ByteBuf = system.ByteBuf; const NOTHING = machine.NOTHING;
const BEFORE: u16 = 36;

struct EncodeCase { text: []const u8, expected: []const u8 }

fn eqStr(a: []const u8, b: []const u8) { if (!std.mem.eql(u8, a, b)) @panic("names mismatch"); }
fn neStr(a: []const u8, b: []const u8) { if (std.mem.eql(u8, a, b)) @panic("names unexpected eq"); }
fn concatBufs(list: []const ByteBuf): ByteBuf {
    let out = ByteBuf.init();
    for (item of list) out.extendFromSlice(item.asSlice());
    return move out;
}

/// The name in the query for `text`, or the answer that takes no query.
fn encoded(text: []const u8): ByteBuf {
    let t = machine.oneServer().start();
    const answers = t.resolve(.a, text);
    const sent = t.sent();
    if (sent.len() == 1) {
        const raw = sent.asSlice()[0].bytes.asSlice();
        return machine.show(raw[12 .. raw.len - 4]);
    }
    return concatBufs(answers.asSlice());
}

/// The text of the PTR record with `data`, which comes after `before` at offset 36.
fn decoded(before: []const u8, data: []const u8): ByteBuf {
    let t = machine.oneServer().tries(1).start();
    if (t.resolve(.ptr, "a.test").len() != NOTHING.len) @panic("expected empty resolve");
    const answers: [2]ByteBuf = [wire.record(wire.HINFO, 60, before), wire.record(wire.PTR, 60, data)];
    return concatBufs(t.answer(t.sentOne(), answers[0..]).asSlice());
}

fn pointer(to: u16): ByteBuf { const arr: [1]u16 = [0xc000 | to]; return wire.numbers(arr[0..]); }
fn repeatByte(ch: u8, count: usize): ByteBuf {
    let out = ByteBuf.init();
    let i: usize = 0;
    while (i < count) : (i += 1) out.push(ch);
    return move out;
}

pub fn testToTheWire() {
    const good: [12]EncodeCase = [
        EncodeCase{ text: "", expected: "\\x00" }, EncodeCase{ text: ".", expected: "\\x00" },
        EncodeCase{ text: "a", expected: "\\x01a\\x00" }, EncodeCase{ text: "a.", expected: "\\x01a\\x00" },
        EncodeCase{ text: "aB.c-_/*9", expected: "\\x02ab\\x06c-_/*9\\x00" }, EncodeCase{ text: "a\\.b.c", expected: "\\x03a.b\\x01c\\x00" },
        EncodeCase{ text: "a\\.", expected: "\\x02a.\\x00" }, EncodeCase{ text: "\\a\\098\\046", expected: "\\x03ab.\\x00" },
        EncodeCase{ text: "onion", expected: "\\x05onion\\x00" }, EncodeCase{ text: "aonion", expected: "\\x06aonion\\x00" },
        EncodeCase{ text: "a.union", expected: "\\x01a\\x05union\\x00" }, EncodeCase{ text: "a.onion.b", expected: "\\x01a\\x05onion\\x01b\\x00" },
    ];
    for (c of good) eqStr(encoded(c.text).asSlice(), c.expected);
    const bad: [20][]const u8 = [
        "..", ".a", "a..", "a..b", "a b", "a\x00", "\xc3\xa9", "a:b", "\\", "a\\",
        "\\9", "\\09", "\\04a", "\\256", "\\260", "\\301", "\\000", "\\\\", "\\ ", ".onion",
    ];
    for (text of bad) eqStr(encoded(text).asSlice(), "EBADNAME");
    const onions: [5][]const u8 = ["a.onion", "a.b.OnIoN", "a.onion.", "a\\.onion", "\\.onion"];
    for (text of onions) eqStr(encoded(text).asSlice(), "ENOTFOUND");
}

pub fn testBytesOfAHostName() {
    let all = ByteBuf.init();
    let b: usize = 0;
    while (b <= 255) : (b += 1) if (dns_client.isHostnameByte(@intCast(b))) all.push(@intCast(b));
    eqStr(machine.show(all.asSlice()).asSlice(), "*-./0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz");
}

fn buildLongName(last_len: usize, suffix: []const u8): ByteBuf {
    let out = ByteBuf.init();
    const l63 = repeatByte('a', 63);
    out.extendFromSlice(l63.asSlice()); out.push('.'); out.extendFromSlice(l63.asSlice()); out.push('.');
    out.extendFromSlice(l63.asSlice()); out.push('.'); out.extendFromSlice(repeatByte('a', last_len).asSlice());
    out.extendFromSlice(suffix);
    return move out;
}

pub fn testLimitsToTheWire() {
    const l63 = repeatByte('a', 63);
    let exp63 = ByteBuf.fromSlice("?"); exp63.extendFromSlice(l63.asSlice()); exp63.extendFromSlice("\\x00");
    eqStr(encoded(l63.asSlice()).asSlice(), exp63.asSlice());
    const bad_lens: [5]usize = [64, 254, 255, 256, 300];
    for (len of bad_lens) {
        const lbl = repeatByte('a', len);
        eqStr(encoded(lbl.asSlice()).asSlice(), "EBADNAME");
        let with_dot = lbl.clone(); with_dot.extendFromSlice(".a");
        eqStr(encoded(with_dot.asSlice()).asSlice(), "EBADNAME");
    }
    const ends: [2][]const u8 = ["", "."];
    for (end of ends) {
        neStr(encoded(buildLongName(61, end).asSlice()).asSlice(), "EBADNAME");
        eqStr(encoded(buildLongName(62, end).asSlice()).asSlice(), "EBADNAME");
        let d126 = ByteBuf.init(); let i: usize = 0;
        while (i < 126) : (i += 1) d126.extendFromSlice("a.");
        d126.push('a'); d126.extendFromSlice(end);
        neStr(encoded(d126.asSlice()).asSlice(), "EBADNAME");
        let d127 = ByteBuf.init(); let j: usize = 0;
        while (j < 127) : (j += 1) d127.extendFromSlice("a.");
        d127.push('a'); d127.extendFromSlice(end);
        eqStr(encoded(d127.asSlice()).asSlice(), "EBADNAME");
    }
}

pub fn testToText() {
    const zero: [1]u8 = [0];
    eqStr(decoded("", zero[0..]).asSlice(), "");
    eqStr(decoded("", wire.name("A.b").asSlice()).asSlice(), "A.b");
    const parts: [3][]const u8 = ["\".;\\()@$", " !~", "\x00\x1f\x7f\x80\xc6\xc8\xff"];
    eqStr(decoded("", wire.labels(parts[0..]).asSlice()).asSlice(), "\\\"\\.\\;\\\\\\(\\)\\@\\$. !~.\\000\\031\\127\\128\\198\\200\\255");
}

pub fn testCompression() {
    eqStr(decoded("", wire.ASKED[0..]).asSlice(), "a.test");
    let xptr = ByteBuf.fromSlice("\x01x"); xptr.extendFromSlice(pointer(14).asSlice());
    eqStr(decoded("", xptr.asSlice()).asSlice(), "x.test");
    eqStr(decoded("", pointer(19).asSlice()).asSlice(), "");
    let chain = ByteBuf.fromSlice("\x01y"); chain.extendFromSlice(wire.ASKED[0..]);
    chain.extendFromSlice("\x01z"); chain.extendFromSlice(pointer(BEFORE).asSlice());
    eqStr(decoded(chain.asSlice(), pointer(BEFORE + 4).asSlice()).asSlice(), "z.y.a.test");
}

pub fn testPointersLeadBack() {
    const data_off: u16 = BEFORE + 12;
    const targets: [6]u16 = [0, 11, data_off, data_off + 1, data_off + 2, 0x3fff];
    for (to of targets) eqStr(decoded("", pointer(to).asSlice()).asSlice(), "EBADRESP");
    let after_label = ByteBuf.fromSlice("\x01x"); after_label.extendFromSlice(pointer(data_off).asSlice());
    eqStr(decoded("", after_label.asSlice()).asSlice(), "EBADRESP");
    let ahead = pointer(BEFORE + 2); ahead.extendFromSlice(wire.name("x").asSlice());
    eqStr(decoded(ahead.asSlice(), pointer(BEFORE).asSlice()).asSlice(), "EBADRESP");
}

pub fn testWhatAPointerLeadsTo() {
    const bads: [5][1]u8 = [[0x40], [0x80], [63], [13], [14]];
    for (b of bads) eqStr(decoded(b[0..], pointer(BEFORE).asSlice()).asSlice(), "EBADRESP");
    let before: [157]u8 = @splat(0);
    eqStr(decoded(before[0..], pointer(0xc0).asSlice()).asSlice(), "");
    before[156] = 13;
    eqStr(decoded(before[0..], pointer(0xc0).asSlice()).asSlice(), "EBADRESP");
}

fn buildInlineLong(last_len: usize): ByteBuf {
    const a = repeatByte('a', 63); const b = repeatByte('b', 63);
    const c = repeatByte('c', 63); const d = repeatByte('d', last_len);
    const parts: [4][]const u8 = [a.asSlice(), b.asSlice(), c.asSlice(), d.asSlice()];
    return wire.labels(parts[0..]);
}

fn runChained(count: u16): ByteBuf {
    let before = ByteBuf.fromSlice(wire.ASKED[0..]);
    let link: u16 = 0;
    while (link + 2 < count) : (link += 1) before.extendFromSlice(pointer(BEFORE + 2 * link).asSlice());
    return decoded(before.asSlice(), pointer(BEFORE + 2 * (count - 2)).asSlice());
}

pub fn testLimitsToText() {
    if (decoded("", buildInlineLong(61).asSlice()).len() != 253) @panic("expected 253");
    eqStr(decoded("", buildInlineLong(62).asSlice()).asSlice(), "EBADRESP");
    let xp = ByteBuf.fromSlice("\x01x"); xp.extendFromSlice(pointer(BEFORE).asSlice());
    if (decoded(buildInlineLong(59).asSlice(), xp.asSlice()).len() != 253) @panic("expected 253");
    eqStr(decoded(buildInlineLong(60).asSlice(), xp.asSlice()).asSlice(), "EBADRESP");
    eqStr(runChained(128).asSlice(), "a.test");
    eqStr(runChained(129).asSlice(), "EBADRESP");
}

pub fn testEachNameOfARecord() {
    const good = wire.ASKED[0..]; const bad = pointer(0x3fff);
    const z2: [2]u8 = @splat(0); const z6: [6]u8 = @splat(0); const z7: [7]u8 = @splat(0); const times: [20]u8 = @splat(0);
    const kinds: [7]RecordType = [.cname, .ns, .mx, .srv, .naptr, .soa, .soa];
    let i: usize = 0;
    while (i < kinds.len) : (i += 1) {
        let data = ByteBuf.init();
        if (i == 0 || i == 1) { data.extendFromSlice(bad.asSlice()); }
        else if (i == 2) { data.extendFromSlice(z2[0..]); data.extendFromSlice(bad.asSlice()); }
        else if (i == 3) { data.extendFromSlice(z6[0..]); data.extendFromSlice(bad.asSlice()); }
        else if (i == 4) { data.extendFromSlice(z7[0..]); data.extendFromSlice(bad.asSlice()); }
        else if (i == 5) { data.extendFromSlice(bad.asSlice()); data.extendFromSlice(good); data.extendFromSlice(times[0..]); }
        else { data.extendFromSlice(good); data.extendFromSlice(bad.asSlice()); data.extendFromSlice(times[0..]); }
        let t = machine.oneServer().tries(1).start();
        * = t.resolve(kinds[i], "a.test");
        const rec: [1]ByteBuf = [wire.record(@intFromEnum(kinds[i]), 60, data.asSlice())];
        const answers = t.answer(t.sentOne(), rec[0..]);
        if (answers.len() != 1) @panic("expected 1 answer");
        eqStr(answers.asSlice()[0].asSlice(), "EBADRESP");
    }
}
