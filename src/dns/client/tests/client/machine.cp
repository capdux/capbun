// Source: bun-v1.5.0 src/dns/client/tests/client/machine.rs | Eco: standalone
//! A machine on which nothing happens unless a test says so.

import client_mod from "../../client.cp";
import lookup_mod from "../../lookup.cp";
import message from "../../message.cp";
import system_mod from "../../system.cp";
import wire from "./wire.cp";

const Answer = client_mod.Answer; const Answers = client_mod.Answers; const ByteBuf = system_mod.ByteBuf;
const Client = client_mod.Client; const Events = system_mod.Events; const Family = lookup_mod.Family;
const FileStamp = system_mod.FileStamp; const IpAddr = system_mod.IpAddr; const Name = message.Name;
const Options = client_mod.Options; const Record = message.Record; const RecordType = message.RecordType;
const Records = message.Records; const RecvResult = system_mod.RecvResult; const Route = system_mod.Route;
const SendResult = system_mod.SendResult; const SocketAddr = system_mod.SocketAddr; const SocketFault = system_mod.SocketFault;
const SocketId = system_mod.SocketId; const Transport = system_mod.Transport; const Variable = system_mod.Variable;
const NS_PER_MS: u64 = 1_000_000; const NS_PER_SEC: u64 = 1_000_000_000;

pub const HOSTS: []const u8 = "/etc/hosts"; pub const NSSWITCH: []const u8 = "/etc/nsswitch.conf";
pub const RESOLV_CONF: []const u8 = "/etc/resolv.conf";
const empty_nothing: [0][]const u8 = undefined; pub const NOTHING: []const []const u8 = empty_nothing[0..0];

pub struct StringList {
    items: std.array_list.Managed(ByteBuf),

    static fn init(allocator: std.mem.Allocator): StringList { return StringList{ items: std.array_list.Managed(ByteBuf).init(allocator) }; }
    fn len(): usize { return _.items.items.len; }
    fn isEmpty(): bool { return _.items.items.len == 0; }
    fn push(*_, move item: ByteBuf) { _.items.append(move item) catch @panic("OOM"); }
    fn pushSlice(*_, text: []const u8) { _.push(ByteBuf.fromSlice(text)); }
    fn extend(*_, move other: StringList) {
        let src = move other;
        for (*it of src.items.items) _.push(it.clone());
    }
    fn pop(*_): ByteBuf? { return if (_.items.items.len == 0) null else _.items.pop(); }
    fn join(sep: []const u8): ByteBuf {
        let out = ByteBuf.init();
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (i > 0 && sep.len > 0) out.extendFromSlice(sep);
            out.extendFromSlice(_.items.items[i].asSlice());
        }
        return move out;
    }
    fn concat(): ByteBuf { return _.join(""); }
    fn eqlSlices(expected: []const []const u8): bool {
        if (_.items.items.len != expected.len) return false;
        let i: usize = 0;
        while (i < expected.len) : (i += 1) {
            if (!std.mem.eql(u8, _.items.items[i].asSlice(), expected[i])) return false;
        }
        return true;
    }
    ~init() { for (*it of _.items.items) it.~init(); _.items.deinit(); }
}

pub struct InboxPacket { bytes: ByteBuf, sender: SocketAddr, ~init() { _.bytes.~init(); } }
pub union(enum) InboxItem {
    ok: InboxPacket,
    fault: SocketFault,
    ~init() { switch (_) { .ok => |*pkt| pkt.~init(), .fault => {} } }
}

pub struct Opened {
    id: SocketId, transport: Transport, server: SocketAddr, local: IpAddr?,
    is_open: bool, watches: std.array_list.Managed(bool), receive_calls: usize,
    /// What a stream took, less the whole frames.
    stream: ByteBuf, inbox: std.array_list.Managed(InboxItem),
    ~init() { _.watches.deinit(); _.stream.~init(); for (*e of _.inbox.items) e.~init(); _.inbox.deinit(); }
}

