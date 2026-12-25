// Source: bun-v1.5.0 src/dns/client/config.rs | Eco: standalone
// How the machine is set up to resolve names: resolv.conf(5) and what stands in for it.

pub const DEFAULT_PORT: u16 = 53;
pub const WHITESPACE: []const u8 = " \t\n\r\x0b\x0c";
const LIST_SEPARATORS: []const u8 = ", \t\n\r\x0b\x0c";
const MAX_TIMEOUT_SECONDS: u32 = 30;
const MAX_WIRE_NAME_LEN: usize = 255;
const MAX_LABEL_LEN: usize = 63;

pub const Transport = enum(u8) { udp = 0, tcp = 1 };
pub const Source = enum(u8) { dns = 0, hosts = 1 };

const SOURCES_HOSTS_DNS: [2]Source = [ Source.hosts, Source.dns ];
const SOURCES_DNS_HOSTS: [2]Source = [ Source.dns, Source.hosts ];
const SOURCES_DNS_ONLY: [1]Source = [ Source.dns ];
const SOURCES_HOSTS_ONLY: [1]Source = [ Source.hosts ];

pub const IpAddr = union(enum) {
    v4: [4]u8,
    v6: [16]u8,
    fn v6Prefix(): u16 { return switch (_) { .v4 => 0, .v6 bytes => std.mem.readInt(u16, bytes[0..2], .big) & 0xffc0 }; }
    fn isV6SiteLocal(): bool { return _.v6Prefix() == 0xfec0; }
    fn isV6UnicastLinkLocal(): bool { return _.v6Prefix() == 0xfe80; }
};

pub struct SocketAddr { ip: IpAddr, port: u16, scope_id: u32 = 0 }
pub struct ParsedServer { ip: IpAddr, port: u16 }

pub struct Config {
    allocator: std.mem.Allocator,
    servers: std.array_list.Managed(SocketAddr),
    has_nameserver: bool,
    domains: std.array_list.Managed(std.array_list.Managed(u8)),
    sources: []const Source,
    ndots: usize,
    timeout_ns: u64?,
    rotate: bool,
    transport: Transport,
    hosts_path: std.array_list.Managed(u8),

    static fn init(allocator: std.mem.Allocator): Config {
        let hosts = std.array_list.Managed(u8).init(allocator);
        hosts.appendSlice("/etc/hosts") catch {};
        return Config{
            allocator: allocator, servers: std.array_list.Managed(SocketAddr).init(allocator),
            has_nameserver: true, domains: std.array_list.Managed(std.array_list.Managed(u8)).init(allocator),
            sources: SOURCES_HOSTS_DNS[0..], ndots: 1, timeout_ns: null,
            rotate: false, transport: .udp, hosts_path: move hosts,
        };
    }

    ~init() {
        for (*d of _.domains.items) d.deinit();
        _.domains.deinit();
        _.servers.deinit();
        _.hosts_path.deinit();
    }

    fn setHostsPath(*_, path: []const u8) {
        _.hosts_path.clearRetainingCapacity();
        _.hosts_path.appendSlice(path) catch {};
    }

    fn finalizeDefaults(*_, local_domain: ([]const u8)?, res_options: ([]const u8)?, hostname: ([]const u8)?) {
        if (dom := local_domain) _.setDomains(dom, std.math.maxInt(usize));
        if (opts := res_options) _.setOptions(opts);
        if (_.servers.items.len == 0) {
            _.has_nameserver = false;
            _.addServer(IpAddr{ v4: [ 127, 0, 0, 1 ] }, DEFAULT_PORT, 0);
        }
        if (_.domains.items.len == 0) {
            if (host := hostname) {
                if (dot := std.mem.indexOfScalar(u8, host, '.')) _.addDomains(host[dot + 1 ..]);
            }
        }
    }

    fn readFiles(*_, resolv_conf: []const u8, nsswitch_conf: []const u8, iface_fn: (*const fn ([]const u8): u32?)?) {
        let it = std.mem.splitScalar(u8, resolv_conf, '\n');
        while (line := it.next()) _.readResolvConfLine(line, iface_fn);
        let nss_it = std.mem.splitScalar(u8, nsswitch_conf, '\n');
        while (line := nss_it.next()) {
            if (colon := std.mem.indexOfScalar(u8, line, ':')) {
                if (std.mem.eql(u8, std.mem.trim(u8, line[0..colon], WHITESPACE), "hosts")) _.setSources(line[colon + 1 ..]);
            }
        }
    }

