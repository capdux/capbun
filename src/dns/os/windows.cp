// Source: bun-v1.5.0 src/dns/os/windows.rs | Eco: standalone
// The adapters that are up have the servers, and the registry has the rest.

import builtin from "builtin";

@c pub struct Adapter {
    _length_and_index: u64,
    next: usize,
    name: usize,
    _addresses: [3]usize,
    first_server: usize,
    _link: [6]u64,
    status: u32,
    ipv6_index: u32,
    _zones_and_speeds: [13]u64,
    ipv4_metric: u32,
    ipv6_metric: u32,
    luid: u64,
}

@c pub struct ServerRecord { _length: u64, next: usize, address: usize, address_len: u32 }
@c @align(8) pub struct RouteRow { _before: [21]u32, metric: u32, _after: [4]u32 }

const ERROR_SUCCESS: u32 = 0;
const ERROR_BUFFER_OVERFLOW: u32 = 111;
const ERROR_MORE_DATA: u32 = 234;
// GAA_FLAG_SKIP_UNICAST | _ANYCAST | _MULTICAST | _FRIENDLY_NAME
const SKIP_ALL_BUT_SERVERS: u32 = 0x01 | 0x02 | 0x04 | 0x20;
const IF_OPER_STATUS_UP: u32 = 1;
const HKEY_LOCAL_MACHINE: isize = @as(isize, @as(i32, @bitCast(@as(u32, 0x8000_0002))));
const RRF_RT_REG_SZ: u32 = 0x02;
const ON_LINK: u32 = 256;
const AF_INET_WIN: u16 = 2;
const AF_INET6_WIN: u16 = 23;

const TCPIP: []const u8 = "System\\CurrentControlSet\\Services\\Tcpip\\Parameters";
const NT_POLICY: []const u8 = "Software\\Policies\\Microsoft\\Windows NT\\DNSClient";
const SYSTEM_POLICY: []const u8 = "Software\\Policies\\Microsoft\\System\\DNSClient";

@c {
    fn GetAdaptersAddresses(family: u32, flags: u32, reserved: (*const void)?, adapters: *u64!, size: *u32!): u32;
    fn GetBestRoute2(interface_luid: *const u64!, interface_index: u32, source: (*const u8)?, destination: *const u8!, sort_options: u32, best_route: *RouteRow!, best_source: *u8!): u32;
    fn RegGetValueW(key: isize, sub_key: *const u16!, value: *const u16!, flags: u32, kind: (*u32)?, data: *u16!, size: *u32!): u32;
    fn GetSystemDirectoryW(buffer: *u16!, size: u32): u32;
}

pub const WinIpAddr = union(enum) {
    v4: [4]u8,
    v6: [16]u8,

    fn isIpv6(): bool { return switch (_) { .v4 => false, .v6 => true }; }
    fn isBroadcastV4(): bool { return switch (_) { .v4 a => a[0] == 255 && a[1] == 255 && a[2] == 255 && a[3] == 255, .v6 => false }; }

    fn isUnspecified(): bool {
        return switch (_) {
            .v4 a => a[0] == 0 && a[1] == 0 && a[2] == 0 && a[3] == 0,
            .v6 a => std.mem.allEqual(u8, &a, 0),
        };
    }

    fn isLoopback(): bool {
        return switch (_) {
            .v4 a => a[0] == 127,
            .v6 a => std.mem.allEqual(u8, a[0..15], 0) && a[15] == 1,
        };
    }
};

pub struct WinSocketAddr { ip: WinIpAddr, port: u16, scope_id: u32 }
pub struct AdapterServerEntry { server: WinSocketAddr, route: u32? }
pub struct RankedServer { metric: u32, server: WinSocketAddr, iface: u32 }

pub struct WindowsConfigCallbacks {
    ctx: *!?,
    set_hosts_path: *const fn (*!?, []const u8),
    add_domains: *const fn (*!?, []const u8),
    add_server: *const fn (*!?, WinIpAddr, u16, u32),
}

