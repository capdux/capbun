// Source: bun-v1.5.0 src/dns/os.rs | Eco: standalone
// OS runtime layer for DNS client: sockets, routing, clocks, entropy, files, and metadata.

import builtin from "builtin";

pub const DEFAULT_PORT: u16 = 53;

pub const Transport = enum(u8) {
    udp = 0,
    tcp = 1,
};

pub type SocketId = usize;

pub const SocketFault = enum(u8) {
    would_block = 0,
    failed = 1,
};

pub const IpAddr = union(enum) {
    v4: [4]u8,
    v6: [16]u8,
};

pub struct SocketAddr {
    ip: IpAddr,
    port: u16,
    scope_id: u32 = 0,
}

pub const Route = union(enum) {
    from: IpAddr,
    unreachable_route: void,
    unknown: void,
};

pub struct FileStamp {
    modified: i64,
    size: u64,
    inode: u64,
    device: u64,
}

pub const Variable = enum(u8) {
    host_aliases = 0,
    local_domain = 1,
    res_options = 2,
};

pub struct PollWatch {
    ctx: *!?,
    watch_fn: *const fn (*!?, bool),
    close_fn: (*const fn (*!?))? = null,

    fn watch(writable: bool) {
        _.watch_fn(_.ctx, writable);
    }

    fn close(*_) {
        if (cb := _.close_fn) {
            cb(_.ctx);
            _.close_fn = null;
        }
    }
}

pub fn socketId(fd: std.posix.fd_t): SocketId {
    if (comptime builtin.os.tag == .windows) {
        return unsafe { @intFromPtr(fd) };
    }
    return @intCast(fd);
}

fn toNetAddress(addr: SocketAddr): std.net.Address {
    return switch (addr.ip) {
        .v4 bytes => std.net.Address.initIp4(bytes, addr.port),
        .v6 bytes => std.net.Address.initIp6(bytes, addr.port, 0, addr.scope_id),
    };
}

fn fromNetAddress(addr: std.net.Address): SocketAddr? {
    if (addr.any.family == std.posix.AF.INET) {
        const bytes: [4]u8 = @bitCast(addr.in.sa.addr);
        return SocketAddr{
            ip: IpAddr{ v4: bytes },
            port: std.mem.bigToNative(u16, addr.in.sa.port),
            scope_id: 0,
        };
    }
    if (addr.any.family == std.posix.AF.INET6) {
        return SocketAddr{
            ip: IpAddr{ v6: addr.in6.sa.addr },
            port: std.mem.bigToNative(u16, addr.in6.sa.port),
            scope_id: addr.in6.sa.scope_id,
        };
    }
    return null;
}

pub struct OsSocket {
    poll: PollWatch?,
    fd: std.posix.fd_t,
    transport: Transport,
    is_connecting: bool,
    closed: bool = false,

    ~init() {
        if (!_.closed) {
            if (_.poll != null) {
                _.poll.?.close();
            }
            std.posix.close(_.fd);
            _.closed = true;
        }
    }

    fn id(): SocketId {
        return socketId(_.fd);
    }

    fn isConnecting(): bool {
        return _.is_connecting;
    }

    fn send(*_, data: []const u8): usize! {
        const sent = std.posix.send(_.fd, data, std.posix.MSG.DONTWAIT) catch |e| {
            if (e == error.WouldBlock) return error.WouldBlock;
            if (_.transport == .udp && e == error.SystemResources) return error.WouldBlock;
            return error.Failed;
        };
        return sent;
    }

    fn receive(*_, buffer: *std.array_list.Managed(u8)): (SocketAddr?)! {
        const prev_len = buffer.items.len;
        const cap = buffer.capacity;
        if (cap <= prev_len) return null;
        const spare = buffer.allocatedSlice()[prev_len..cap];
        let src_addr: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        let src_len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.storage);
        const n = std.posix.recvfrom(
            _.fd,
            spare,
            std.posix.MSG.DONTWAIT,
            unsafe { @ptrCast(&src_addr) },
            &src_len,
        ) catch |e| {
            if (e == error.WouldBlock) return error.WouldBlock;
            return error.Failed;
        };
        buffer.items.len = prev_len + n;
        if (_.transport == .tcp && n == 0) {
            return error.Failed;
        }
        if (src_len > 0) {
            const net_addr = std.net.Address{ any: unsafe { @as(*const std.posix.sockaddr!, @ptrCast(&src_addr)).* } };
            return fromNetAddress(net_addr);
        }
        return null;
    }

    fn watch(*_, writable: bool) {
        if (p := _.poll) {
            p.watch(writable);
        }
    }
}