/// A message that got to a server.
pub struct Sent {
    /// Index in `World.opened`.
    socket: usize,
    bytes: ByteBuf,
    fn clone(): Sent { return Sent{ socket: _.socket, bytes: _.bytes.clone() }; }
    fn id(): u16 { const b = _.bytes.asSlice(); return (@as(u16, b[0]) << 8) | @as(u16, b[1]); }
    /// As in `example.com A`
    fn question(allocator: std.mem.Allocator): ByteBuf {
        let rest = _.bytes.asSlice()[12..];
        let labels = StringList.init(allocator);
        while (rest.len > 0 && rest[0] >= 1) {
            const label_len = @as(usize, rest[0]);
            labels.push(show(rest[1 .. 1 + label_len]));
            rest = rest[1 + label_len ..];
        }
        const kind = RecordType.fromRepr((@as(u16, rest[1]) << 8) | @as(u16, rest[2])).?;
        let out = labels.join(".");
        out.extendFromSlice(" ");
        out.extendFromSlice(recordTypeName(kind));
        return move out;
    }
    ~init() { _.bytes.~init(); }
}

pub struct FileEntry { content: ByteBuf?, stamp: FileStamp, ~init() { if (*c := _.content) c.~init(); } }
pub struct RouteEntry { ip: IpAddr, route: Route }
pub struct EnvVar { variable: Variable, value: []const u8 }

pub struct World {
    allocator: std.mem.Allocator, now_ns: u64, wall_clock: i64,
    /// Once they are used up, the numbers are odd and take long to repeat.
    randoms: std.array_list.Managed(u16), last_random: u16,
    /// But for those in `randoms`.
    has_no_randoms: bool, files: std.StringHashMap(FileEntry), has_no_stamps: bool,
    hosts_reads: usize, hostname: ([]const u8)?,
    /// An address that is not listed is unreachable.
    routes: std.array_list.Managed(RouteEntry), route_calls: usize,
    /// `connect` fails for these.
    unreachable_addrs: std.array_list.Managed(SocketAddr), socket_limit: usize?,
    connect_calls: usize, streams_take_time: bool,
    /// What the next calls of `send` return. `ok` has the most that a stream takes.
    send_results: std.array_list.Managed(SendResult), send_calls: usize,
    opened: std.array_list.Managed(Opened), closed: usize,
    free_ids: std.array_list.Managed(SocketId), sent: std.array_list.Managed(Sent),

    static fn init(allocator: std.mem.Allocator): World {
        return World{
            allocator: allocator, now_ns: 0, wall_clock: 0,
            randoms: std.array_list.Managed(u16).init(allocator), last_random: 0, has_no_randoms: false,
            files: std.StringHashMap(FileEntry).init(allocator), has_no_stamps: false, hosts_reads: 0, hostname: null,
            routes: std.array_list.Managed(RouteEntry).init(allocator), route_calls: 0,
            unreachable_addrs: std.array_list.Managed(SocketAddr).init(allocator), socket_limit: null,
            connect_calls: 0, streams_take_time: false,
            send_results: std.array_list.Managed(SendResult).init(allocator), send_calls: 0,
            opened: std.array_list.Managed(Opened).init(allocator), closed: 0,
            free_ids: std.array_list.Managed(SocketId).init(allocator),
            sent: std.array_list.Managed(Sent).init(allocator),
        };
    }

    fn write(*_, path: []const u8, text: []const u8) {
        const entry = FileEntry{ content: ByteBuf.fromSlice(text), stamp: FileStamp{ modified: _.wall_clock, size: u64(text.len), inode: 1, device: 1 } };
        if (prev := _.files.fetchPut(path, move entry) catch @panic("OOM")) { let old_val = prev.value; old_val.~init(); }
    }
    fn clearFileContent(*_, path: []const u8) {
        if (entry := _.files.getPtr(path)) { if (*c := entry.content) c.~init(); entry.content = null; }
    }
    fn setRoute(*_, ip: IpAddr, route: Route) {
        for (*r of _.routes.items) { if (r.ip.eql(ip)) { r.route = route; return; } }
        _.routes.append(RouteEntry{ ip: ip, route: route }) catch @panic("OOM");
    }
    fn findRoute(ip: IpAddr): Route {
        for (r of _.routes.items) { if (r.ip.eql(ip)) return r.route; }
        return .unreachable_route;
    }
    fn isUnreachable(addr: SocketAddr): bool {
        for (u of _.unreachable_addrs.items) { if (u.port == addr.port && u.ip.eql(addr.ip)) return true; }
        return false;
    }
    fn insertFreeId(*_, id: SocketId) {
        let i: usize = 0;
        while (i < _.free_ids.items.len) : (i += 1) {
            if (_.free_ids.items[i] == id) return;
            if (_.free_ids.items[i] > id) { _.free_ids.insert(i, id) catch @panic("OOM"); return; }
        }
        _.free_ids.append(id) catch @panic("OOM");
    }
    fn popFreeId(*_): SocketId? { return if (_.free_ids.items.len == 0) null else _.free_ids.orderedRemove(0); }