fn parseWinSockAddr(raw: []const u8): WinSocketAddr? {
    if (raw.len < 2) return null;
    const family = std.mem.readInt(u16, raw[0..2], .little);
    if (family == AF_INET_WIN && raw.len >= 8) {
        const addr: [4]u8 = [ raw[4], raw[5], raw[6], raw[7] ];
        return WinSocketAddr{ ip: WinIpAddr{ v4: addr }, port: std.mem.readInt(u16, raw[2..4], .big), scope_id: 0 };
    }
    if (family == AF_INET6_WIN && raw.len >= 28) {
        let addr: [16]u8 = undefined;
        @memcpy(addr[0..16], raw[8..24]);
        return WinSocketAddr{ ip: WinIpAddr{ v6: addr }, port: std.mem.readInt(u16, raw[2..4], .big), scope_id: std.mem.readInt(u32, raw[24..28], .little) };
    }
    return null;
}

fn asciiToWide(allocator: std.mem.Allocator, text: []const u8): std.array_list.Managed(u16)! {
    let out = std.array_list.Managed(u16).init(allocator);
    errdefer out.deinit();
    out.ensureTotalCapacity(text.len + 1)?;
    for (b of text) out.appendAssumeCapacity(@as(u16, b));
    out.appendAssumeCapacity(0);
    return out;
}

fn registryString(allocator: std.mem.Allocator, key: []const u8, value: []const u8): std.array_list.Managed(u8)? {
    if (comptime builtin.os.tag != .windows) return null;
    let wide_key = asciiToWide(allocator, key) catch return null;
    defer wide_key.deinit();
    let wide_val = asciiToWide(allocator, value) catch return null;
    defer wide_val.deinit();

    let len: usize = 256;
    while (true) {
        let buf = std.array_list.Managed(u16).init(allocator);
        defer buf.deinit();
        buf.resize(len) catch return null;
        @memset(buf.items, 0);
        const byte_len = buf.items.len * @sizeOf(u16);
        if (byte_len > std.math.maxInt(u32)) return null;
        let size: u32 = @intCast(byte_len);
        const status = unsafe { RegGetValueW(HKEY_LOCAL_MACHINE, &wide_key.items[0], &wide_val.items[0], RRF_RT_REG_SZ, null, &buf.items[0], &size) };
        if (status == ERROR_SUCCESS) {
            const nul_idx = std.mem.indexOfScalar(u16, buf.items, 0) ?? buf.items.len;
            let utf8 = std.array_list.Managed(u8).init(allocator);
            errdefer utf8.deinit();
            std.unicode.utf16LeToUtf8ArrayList(&utf8, buf.items[0..nul_idx]) catch return null;
            return utf8;
        }
        if (status == ERROR_MORE_DATA) { len += @as(usize, size) / @sizeOf(u16) + 1; } else return null;
    }
}

pub struct Adapters {
    buffer: std.array_list.Managed(u64),

    ~init() { _.buffer.deinit(); }

    static fn fetch(allocator: std.mem.Allocator): Adapters? {
        if (comptime builtin.os.tag != .windows) return null;
        let len: usize = 2048;
        while (true) {
            let buf = std.array_list.Managed(u64).init(allocator);
            errdefer buf.deinit();
            buf.resize(len) catch return null;
            @memset(buf.items, 0);
            const byte_len = buf.items.len * @sizeOf(u64);
            if (byte_len > std.math.maxInt(u32)) {
                buf.deinit();
                return null;
            }
            let size: u32 = @intCast(byte_len);
            const status = unsafe { GetAdaptersAddresses(0, SKIP_ALL_BUT_SERVERS, null, &buf.items[0], &size) };
            if (status == ERROR_SUCCESS) {
                return Adapters{ buffer: move buf };
            } else {
                buf.deinit();
                if (status == ERROR_BUFFER_OVERFLOW) { len += @as(usize, size) / @sizeOf(u64) + 1; } else return null;
            }
        }
    }