    fn readResolvConfLine(*_, raw_line: []const u8, iface_fn: (*const fn ([]const u8): u32?)?) {
        const line = std.mem.trimLeft(u8, beforeAny(raw_line, "#;"), WHITESPACE);
        const keyword = beforeAny(line, WHITESPACE);
        const value = if (keyword.len <= line.len) line[keyword.len..] else "";
        if (std.mem.eql(u8, keyword, "nameserver")) { _.addServers(value, iface_fn); }
        else if (std.mem.eql(u8, keyword, "search")) { _.setDomains(value, std.math.maxInt(usize)); }
        else if (std.mem.eql(u8, keyword, "domain") && _.domains.items.len == 0) { _.setDomains(value, 1); }
        else if (std.mem.eql(u8, keyword, "options")) { _.setOptions(value); }
    }

    // `iface_idx` is the index of the link-local interface, or 0. Port 0 is default.
    fn addServer(*_, ip: IpAddr, port_in: u16, iface_idx: u32) {
        const port = portOrDefault(port_in);
        if (ip.isV6SiteLocal()) return; // RFC 3879 deprecated fec0::/10
        let scope_id: u32 = 0;
        if (ip.isV6UnicastLinkLocal()) {
            if (iface_idx == 0) return;
            scope_id = iface_idx;
        }
        _.servers.append(SocketAddr{ ip: ip, port: port, scope_id: scope_id }) catch {};
    }

    fn addServers(*_, list: []const u8, iface_fn: (*const fn ([]const u8): u32?)?) {
        let it = std.mem.tokenizeAny(u8, list, LIST_SEPARATORS);
        while (token := it.next()) {
            let server_part = token;
            let iface_part: ([]const u8)? = null;
            if (pct := std.mem.indexOfScalar(u8, token, '%')) { server_part = token[0..pct]; iface_part = token[pct + 1 ..]; }
            const parsed = parseServer(server_part) ?? continue;
            let iface: u32 = 0;
            if (if_str := iface_part) {
                let resolved: u32? = null;
                if (resolver := iface_fn) resolved = resolver(if_str);
                if (resolved == null) resolved = parseNumberU32(if_str);
                iface = resolved ?? 0;
            }
            _.addServer(parsed.ip, parsed.port, iface);
        }
    }

    fn addDomains(*_, list: []const u8) {
        let it = std.mem.tokenizeAny(u8, list, LIST_SEPARATORS);
        while (raw_domain := it.next()) {
            const domain = if (raw_domain.len > 0 && raw_domain[0] == '.') raw_domain[1..] else raw_domain;
            if (!canEncodeDomain(domain)) continue;
            let exists = false;
            for (listed of _.domains.items) { if (std.ascii.eqlIgnoreCase(listed.items, domain)) { exists = true; break; } }
            if (!exists) {
                let owned = std.array_list.Managed(u8).init(_.allocator);
                owned.appendSlice(domain) catch { owned.deinit(); continue; };
                _.domains.append(move owned) catch {};
            }
        }
    }

    fn setDomains(*_, list: []const u8, max: usize) {
        let old = std.array_list.Managed(std.array_list.Managed(u8)).init(_.allocator);
        for (d of _.domains.items) old.append(d) catch {};
        _.domains.clearRetainingCapacity();
        _.addDomains(list);
        while (_.domains.items.len > max) {
            if (popped := _.domains.pop()) { let mut_pop = popped; mut_pop.deinit(); }
        }
        if (_.domains.items.len == 0) {
            _.domains.deinit();
            _.domains = move old;
        } else {
            for (*d of old.items) d.deinit();
            old.deinit();
        }
    }

    fn setSources(*_, list: []const u8) {
        let first: Source? = null;
        let has_other = false;
        let it = std.mem.tokenizeAny(u8, list, WHITESPACE);
        while (tok := it.next()) {
            if (std.ascii.eqlIgnoreCase(tok, "dns")) {
                if (first == null) { first = .dns; } else if (first.? != .dns) has_other = true;
            } else if (std.ascii.eqlIgnoreCase(tok, "files")) {
                if (first == null) { first = .hosts; } else if (first.? != .hosts) has_other = true;
            } else if (std.ascii.eqlIgnoreCase(tok, "resolve")) {
                if (first == null) first = .hosts;
                has_other = true;
            }
        }
        const f = first ?? return;
        _.sources = switch (f) {
            .dns => if (has_other) SOURCES_DNS_HOSTS[0..] else SOURCES_DNS_ONLY[0..],
            .hosts => if (has_other) SOURCES_HOSTS_DNS[0..] else SOURCES_HOSTS_ONLY[0..],
        };
    }