    ~init() {
        _.randoms.deinit();
        let it = _.files.valueIterator(); while (v := it.next()) v.~init();
        _.files.deinit(); _.routes.deinit(); _.unreachable_addrs.deinit(); _.send_results.deinit();
        for (*o of _.opened.items) o.~init(); _.opened.deinit();
        _.free_ids.deinit();
        for (*s of _.sent.items) s.~init(); _.sent.deinit();
    }
}

pub struct Handle {
    world: *World!,
    index: usize,
    is_connecting: bool,

    fn id(): SocketId { return unsafe { _.world.opened.items[_.index].id }; }
    fn isConnecting(): bool { return _.is_connecting; }

    fn send(*_, data: []const u8): SendResult {
        const w = unsafe { _.world };
        w.send_calls += 1;
        const room_res = if (w.send_results.items.len > 0) w.send_results.orderedRemove(0) else SendResult{ ok: std.math.maxInt(usize) };
        const room = switch (room_res) { .ok => |n| n, .fault => |f| return SendResult{ fault: f } };
        const opened = &w.opened.items[_.index];
        if (opened.transport == .udp) {
            w.sent.append(Sent{ socket: _.index, bytes: ByteBuf.fromSlice(data) }) catch @panic("OOM");
            return SendResult{ ok: data.len };
        }
        const len = @min(data.len, room);
        opened.stream.extendFromSlice(data[0..len]);
        while (opened.stream.len() >= 2) {
            const slice = opened.stream.asSlice();
            const frame_len = (@as(usize, slice[0]) << 8) | @as(usize, slice[1]);
            if (slice.len < 2 + frame_len) break;
            const msg = ByteBuf.fromSlice(slice[2 .. 2 + frame_len]);
            const remaining = ByteBuf.fromSlice(slice[2 + frame_len ..]);
            opened.stream.~init();
            opened.stream = move remaining;
            w.sent.append(Sent{ socket: _.index, bytes: move msg }) catch @panic("OOM");
        }
        return SendResult{ ok: len };
    }

    fn receive(*_, buffer: *ByteBuf): RecvResult {
        const w = unsafe { _.world };
        const opened = &w.opened.items[_.index];
        opened.receive_calls += 1;
        if (opened.inbox.items.len == 0) return RecvResult{ fault: .would_block };
        let next = opened.inbox.orderedRemove(0);
        switch (next) {
            .fault => |f| return RecvResult{ fault: f },
            .ok => |*pkt| {
                const room = if (buffer.cap_val > buffer.len_val) buffer.cap_val - buffer.len_val else 0;
                const slice = pkt.bytes.asSlice();
                if (slice.len > room) {
                    std.debug.assert(opened.transport == .tcp);
                    const tail = ByteBuf.fromSlice(slice[room..]);
                    opened.inbox.insert(0, InboxItem{ ok: InboxPacket{ bytes: move tail, sender: pkt.sender } }) catch @panic("OOM");
                    buffer.extendFromSlice(slice[0..room]);
                } else {
                    buffer.extendFromSlice(slice);
                }
                const sender = pkt.sender;
                pkt.~init();
                return RecvResult{ ok: if (opened.transport == .udp) sender else null };
            },
        }
    }

    fn watch(*_, writable: bool) {
        const w = unsafe { _.world };
        w.opened.items[_.index].watches.append(writable) catch @panic("OOM");
    }

    ~init() {
        const w = unsafe { _.world };
        w.opened.items[_.index].is_open = false;
        w.closed += 1;
        w.insertFreeId(w.opened.items[_.index].id);
    }
}

pub struct Machine {
    pub type SocketType = Handle;
    world: *World!,
    variables: std.array_list.Managed(EnvVar),

    fn now(): u64 { return unsafe { _.world.now_ns }; }
    fn wallClock(): i64 { return unsafe { _.world.wall_clock }; }

    fn random(*_): u16? {
        const w = unsafe { _.world };
        if (w.randoms.items.len > 0) return w.randoms.orderedRemove(0);
        w.last_random = (w.last_random +% 10) | 1;
        return if (!w.has_no_randoms) w.last_random else null;
    }