    fn bytesAt(pointer: usize): ([]const u8)? {
        if (_.buffer.items.len == 0) return null;
        const base = unsafe { @intFromPtr(&_.buffer.items[0]) };
        if (pointer < base) return null;
        const offset = pointer - base;
        const all_bytes = std.mem.sliceAsBytes(_.buffer.items);
        if (offset > all_bytes.len) return null;
        return all_bytes[offset..];
    }

    fn readAdapter(pointer: usize): Adapter? {
        const bytes = _.bytesAt(pointer) ?? return null;
        if (bytes.len < @sizeOf(Adapter)) return null;
        return std.mem.bytesToValue(Adapter, bytes[0..@sizeOf(Adapter)]);
    }

    fn readServer(pointer: usize): ServerRecord? {
        const bytes = _.bytesAt(pointer) ?? return null;
        if (bytes.len < @sizeOf(ServerRecord)) return null;
        return std.mem.bytesToValue(ServerRecord, bytes[0..@sizeOf(ServerRecord)]);
    }
}

fn routeMetric(adapter: Adapter, raw_addr: []const u8): u32? {
    if (comptime builtin.os.tag != .windows) return null;
    if (raw_addr.len == 0 || raw_addr.len > 128) return null;
    let route = std.mem.zeroes(RouteRow);
    let best_source: [128]u8 = undefined;
    @memset(best_source[0..128], 0);
    @memcpy(best_source[0..raw_addr.len], raw_addr);
    const luid = adapter.luid;
    const status = unsafe { GetBestRoute2(&luid, 0, null, &raw_addr[0], 0, &route, &best_source[0]) };
    return if (status == ERROR_SUCCESS) route.metric else null;
}

fn defaultDatabasePath(allocator: std.mem.Allocator): std.array_list.Managed(u8)? {
    if (comptime builtin.os.tag != .windows) return null;
    let wide_buf: [512]u16 = undefined;
    const len = unsafe { GetSystemDirectoryW(&wide_buf[0], 512) };
    if (len == 0 || len >= 512) return null;
    let out = std.array_list.Managed(u8).init(allocator);
    errdefer out.deinit();
    std.unicode.utf16LeToUtf8ArrayList(&out, wide_buf[0..len]) catch return null;
    out.appendSlice("\\drivers\\etc") catch return null;
    return out;
}

fn isFullyQualifiedWinPath(path: []const u8): bool {
    if (path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && (path[2] == '\\' || path[2] == '/')) return true;
    return path.len >= 2 && path[0] == '\\' && path[1] == '\\';
}

pub fn lendRoutesToLoopback(servers: []AdapterServerEntry) {
    let first_any: u32? = null;
    let first_v4: u32? = null;
    let first_v6: u32? = null;
    for (entry of servers) {
        if (r := entry.route) {
            if (first_any == null) first_any = r;
            if (entry.server.ip.isIpv6()) { if (first_v6 == null) first_v6 = r; } else { if (first_v4 == null) first_v4 = r; }
        }
    }
    const any_metric = first_any ?? ON_LINK;
    let last_metric: [2]u32 = [ first_v4 ?? any_metric, first_v6 ?? any_metric ];
    for (*entry of servers) {
        const fam: usize = if (entry.server.ip.isIpv6()) 1 else 0;
        if (entry.server.ip.isLoopback()) entry.route = last_metric[fam];
        if (r := entry.route) last_metric[fam] = r;
    }
}

fn addRegistryDomains(allocator: std.mem.Allocator, callbacks: WindowsConfigCallbacks, key: []const u8, values: []const []const u8) {
    for (val of values) {
        if (res := registryString(allocator, key, val)) {
            let owned = move res;
            defer owned.deinit();
            callbacks.add_domains(callbacks.ctx, owned.items);
        }
    }
}

fn rankedLessThan(_ctx: void, a: RankedServer, b: RankedServer): bool { * = _ctx; return a.metric < b.metric; }