fn openRawSocket(family: u32, sock_type: u32): std.posix.fd_t! {
    const flags = sock_type | std.posix.SOCK.NONBLOCK | std.posix.SOCK.CLOEXEC;
    const fd = std.posix.socket(family, flags, 0)?;
    errdefer std.posix.close(fd);
    if (comptime builtin.os.tag == .windows || builtin.os.tag == .freebsd) {
        if (family == std.posix.AF.INET6) {
            const zero: i32 = 0;
            std.posix.setsockopt(fd, std.posix.IPPROTO.IPV6, std.posix.IPV6.V6ONLY, std.mem.asBytes(&zero)) catch {};
        }
    }
    return fd;
}

pub const DATAGRAMS_HELD: usize = if (builtin.os.tag == .windows) 512 else 64;

pub struct Os {
    randoms: [64][2]u8,
    random_pos: usize,

    static fn init(): Os {
        return Os{
            randoms: std.mem.zeroes([64][2]u8),
            random_pos: 64,
        };
    }

    fn renewRandoms(*_): bool {
        let flat = std.mem.sliceAsBytes(&_.randoms);
        std.crypto.random.bytes(flat);
        _.random_pos = 0;
        return true;
    }

    fn nowNs(): u64 {
        const ts = std.time.nanoTimestamp();
        if (ts < 0) return 0;
        return @intCast(ts);
    }

    fn wallClock(): i64 {
        return std.time.timestamp();
    }

    fn random(*_): u16? {
        if (_.random_pos >= _.randoms.len) {
            if (!_.renewRandoms()) return null;
        }
        const pair = _.randoms[_.random_pos];
        _.random_pos += 1;
        return std.mem.readInt(u16, &pair, builtin.cpu.arch.endian());
    }

    fn connect(*_, transport: Transport, server: SocketAddr, local: IpAddr?, poll: PollWatch?): OsSocket? {
        if (!_.renewRandoms()) return null;
        const net_addr = toNetAddress(server);
        const sock_type: u32 = switch (transport) {
            .udp => std.posix.SOCK.DGRAM,
            .tcp => std.posix.SOCK.STREAM,
        };
        const fd = openRawSocket(net_addr.any.family, sock_type) catch return null;
        errdefer std.posix.close(fd);

        if (transport == .udp) {
            const rcvbuf: i32 = 1 << 20;
            std.posix.setsockopt(fd, std.posix.SOL.SOCKET, std.posix.SO.RCVBUF, std.mem.asBytes(&rcvbuf)) catch {};
        }
        if (transport == .tcp) {
            const one: i32 = 1;
            std.posix.setsockopt(fd, std.posix.IPPROTO.TCP, std.posix.TCP.NODELAY, std.mem.asBytes(&one)) catch return null;
            if (comptime builtin.os.tag == .linux) {
                const TCP_FASTOPEN_CONNECT: u32 = 30;
                const IP_BIND_ADDRESS_NO_PORT: u32 = 24;
                std.posix.setsockopt(fd, std.posix.IPPROTO.TCP, TCP_FASTOPEN_CONNECT, std.mem.asBytes(&one)) catch {};
                if (local != null) {
                    std.posix.setsockopt(fd, std.posix.IPPROTO.IP, IP_BIND_ADDRESS_NO_PORT, std.mem.asBytes(&one)) catch {};
                }
            }
        }
        if (local_ip := local) {
            const local_addr = toNetAddress(SocketAddr{ ip: local_ip, port: 0, scope_id: 0 });
            std.posix.bind(fd, &local_addr.any, local_addr.getOsSockLen()) catch return null;
        }
        let is_connecting = false;
        std.posix.connect(fd, &net_addr.any, net_addr.getOsSockLen()) catch |e| {
            if (transport == .tcp && (e == error.WouldBlock || e == error.ConnectionPending)) {
                is_connecting = true;
            } else {
                return null;
            }
        };
        return OsSocket{
            poll: poll,
            fd: fd,
            transport: transport,
            is_connecting: is_connecting,
            closed: false,
        };
    }