    fn connect(*_, transport: Transport, server: SocketAddr, local: IpAddr?): Handle? {
        const w = unsafe { _.world };
        w.connect_calls += 1;
        const open_count = w.opened.items.len - w.closed;
        if (w.isUnreachable(server)) return null;
        if (limit := w.socket_limit) { if (limit == open_count) return null; }
        const id = w.popFreeId() ?? (3 + w.opened.items.len);
        w.opened.append(Opened{
            id: id, transport: transport, server: server, local: local, is_open: true,
            watches: std.array_list.Managed(bool).init(w.allocator), receive_calls: 0,
            stream: ByteBuf.init(), inbox: std.array_list.Managed(InboxItem).init(w.allocator),
        }) catch @panic("OOM");
        return Handle{
            world: _.world, index: w.opened.items.len - 1,
            is_connecting: w.streams_take_time && transport == .tcp,
        };
    }

    fn route(*_, destination: IpAddr): Route { const w = unsafe { _.world }; w.route_calls += 1; return w.findRoute(destination); }
    fn readFile(path: []const u8): ByteBuf? {
        const w = unsafe { _.world };
        if (std.mem.eql(u8, path, HOSTS)) w.hosts_reads += 1;
        const entry = w.files.get(path) ?? return null;
        const content = entry.content ?? return null;
        return content.clone();
    }
    fn stamp(path: [:0]const u8): FileStamp? {
        const w = unsafe { _.world };
        const entry = w.files.get(path) ?? return null;
        return if (!w.has_no_stamps) entry.stamp else null;
    }
    fn variable(v: Variable): ([]const u8)? {
        for (ev of _.variables.items) { if (ev.variable == v) return ev.value; }
        return null;
    }
    fn hostname(): ByteBuf? { const w = unsafe { _.world }; if (h := w.hostname) return ByteBuf.fromSlice(h); return null; }

    fn interfaceIndex(ifname: []const u8): u32? { return if (std.mem.eql(u8, ifname, "eth0")) @as(u32, 7) else null; }
    fn serviceName(port: u16): ByteBuf? { return if (port == 80) ByteBuf.fromSlice("http") else null; }
    ~init() { _.variables.deinit(); }
}

pub fn recordTypeName(kind: RecordType): []const u8 {
    return switch (kind) {
        .a => "A", .aaaa => "AAAA", .cname => "CNAME", .mx => "MX", .ns => "NS",
        .txt => "TXT", .srv => "SRV", .ptr => "PTR", .naptr => "NAPTR", .soa => "SOA",
        .tlsa => "TLSA", .caa => "CAA", .any_type => "ANY",
    };
}

fn hexChar(nibble: u8): u8 { return if (nibble < 10) '0' + nibble else 'a' + (nibble - 10); }

pub fn show(bytes: []const u8): ByteBuf {
    let out = ByteBuf.init();
    for (b of bytes) {
        if (b == '\t') out.extendFromSlice("\\t")
        else if (b == '\r') out.extendFromSlice("\\r")
        else if (b == '\n') out.extendFromSlice("\\n")
        else if (b == '\\') out.extendFromSlice("\\\\")
        else if (b == '\'') out.extendFromSlice("\\'")
        else if (b == '"') out.extendFromSlice("\\\"")
        else if (b >= 0x20 && b <= 0x7e) out.push(b)
        else {
            const esc: [4]u8 = [ '\\', 'x', hexChar(b >> 4), hexChar(b & 0x0f) ];
            out.extendFromSlice(esc[0..4]);
        }
    }
    return move out;
}

fn showIp(ip: IpAddr): ByteBuf {
    let buf: [64]u8 = undefined;
    let out = ByteBuf.init();
    switch (ip) {
        .v4 => |octs| {
            const s = std.fmt.bufPrint(buf[0..], "{d}.{d}.{d}.{d}", .{ octs[0], octs[1], octs[2], octs[3] }) catch "";
            out.extendFromSlice(s);
        },
        .v6 => |octs| {
            const addr = std.net.Address.initIp6(octs, 0, 0, 0);
            const s = std.fmt.bufPrint(buf[0..], "{f}", .{ addr }) catch "";
            if (s.len >= 4 && s[0] == '[') {
                if (close := std.mem.lastIndexOfScalar(u8, s, ']')) {
                    out.extendFromSlice(s[1..close]);
                } else {
                    out.extendFromSlice(s);
                }
            } else {
                out.extendFromSlice(s);
            }
        },
    }
    return move out;
}

