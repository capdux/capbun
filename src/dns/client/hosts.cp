// Source: bun-v1.5.0 src/dns/client/hosts.rs | Eco: standalone
//! hosts(5)

import name from "./name.cp";
import system from "./system.cp";
const IpAddr = system.IpAddr; const FileStamp = system.FileStamp;
const System = system.System; const OwnedList = system.OwnedList; const ByteBuf = system.ByteBuf;

/// Block lists give one address thousands of names.
const MAX_ALIASES: usize = 100; const USUAL_LINE_LEN: usize = 32;
const WHITESPACE: []const u8 = " \t\n\r\x0b\x0c";

fn parseIpStrict(text: []const u8): IpAddr? {
    if (v4 := std.net.Address.parseIp4(text, 0) catch null) return IpAddr{ .v4 = @bitCast(v4.in.sa.addr) };
    if (v6 := std.net.Address.parseIp6(text, 0) catch null) return IpAddr{ .v6 = v6.in6.sa.addr };
    return null;
}

fn toLowerKey(buf: *[name.MAX_LEN]u8, host: []const u8): []const u8 {
    let i: usize = 0; while (i < host.len) : (i += 1) buf[i] = std.ascii.toLower(host[i]);
    return buf[0..host.len];
}

struct HostEntry { key: ByteBuf, ips: OwnedList(IpAddr) }
struct IpEntry { ip: IpAddr, names: OwnedList(ByteBuf) }

pub struct Table {
    /// By name in lower case.
    addresses: OwnedList(HostEntry),
    names: OwnedList(IpEntry),

    static fn init(): Table { return Table{ addresses: OwnedList(HostEntry).init(), names: OwnedList(IpEntry).init() }; }
    ~init() {
        for (*h of _.addresses.asMutSlice()) { h.key.~init(); h.ips.~init(); }
        _.addresses.~init();
        for (*e of _.names.asMutSlice()) { for (*n of e.names.asMutSlice()) n.~init(); e.names.~init(); }
        _.names.~init();
    }

    static fn parse(text: []const u8): Table {
        let table = Table.init();
        if (text.len / USUAL_LINE_LEN > 0) table.addresses.reserve(text.len / USUAL_LINE_LEN);
        let line_it = std.mem.splitScalar(u8, text, '\n');
        while (raw_line := line_it.next()) {
            const hash_idx = std.mem.indexOfScalar(u8, raw_line, '#') ?? raw_line.len;
            let fields = std.mem.tokenizeAny(u8, raw_line[0..hash_idx], WHITESPACE);
            const first = fields.next() ?? continue;
            const ip = parseIpStrict(first) ?? continue;
            while (host := fields.next()) { if (host.len <= name.MAX_LEN && name.isHostname(host)) table.add(ip, host); }
        }
        return move table;
    }

    fn findHostIndex(lower_key: []const u8): usize? {
        const items = _.addresses.asSlice(); let i: usize = 0;
        while (i < items.len) : (i += 1) { if (std.mem.eql(u8, items[i].key.asSlice(), lower_key)) return i; }
        return null;
    }

    fn findIpIndex(ip: IpAddr): usize? {
        const items = _.names.asSlice(); let i: usize = 0;
        while (i < items.len) : (i += 1) { if (items[i].ip.eql(ip)) return i; }
        return null;
    }

    fn add(*_, ip: IpAddr, host: []const u8) {
        let key_buf: [name.MAX_LEN]u8 = std.mem.zeroes([name.MAX_LEN]u8);
        const key_slice = toLowerKey(*key_buf, host);
        let h_idx: usize = _.addresses.len();
        if (found := _.findHostIndex(key_slice)) { h_idx = found; }
        else { _.addresses.push(HostEntry{ key: ByteBuf.fromSlice(key_slice), ips: OwnedList(IpAddr).init() }); }
        let n_idx: usize = _.names.len();
        if (found := _.findIpIndex(ip)) { n_idx = found; }
        else { _.names.push(IpEntry{ ip: ip, names: OwnedList(ByteBuf).init() }); }
        const addrs = _.addresses.asMutSlice(); const names_arr = _.names.asMutSlice();
        if (names_arr[n_idx].names.len() > MAX_ALIASES) {
            for (existing of addrs[h_idx].ips.asSlice()) { if (existing.eql(ip)) return; }
            addrs[h_idx].ips.push(ip);
        } else {
            for (existing of names_arr[n_idx].names.asSlice()) { if (std.ascii.eqlIgnoreCase(existing.asSlice(), host)) return; }
            addrs[h_idx].ips.push(ip); names_arr[n_idx].names.push(ByteBuf.fromSlice(host));
        }
    }

    fn addressesOf(host: []const u8): []const IpAddr {
        if (host.len > name.MAX_LEN) return [];
        let key_buf: [name.MAX_LEN]u8 = std.mem.zeroes([name.MAX_LEN]u8);
        if (idx := _.findHostIndex(toLowerKey(*key_buf, host))) return _.addresses.asSlice()[idx].ips.asSlice();
        return [];
    }

    /// The canonical name, then the aliases.
    fn namesOf(ip: IpAddr): []const ByteBuf { if (idx := _.findIpIndex(ip)) return _.names.asSlice()[idx].names.asSlice(); return []; }
}

pub struct Hosts {
    table: Table, stamp: FileStamp?,
    static fn init(): Hosts { return Hosts{ table: Table.init(), stamp: null }; }
    ~init() { _.table.~init(); }
    fn current(*_, path: [:0]const u8, sys: System): *const Table {
        const stamp = sys.stamp(path) ?? FileStamp{ modified: @divTrunc(sys.wallClock(), 60) };
        const same = if (prev := _.stamp) prev.eql(stamp) else false;
        if (!same) {
            const now = sys.wallClock(); let text_opt = sys.readFile(path);
            _.stamp = if (stamp.modified != now && text_opt != null) stamp else null;
            let content: []const u8 = ""; if (buf := text_opt) content = buf.asSlice();
            let next_table = Table.parse(content);
            if (*buf := text_opt) buf.~init();
            _.table.~init(); _.table = move next_table;
        }
        return &_.table;
    }
}