    fn setOptions(*_, list: []const u8) {
        let it = std.mem.tokenizeAny(u8, list, WHITESPACE);
        while (opt := it.next()) {
            let key = opt;
            let val: u32? = null;
            if (colon := std.mem.indexOfScalar(u8, opt, ':')) { key = opt[0..colon]; val = parseNumberU32(opt[colon + 1 ..]); }
            if (std.mem.eql(u8, key, "ndots")) {
                if (n := val) _.ndots = @intCast(n);
            } else if (std.mem.eql(u8, key, "timeout") || std.mem.eql(u8, key, "retrans")) {
                if (sec := val) { if (sec >= 1) _.timeout_ns = @as(u64, @min(sec, MAX_TIMEOUT_SECONDS)) * std.time.ns_per_s; }
            } else if (std.mem.eql(u8, key, "rotate")) {
                _.rotate = true;
            } else if (std.mem.eql(u8, key, "use-vc") || std.mem.eql(u8, key, "usevc")) {
                _.transport = .tcp;
            }
        }
    }
}

fn parseNumberU16(text: []const u8): u16? {
    if (text.len == 0 || !std.ascii.isDigit(text[0])) return null;
    return std.fmt.parseInt(u16, text, 10) catch null;
}

fn parseNumberU32(text: []const u8): u32? {
    if (text.len == 0 || !std.ascii.isDigit(text[0])) return null;
    return std.fmt.parseInt(u32, text, 10) catch null;
}

fn parseStrictIp(text: []const u8): IpAddr? {
    if (v4 := std.net.Ip4Address.parse(text, 0) catch null) return IpAddr{ v4: @bitCast(v4.sa.addr) };
    if (v6 := std.net.Ip6Address.parse(text, 0) catch null) return IpAddr{ v6: v6.sa.addr };
    return null;
}

pub fn parseServer(text: []const u8): ParsedServer? {
    if (text.len > 0 && text[0] == '[') {
        const rest_after = text[1..];
        const close_idx = std.mem.indexOfScalar(u8, rest_after, ']') ?? return null;
        const tail = rest_after[close_idx + 1 ..];
        let port: u16 = 0;
        if (tail.len > 0) {
            if (tail[0] != ':') return null;
            port = parseNumberU16(tail[1..]) ?? return null;
        }
        return ParsedServer{ ip: parseStrictIp(rest_after[0..close_idx]) ?? return null, port: port };
    }
    if (ip := parseStrictIp(text)) return ParsedServer{ ip: ip, port: 0 };
    const colon = std.mem.indexOfScalar(u8, text, ':') ?? return null;
    return ParsedServer{ ip: parseStrictIp(text[0..colon]) ?? return null, port: parseNumberU16(text[colon + 1 ..]) ?? return null };
}

pub fn beforeAny(text: []const u8, ends: []const u8): []const u8 {
    if (idx := std.mem.indexOfAny(u8, text, ends)) return text[0..idx];
    return text;
}

pub fn portOrDefault(port: u16): u16 { return if (port == 0) DEFAULT_PORT else port; }

fn canEncodeDomain(text: []const u8): bool {
    const src = if (std.mem.eql(u8, text, ".")) "" else text;
    let label_len: usize = 0;
    let total: usize = 1;
    let i: usize = 0;
    while (i < src.len) : (i += 1) {
        let b = src[i];
        if (b == '.' && label_len > 0) { total += 1; if (total > MAX_WIRE_NAME_LEN) return false; label_len = 0; continue; }
        if (b == '.' || label_len == MAX_LABEL_LEN) return false;
        if (b == '\\') {
            i += 1;
            if (i >= src.len) return false;
            b = src[i];
            if (std.ascii.isDigit(b)) {
                if (i + 2 >= src.len || !std.ascii.isDigit(src[i + 1]) || !std.ascii.isDigit(src[i + 2])) return false;
                const val: u16 = @as(u16, b - '0') * 100 + @as(u16, src[i + 1] - '0') * 10 + @as(u16, src[i + 2] - '0');
                if (val > 255) return false;
                b = @intCast(val);
                i += 2;
            }
        }
        if (!(std.ascii.isAlphanumeric(b) || b == '-' || b == '.' || b == '_' || b == '/' || b == '*')) return false;
        label_len += 1;
        total += 1;
        if (total > MAX_WIRE_NAME_LEN) return false;
    }
    return !(label_len > 0 && total + 1 > MAX_WIRE_NAME_LEN);
}