fn showSocketAddr(sa: SocketAddr): ByteBuf {
    let buf: [16]u8 = undefined;
    let ip_str = showIp(sa.ip);
    let out = ByteBuf.init();
    const is_v6 = switch (sa.ip) { .v6 => true, .v4 => false };
    if (is_v6) out.push('[');
    out.extendFromSlice(ip_str.asSlice());
    if (is_v6) out.push(']');
    const port_str = std.fmt.bufPrint(buf[0..], ":{d}", .{ sa.port }) catch "";
    out.extendFromSlice(port_str);
    return move out;
}

fn showName(name_val: Name): ByteBuf {
    let out = ByteBuf.init();
    let at = name_val.start;
    let first = true;
    while (at < name_val.message.len) {
        const b = name_val.message[at];
        if (b == 0) break;
        if (b >= 0xc0) { at = (@as(usize, b & 0x3f) << 8) | @as(usize, name_val.message[at + 1]); continue; }
        const label_len = @as(usize, b);
        if (!first) out.push('.');
        first = false;
        out.extendFromSlice(name_val.message[at + 1 .. at + 1 + label_len]);
        at += 1 + label_len;
    }
    return move out;
}

fn appendFmt(out: *ByteBuf, comptime fmt: []const u8, args: auto) {
    let buf: [256]u8 = undefined;
    out.extendFromSlice(std.fmt.bufPrint(buf[0..], fmt, args) catch "");
}

fn showRecord(rec: Record): ByteBuf {
    let out = ByteBuf.init();
    switch (rec) {
        .address => |a| {
            const ip_str = showIp(switch (a.ip) { .v4 => |v| IpAddr{ v4: v }, .v6 => |v| IpAddr{ v6: v } });
            out.extendFromSlice(ip_str.asSlice());
            appendFmt(*out, "/{d}", .{ a.ttl });
        },
        .name => |n| { const nm = showName(n); out.extendFromSlice(nm.asSlice()); },
        .mx => |m| {
            const ex = showName(m.exchange);
            appendFmt(*out, "{d} ", .{ m.preference });
            out.extendFromSlice(ex.asSlice());
        },
        .txt => |strings_in| {
            let strings = strings_in;
            out.push('[');
            let first = true;
            while (s := strings.next()) {
                if (!first) out.extendFromSlice(", ");
                first = false;
                const esc = show(s);
                out.push('"');
                for (ch of esc.asSlice()) { if (ch == '\\') out.extendFromSlice("\\\\") else out.push(ch); }
                out.push('"');
            }
            out.push(']');
        },
        .srv => |s| {
            const tgt = showName(s.target);
            appendFmt(*out, "{d} {d} {d} ", .{ s.priority, s.weight, s.port });
            out.extendFromSlice(tgt.asSlice());
        },
        .naptr => |n| {
            const f = show(n.flags); const sv = show(n.services);
            const rx = show(n.regexp); const rep = showName(n.replacement);
            appendFmt(*out, "{d} {d} ", .{ n.order, n.preference });
            out.extendFromSlice(f.asSlice()); out.push(' ');
            out.extendFromSlice(sv.asSlice()); out.push(' ');
            out.extendFromSlice(rx.asSlice()); out.push(' ');
            out.extendFromSlice(rep.asSlice());
        },
        .soa => |s| {
            const mn = showName(s.mname); const rn = showName(s.rname);
            out.extendFromSlice(mn.asSlice()); out.push(' '); out.extendFromSlice(rn.asSlice());
            appendFmt(*out, " {d} {d} {d} {d} {d}", .{ s.serial, s.refresh, s.retry, s.expire, s.minimum });
        },
        .tlsa => |t| {
            const d = show(t.data);
            appendFmt(*out, "{d} {d} {d} ", .{ t.cert_usage, t.selector, t.matching_type });
            out.extendFromSlice(d.asSlice());
        },
        .caa => |c| {
            const tg = show(c.tag); const vl = show(c.value);
            appendFmt(*out, "{d} ", .{ c.flags });
            out.extendFromSlice(tg.asSlice()); out.push(' '); out.extendFromSlice(vl.asSlice());
        },
    }
    return move out;
}

