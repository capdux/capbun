// Source: bun-v1.5.0 src/dns/os/macos.rs | Eco: standalone
// What `scutil --dns` prints, through `dnsinfo.h` of apple-oss-distributions/configd.

import builtin from "builtin";

@c pub struct SockAddrHeader {
    sa_len: u8,
    sa_family: u8,
}

@c @align(4) pub struct Resolver {
    domain: ([*:0]const u8)?,
    server_count: i32,
    servers: ([*]const (*const SockAddrHeader)?)?,
    port: u16,
    search_count: i32,
    search: ([*]const ([*:0]const u8)?)?,
    sort_count: i32,
    sort: (*const void)?,
    options: ([*:0]const u8)?,
    timeout: u32,
    search_order: u32,
    iface: u32,
    flags: u32,
    reachability: u32,
}

@c @align(4) pub struct Configuration {
    resolver_count: i32,
    resolvers: ([*]const (*const Resolver)?)?,
}

// kSCNetworkReachabilityFlags*
const REACHABLE: u32 = 1 << 1;
const CONNECTION_ON_TRAFFIC: u32 = 1 << 3;
const AF_INET_MACOS: u8 = 2;
const AF_INET6_MACOS: u8 = 30;

pub const IpAddr = union(enum) { v4: [4]u8, v6: [16]u8 };

pub struct ParsedSockAddr { ip: IpAddr, port: u16, scope_id: u32 }

pub struct MacosConfigCallbacks {
    ctx: *!?,
    add_domains: *const fn (*!?, []const u8),
    set_options: *const fn (*!?, []const u8),
    add_server: *const fn (*!?, IpAddr, u16, u32),
}

fn parseSockAddr(raw: []const u8): ParsedSockAddr? {
    if (raw.len < 2) return null;
    if (raw[1] == AF_INET_MACOS) {
        if (raw.len < 8) return null;
        const port = std.mem.readInt(u16, raw[2..4], .big);
        const addr: [4]u8 = [ raw[4], raw[5], raw[6], raw[7] ];
        return ParsedSockAddr{ ip: IpAddr{ v4: addr }, port: port, scope_id: 0 };
    }
    if (raw[1] == AF_INET6_MACOS) {
        if (raw.len < 28) return null;
        const port = std.mem.readInt(u16, raw[2..4], .big);
        let addr: [16]u8 = undefined;
        @memcpy(addr[0..16], raw[8..24]);
        const scope_id = std.mem.readInt(u32, raw[24..28], .little);
        return ParsedSockAddr{ ip: IpAddr{ v6: addr }, port: port, scope_id: scope_id };
    }
    return null;
}

fn addResolver(resolver: *const Resolver, callbacks: MacosConfigCallbacks) {
    // One for a domain, such as `local`, knows nothing else.
    if (resolver.domain != null || (resolver.reachability & (REACHABLE | CONNECTION_ON_TRAFFIC)) == 0 || resolver.server_count <= 0) return;
    if (search_list := resolver.search) {
        let i: i32 = 0;
        while (i < resolver.search_count) : (i += 1) {
            const item = unsafe { search_list[@as(usize, @intCast(i))] };
            if (domain_ptr := item) callbacks.add_domains(callbacks.ctx, std.mem.span(domain_ptr));
        }
    }
    if (opts_ptr := resolver.options) callbacks.set_options(callbacks.ctx, std.mem.span(opts_ptr));
    if (server_list := resolver.servers) {
        let i: i32 = 0;
        while (i < resolver.server_count) : (i += 1) {
            const srv_opt = unsafe { server_list[@as(usize, @intCast(i))] };
            if (srv_ptr := srv_opt) {
                const raw_bytes: []const u8 = unsafe {
                    const byte_ptr: [*]const u8! = @ptrCast(srv_ptr);
                    byte_ptr[0..@as(usize, srv_ptr.sa_len)]
                };
                if (parsed := parseSockAddr(raw_bytes)) {
                    const port = if (parsed.port != 0) parsed.port else resolver.port;
                    const iface = if (parsed.scope_id != 0) parsed.scope_id else resolver.iface;
                    callbacks.add_server(callbacks.ctx, parsed.ip, port, iface);
                }
            }
        }
    }
}

pub fn configure(callbacks: MacosConfigCallbacks) {
    if (comptime builtin.os.tag != .macos) return;
    unsafe {
        const copy_sym = std.c.dlsym(std.c.RTLD.DEFAULT, "dns_configuration_copy") ?? return;
        const free_sym = std.c.dlsym(std.c.RTLD.DEFAULT, "dns_configuration_free") ?? return;
        const copy_fn: *const fn () callconv(.c) (*Configuration)? = @ptrCast(@alignCast(copy_sym));
        const free_fn: *const fn (*Configuration!) callconv(.c) = @ptrCast(@alignCast(free_sym));
        if (cfg := copy_fn()) {
            defer free_fn(cfg);
            if (list := cfg.resolvers) {
                let i: i32 = 0;
                while (i < cfg.resolver_count) : (i += 1) {
                    if (res := list[@as(usize, @intCast(i))]) addResolver(res, callbacks);
                }
            }
        }
    }
}