    fn route(destination: IpAddr): Route {
        const net_addr = toNetAddress(SocketAddr{ ip: destination, port: DEFAULT_PORT, scope_id: 0 });
        const fd = openRawSocket(net_addr.any.family, std.posix.SOCK.DGRAM) catch |e| {
            if (e == error.AddressFamilyNotSupported) return Route.unreachable_route;
            return Route.unknown;
        };
        defer std.posix.close(fd);
        std.posix.connect(fd, &net_addr.any, net_addr.getOsSockLen()) catch return Route.unreachable_route;
        let bound: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage);
        let bound_len: std.posix.socklen_t = @sizeOf(std.posix.sockaddr.storage);
        std.posix.getsockname(fd, unsafe { @ptrCast(&bound) }, &bound_len) catch return Route.unknown;
        const bound_addr = std.net.Address{ any: unsafe { @as(*const std.posix.sockaddr!, @ptrCast(&bound)).* } };
        if (parsed := fromNetAddress(bound_addr)) {
            return Route{ from: parsed.ip };
        }
        return Route.unknown;
    }

    fn readFile(allocator: std.mem.Allocator, path: []const u8): std.array_list.Managed(u8)? {
        const file = std.fs.cwd().openFile(path, .{ mode: .read_only }) catch return null;
        defer file.close();
        const st = file.stat() catch return null;
        if (st.kind != .file) return null;
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        let buf: [4096]u8 = undefined;
        while (true) {
            const n = file.read(&buf) catch return null;
            if (n == 0) break;
            out.appendSlice(buf[0..n]) catch return null;
        }
        return out;
    }

    fn stamp(path: []const u8): FileStamp? {
        const file = std.fs.cwd().openFile(path, .{ mode: .read_only }) catch return null;
        defer file.close();
        const st = file.stat() catch return null;
        const modified_sec: i64 = @intCast(@divFloor(st.mtime, std.time.ns_per_s));
        return FileStamp{
            modified: modified_sec,
            size: st.size,
            inode: @intCast(st.inode),
            device: 0,
        };
    }

    fn variable(v: Variable): ([]const u8)? {
        const key: []const u8 = switch (v) {
            .host_aliases => "HOSTALIASES",
            .local_domain => "LOCALDOMAIN",
            .res_options => "RES_OPTIONS",
        };
        return std.posix.getenv(key);
    }

    fn hostname(allocator: std.mem.Allocator): std.array_list.Managed(u8)? {
        let buf: [std.posix.HOST_NAME_MAX]u8 = undefined;
        const name = std.posix.gethostname(&buf) catch return null;
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(name) catch return null;
        return out;
    }

    fn interfaceIndex(name: []const u8): u32? {
        if (comptime builtin.os.tag == .windows) return null;
        if (name.len == 0 || name.len >= 64) return null;
        let zbuf: [64]u8 = undefined;
        @memcpy(zbuf[0..name.len], name);
        zbuf[name.len] = 0;
        const idx = std.c.if_nametoindex(unsafe { @ptrCast(&zbuf[0]) });
        if (idx == 0) return null;
        return idx;
    }

    fn serviceName(allocator: std.mem.Allocator, port: u16): std.array_list.Managed(u8)? {
        const addr = std.net.Address.initIp4([ 0, 0, 0, 0 ], port);
        let serv: [64]u8 = undefined;
        @memset(serv[0..64], 0);
        const rc = std.c.getnameinfo(
            &addr.any,
            addr.getOsSockLen(),
            null,
            0,
            &serv[0],
            serv.len,
            0,
        );
        if (@intFromEnum(rc) != 0) return null;
        const nul = std.mem.indexOfScalar(u8, &serv, 0) ?? serv.len;
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(serv[0..nul]) catch return null;
        return out;
    }
}