fn showRecords(allocator: std.mem.Allocator, recs: Records): StringList {
    let out = StringList.init(allocator);
    if (recs.asked() != .any_type) {
        let it = recs.of(recs.asked());
        while (rec := it.next()) out.push(showRecord(rec));
    } else {
        const kinds: [12]RecordType = [ .a, .aaaa, .cname, .mx, .ns, .txt, .srv, .ptr, .naptr, .soa, .tlsa, .caa ];
        for (kind of kinds) {
            let it = recs.of(kind);
            while (rec := it.next()) {
                let item = ByteBuf.fromSlice(recordTypeName(kind));
                item.push(' ');
                const body = showRecord(rec);
                item.extendFromSlice(body.asSlice());
                out.push(move item);
            }
        }
    }
    return move out;
}

fn showAnswer(allocator: std.mem.Allocator, answer: Answer): ByteBuf {
    switch (answer) {
        .fault => |f| return ByteBuf.fromSlice(@tagName(f)),
        .ok => |reply| {
            let items = StringList.init(allocator);
            switch (reply) {
                .records => |recs| { items.~init(); items = showRecords(allocator, recs); },
                .addresses => |all| {
                    for (a of all.items) {
                        let s = showIp(switch (a.ip) { .v4 => |v| IpAddr{ v4: v }, .v6 => |v| IpAddr{ v6: v } });
                        appendFmt(*s, "/{d}", .{ a.ttl });
                        items.push(move s);
                    }
                },
                .names => |names| { for (nm of names.items) items.push(show(nm.items)); },
                .name_info => |info| {
                    items.push(show(info.host.items));
                    if (svc := info.service) items.push(show(svc.items)) else items.pushSlice("-");
                },
            }
            return items.join(", ");
        },
    }
}

/// Each as in `2: 10.0.0.1/60`, without the number for the first request.
pub fn shown(allocator: std.mem.Allocator, move answers: Answers(usize)): StringList {
    let ans = move answers;
    defer { for (*entry of ans.items) entry.~init(); ans.deinit(); }
    let out = StringList.init(allocator);
    for (entry of ans.items) {
        const body = showAnswer(allocator, entry.answer);
        if (entry.request == 1) {
            out.push(body.clone());
        } else {
            let line = ByteBuf.init();
            appendFmt(*line, "{d}: ", .{ entry.request });
            line.extendFromSlice(body.asSlice());
            out.push(move line);
        }
    }
    return move out;
}

pub struct Setup {
    allocator: std.mem.Allocator, world: World, variables: std.array_list.Managed(EnvVar),
    timeout_ms: u64?, max_timeout_ms: u64?, tries_val: u32?,

    static fn init(allocator: std.mem.Allocator): Setup {
        return Setup{
            allocator: allocator, world: World.init(allocator),
            variables: std.array_list.Managed(EnvVar).init(allocator),
            timeout_ms: null, max_timeout_ms: null, tries_val: null,
        };
    }

    fn file(move _, path: []const u8, text: []const u8): Setup { let s = move _; s.world.write(path, text); return move s; }
    fn tries(move _, count: u32): Setup { let s = move _; s.tries_val = count; return move s; }
    fn timeout(move _, ms: u64): Setup { let s = move _; s.timeout_ms = ms; return move s; }

    fn start(move _): Test {
        let s = move _;
        s.world.now_ns = 1_000_000 * NS_PER_SEC; s.world.wall_clock += 10;
        let world_box = std.array_list.Managed(World).init(s.allocator);
        world_box.append(move s.world) catch @panic("OOM");
        const world_ptr: *World! = unsafe { &world_box.items[0] };
        let machine = Machine{ world: world_ptr, variables: move s.variables };
        const options = Options{
            timeout: if (t := s.timeout_ms) t * NS_PER_MS else null,
            max_timeout: if (mt := s.max_timeout_ms) mt * NS_PER_MS else null,
            tries: s.tries_val ?? 4,
        };
        return Test{ allocator: s.allocator, client: Client(Machine, usize).create(s.allocator, move machine, options), world_box: move world_box, requests: 0 };
    }

    ~init() { _.world.~init(); _.variables.deinit(); }
}

pub fn resolvConf(allocator: std.mem.Allocator, text: []const u8): Setup { return Setup.init(allocator).file(RESOLV_CONF, text); }
pub fn oneServer(allocator: std.mem.Allocator): Setup { return resolvConf(allocator, "nameserver 10.0.0.1"); }
pub fn twoServers(allocator: std.mem.Allocator): Setup { return resolvConf(allocator, "nameserver 10.0.0.1\nnameserver 10.0.0.2"); }