pub fn configure(allocator: std.mem.Allocator, callbacks: WindowsConfigCallbacks) {
    let dir_opt = registryString(allocator, TCPIP, "DatabasePath");
    if (d := dir_opt) {
        if (!isFullyQualifiedWinPath(d.items)) { let drop_d = move d; drop_d.deinit(); dir_opt = null; }
    }
    if (dir_opt == null) dir_opt = defaultDatabasePath(allocator);
    if (dir := dir_opt) {
        let mut_dir = move dir;
        defer mut_dir.deinit();
        if (mut_dir.items.len > 0 && mut_dir.items[mut_dir.items.len - 1] != '\\') mut_dir.append('\\') catch {};
        mut_dir.appendSlice("hosts") catch {};
        callbacks.set_hosts_path(callbacks.ctx, mut_dir.items);
    }
    const tcpip_vals: [2][]const u8 = [ "SearchList", "Domain" ];
    const nt_vals: [1][]const u8 = [ "SearchList" ];
    const sys_vals: [1][]const u8 = [ "PrimaryDNSSuffix" ];
    addRegistryDomains(allocator, callbacks, TCPIP, tcpip_vals[0..]);
    addRegistryDomains(allocator, callbacks, NT_POLICY, nt_vals[0..]);
    addRegistryDomains(allocator, callbacks, SYSTEM_POLICY, sys_vals[0..]);
    const adapters_opt = Adapters.fetch(allocator);
    if (adapters_opt == null) return;
    let adapters = move adapters_opt.?;
    defer adapters.~init();
    let servers = std.array_list.Managed(RankedServer).init(allocator);
    defer servers.deinit();
    if (adapters.buffer.items.len == 0) return;

    let cur_ptr = unsafe { @intFromPtr(&adapters.buffer.items[0]) };
    const iface_vals: [3][]const u8 = [ "SearchList", "Domain", "DhcpDomain" ];
    while (cur_ptr != 0) {
        const adapter = adapters.readAdapter(cur_ptr) ?? break;
        cur_ptr = adapter.next;
        if (adapter.status != IF_OPER_STATUS_UP) continue;

        if (raw_name := adapters.bytesAt(adapter.name)) {
            const nul = std.mem.indexOfScalar(u8, raw_name, 0) ?? raw_name.len;
            let key_buf = std.array_list.Managed(u8).init(allocator);
            defer key_buf.deinit();
            key_buf.appendSlice(TCPIP) catch {};
            key_buf.appendSlice("\\Interfaces\\") catch {};
            key_buf.appendSlice(raw_name[0..nul]) catch {};
            addRegistryDomains(allocator, callbacks, key_buf.items, iface_vals[0..]);
        }

        let of_adapter = std.array_list.Managed(AdapterServerEntry).init(allocator);
        defer of_adapter.deinit();
        let srv_ptr = adapter.first_server;
        while (srv_ptr != 0) {
            const srv_rec = adapters.readServer(srv_ptr) ?? break;
            srv_ptr = srv_rec.next;
            const raw_addr_full = adapters.bytesAt(srv_rec.address) ?? continue;
            const addr_len: usize = srv_rec.address_len;
            if (addr_len > raw_addr_full.len) continue;
            const raw_addr = raw_addr_full[0..addr_len];
            if (parsed := parseWinSockAddr(raw_addr)) {
                if (!parsed.ip.isUnspecified() && !parsed.ip.isBroadcastV4()) {
                    const route = if (!parsed.ip.isLoopback()) routeMetric(adapter, raw_addr) else null;
                    of_adapter.append(AdapterServerEntry{ server: parsed, route: route }) catch {};
                }
            }
        }
        lendRoutesToLoopback(of_adapter.items);
        for (entry of of_adapter.items) {
            const iface_metric = if (entry.server.ip.isIpv6()) adapter.ipv6_metric else adapter.ipv4_metric;
            let metric: u32 = std.math.maxInt(u32);
            if (r := entry.route) metric = r +| iface_metric;
            servers.append(RankedServer{ metric: metric, server: entry.server, iface: adapter.ipv6_index }) catch {};
        }
    }

    const empty_ctx: void = undefined;
    std.sort.insertion(RankedServer, servers.items, empty_ctx, rankedLessThan);
    for (item of servers.items) callbacks.add_server(callbacks.ctx, item.server.ip, item.server.port, item.iface);
}