fn parseNetAddr(ip: []const u8, port: u16): std.net.Address { return std.net.Address.parseIp(ip, port) catch @panic("invalid ip"); }

fn parseSocketAddr(text: []const u8): SocketAddr {
    const colon = std.mem.lastIndexOfScalar(u8, text, ':') ?? @panic("missing port");
    const port = std.fmt.parseInt(u16, text[colon + 1 ..], 10) catch @panic("invalid port");
    const host_raw = text[0..colon];
    const host = if (host_raw.len >= 2 && host_raw[0] == '[') host_raw[1 .. host_raw.len - 1] else host_raw;
    const addr = parseNetAddr(host, port);
    if (addr.any.family == std.posix.AF.INET) return SocketAddr{ ip: IpAddr{ v4: @as([4]u8, @bitCast(addr.in.sa.addr)) }, port: port };
    return SocketAddr{ ip: IpAddr{ v6: addr.in6.sa.addr }, port: port };
}

/// Requests are numbered from 1.
pub struct Test {
    allocator: std.mem.Allocator,
    client: Client(Machine, usize),
    world_box: std.array_list.Managed(World),
    requests: usize,

    fn world(*_): *World! { return unsafe { &_.world_box.items[0] }; }
    fn nextRequest(*_): usize { _.requests += 1; return _.requests; }

    fn resolve(*_, kind: RecordType, name_bytes: []const u8): StringList { return shown(_.allocator, _.client.resolve(kind, name_bytes, _.nextRequest())); }
    fn lookup(*_, host: []const u8, family: Family): StringList { return shown(_.allocator, lookup_mod.lookup(*_.client, host, family, _.nextRequest())); }
    fn reverse(*_, ip: []const u8): StringList { return shown(_.allocator, lookup_mod.reverse(*_.client, parseNetAddr(ip, 0), _.nextRequest())); }
    fn nameInfo(*_, ip: []const u8, port: u16): StringList { return shown(_.allocator, lookup_mod.nameInfoLookup(*_.client, parseNetAddr(ip, 0), port, _.nextRequest())); }

    fn setServers(*_, srvs: []const []const u8): StringList {
        let specs = std.array_list.Managed(client_mod.IpAddrSpec).init(_.allocator);
        defer specs.deinit();
        for (s of srvs) {
            const sa = parseSocketAddr(s);
            const net_addr = switch (sa.ip) {
                .v4 => |v| std.net.Address.initIp4(v, sa.port),
                .v6 => |v| std.net.Address.initIp6(v, sa.port, 0, 0),
            };
            specs.append(client_mod.IpAddrSpec{ ip: net_addr, port: sa.port }) catch @panic("OOM");
        }
        return shown(_.allocator, _.client.setServers(specs.items));
    }

    fn servers(): StringList {
        let out = StringList.init(_.allocator);
        for (srv of _.client.serverList()) {
            let buf: [64]u8 = undefined;
            out.pushSlice(std.fmt.bufPrint(buf[0..], "{f}", .{ srv.address }) catch "");
        }
        return move out;
    }

    /// What got to a server since the last call.
    fn sent(*_): std.array_list.Managed(Sent) {
        const w = _.world();
        const taken = w.sent;
        w.sent = std.array_list.Managed(Sent).init(_.allocator);
        return taken;
    }

    fn sentOne(*_): Sent {
        let list = _.sent();
        std.debug.assert(list.items.len == 1);
        const item = list.orderedRemove(0);
        list.deinit();
        return move item;
    }

    fn sentExactly(*_, comptime N: usize): [N]Sent {
        let list = _.sent();
        std.debug.assert(list.items.len == N);
        let out: [N]Sent = undefined;
        let i: usize = 0;
        while (i < N) : (i += 1) out[i] = list.orderedRemove(0);
        list.deinit();
        return out;
    }

    /// Asks for the addresses of `name`, and returns the query.
    fn ask(*_, name_str: []const u8): Sent {
        std.debug.assert(_.resolve(.a, name_str).isEmpty());
        return _.sentOne();
    }

    /// Asks for the addresses of `count` names, and waits until all queries are out.
    fn askMany(*_, domain: []const u8, count: usize): std.array_list.Managed(Sent) {
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            let buf: [128]u8 = undefined;
            const qname = std.fmt.bufPrint(buf[0..], "{d}.{s}", .{ idx, domain }) catch @panic("fmt");
            std.debug.assert(_.resolve(.a, qname).isEmpty());
        }
        let all = _.sent();
        while (all.items.len < count) {
            std.debug.assert(_.wait(2).isEmpty());
            let more = _.sent();
            for (*s of more.items) all.append(move s.*) catch @panic("OOM");
            more.deinit();
        }
        return all;
    }

    /// Three answers, each after `ms`.
    fn warmUp(*_, ms: u64) {
        let i: usize = 0;
        while (i < 3) : (i += 1) {
            const query = _.ask("warm.test");
            _.world().now_ns += ms * NS_PER_MS;
            std.debug.assert(_.decline(query, 0).len() == 1);
        }
    }

    fn serverOf(*_, s: Sent): ByteBuf { return showSocketAddr(_.world().opened.items[s.socket].server); }
    fn transportOf(*_, s: Sent): Transport { return _.world().opened.items[s.socket].transport; }
    fn openSockets(*_): usize {
        let count: usize = 0;
        for (o of _.world().opened.items) { if (o.is_open) count += 1; }
        return count;
    }

    fn process(*_, socket: usize, readable: bool, writable: bool): StringList { return shown(_.allocator, _.client.process(_.world().opened.items[socket].id, Events{ readable: readable, writable: writable, failed: false })); }
    fn processError(*_, socket: usize): StringList { return shown(_.allocator, _.client.process(_.world().opened.items[socket].id, Events{ readable: true, writable: false, failed: true })); }
    fn arriveFrom(*_, socket: usize, bytes: []const u8, sender: []const u8) {
        _.world().opened.items[socket].inbox.append(InboxItem{ ok: InboxPacket{ bytes: ByteBuf.fromSlice(bytes), sender: parseSocketAddr(sender) } }) catch @panic("OOM");
    }
    fn arrive(*_, socket: usize, bytes: []const u8) {
        const opened = &_.world().opened.items[socket];
        opened.inbox.append(InboxItem{ ok: InboxPacket{ bytes: ByteBuf.fromSlice(bytes), sender: opened.server } }) catch @panic("OOM");
    }
    fn breakSocket(*_, socket: usize) { _.world().opened.items[socket].inbox.append(InboxItem{ fault: .failed }) catch @panic("OOM"); }

    /// `msg` comes in where `to` went out.
    fn deliver(*_, to: Sent, msg: []const u8): StringList {
        switch (_.transportOf(to)) {
            .udp => _.arrive(to.socket, msg),
            .tcp => { const framed = wire.frame(msg); _.arrive(to.socket, framed.asSlice()); },
        }
        return _.process(to.socket, true, false);
    }

    fn answer(*_, to: Sent, answers_list: []const ByteBuf): StringList {
        const empty: [0]ByteBuf = undefined;
        return _.deliver(to, wire.reply(to.bytes.asSlice(), 0, answers_list, empty[0..0], empty[0..0]).asSlice());
    }
    /// With nothing but `flags`.
    fn decline(*_, to: Sent, flags: u16): StringList {
        const empty: [0]ByteBuf = undefined;
        return _.deliver(to, wire.reply(to.bytes.asSlice(), flags, empty[0..0], empty[0..0], empty[0..0]).asSlice());
    }
    fn wait(*_, ms: u64): StringList {
        let answers = _.tick(ms);
        // Any event ends what has timed out.
        answers.extend(shown(_.allocator, _.client.process(std.math.maxInt(SocketId), Events{})));
        return move answers;
    }
    /// The timer fires.
    fn tick(*_, ms: u64): StringList { _.world().now_ns += ms * NS_PER_MS; return shown(_.allocator, _.client.processTimeouts()); }
    fn msToNextCheck(*_): u64 { return (_.client.nextCheck().? - _.world().now_ns) / NS_PER_MS; }

    /// Returns how long it took for the next message or answer to come out.
    fn waitForTimeout(*_): u64 {
        let elapsed: u64 = 1;
        while (true) : (elapsed += 1) {
            const ans = _.wait(1);
            let s = _.sent(); const has_sent = s.items.len > 0;
            for (*it of s.items) it.~init(); s.deinit();
            if (!ans.isEmpty() || has_sent) return elapsed;
        }
    }

    fn isIdle(*_): bool { const idle = _.client.nextCheck() == null; std.debug.assert(idle == (_.openSockets() == 0)); return idle; }
    ~init() { _.client.~init(); for (*w of _.world_box.items) w.~init(); _.world_box.deinit(); }
}
