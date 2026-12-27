// Source: bun-v1.5.0 src/dns/lib.rs | Eco: decouple
// DNS facade: system getaddrinfo/getnameinfo wrappers, error mapping, options hashing,
// result ordering, and hostname validation.

import builtin from "builtin";
import dns_client from "./client/lib.cp";
import system from "./client/system.cp";
pub import os from "./os.cp";

pub const Family = dns_client.Family;
pub const DnsFault = dns_client.DnsFault;
pub const OwnedList = system.OwnedList;
pub const ByteBuf = system.ByteBuf;
pub const IpAddr = system.IpAddr;
pub const SocketAddr = system.SocketAddr;

const is_windows: bool = builtin.os.tag == .windows;
const is_linux: bool = builtin.os.tag == .linux;
const is_android: bool = builtin.abi == .android or builtin.abi == .androideabi;
const is_macos: bool = builtin.os.tag == .macos;
const is_freebsd: bool = builtin.os.tag == .freebsd;
const is_gnu: bool = builtin.abi == .gnu or builtin.abi == .gnueabi or builtin.abi == .gnueabihf;

/// Cross-platform socket / addrinfo FFI shim.
pub const sock = struct {
    pub const addrinfo = if (is_windows) std.os.windows.ws2_32.addrinfo else std.posix.addrinfo;
    pub const AF_INET: i32 = @intCast(std.posix.AF.INET);
    pub const AF_INET6: i32 = @intCast(std.posix.AF.INET6);
    pub const IPPROTO_TCP: i32 = @intCast(std.posix.IPPROTO.TCP);
    pub const IPPROTO_UDP: i32 = @intCast(std.posix.IPPROTO.UDP);
    pub const SOCK_DGRAM: i32 = @intCast(std.posix.SOCK.DGRAM);
    pub const SOCK_STREAM: i32 = @intCast(std.posix.SOCK.STREAM);
    pub const SOL_SOCKET: i32 = @intCast(std.posix.SOL.SOCKET);
    pub const SO_RCVBUF: i32 = @intCast(std.posix.SO.RCVBUF);
    pub const TCP_NODELAY: i32 = @intCast(std.posix.TCP.NODELAY);
    pub const NI_NAMEREQD: i32 = if (is_windows) 0x04 else @intCast(std.c.NI.NAMEREQD);
};

pub const addrinfo = sock.addrinfo;

/// Platform `EAI_*` status constants.
pub const eai = struct {
    pub const AGAIN: i32 = if (is_windows) 11002 else @intFromEnum(std.c.EAI.AGAIN);
    pub const FAIL: i32 = if (is_windows) 11003 else @intFromEnum(std.c.EAI.FAIL);
    pub const NONAME: i32 = if (is_windows) 11001 else @intFromEnum(std.c.EAI.NONAME);
    pub const BADFLAGS: i32 = if (is_windows) 10022 else @intFromEnum(std.c.EAI.BADFLAGS);
    pub const FAMILY: i32 = if (is_windows) 10047 else @intFromEnum(std.c.EAI.FAMILY);
    pub const MEMORY: i32 = if (is_windows) 8 else @intFromEnum(std.c.EAI.MEMORY);
    pub const SERVICE: i32 = if (is_windows) 10109 else @intFromEnum(std.c.EAI.SERVICE);
    pub const SOCKTYPE: i32 = if (is_windows) 10044 else @intFromEnum(std.c.EAI.SOCKTYPE);
    pub const SYSTEM: i32 = if (is_windows) -11 else @intFromEnum(std.c.EAI.SYSTEM);
    pub const OVERFLOW: i32 = if (is_windows) -12 else @intFromEnum(std.c.EAI.OVERFLOW);
    pub const WSA_E_CANCELLED: i32 = 10111;

    // `libc` lacks these on some targets.
    pub const ADDRFAMILY: i32 = if (is_linux) -9 else 1;
    pub const NODATA: i32 = if (is_windows) 11004 else if (is_linux) -5 else 7;
    // Linux has neither, and no status above 0.
    pub const BADHINTS: i32 = 12;
    pub const PROTOCOL: i32 = 13;
    pub const IDN_ENCODE: i32 = -105;
};

/// Libuv `UV_EAI_*` negative error codes (Node.js compatible).
pub const uv = struct {
    pub const UV_EAI_ADDRFAMILY: i32 = -3000;
    pub const UV_EAI_AGAIN: i32 = -3001;
    pub const UV_EAI_BADFLAGS: i32 = -3002;
    pub const UV_EAI_CANCELED: i32 = -3003;
    pub const UV_EAI_FAIL: i32 = -3004;
    pub const UV_EAI_FAMILY: i32 = -3005;
    pub const UV_EAI_MEMORY: i32 = -3006;
    pub const UV_EAI_NODATA: i32 = -3007;
    pub const UV_EAI_NONAME: i32 = -3008;
    pub const UV_EAI_OVERFLOW: i32 = -3009;
    pub const UV_EAI_PROTOCOL: i32 = -3014;
    pub const UV_EAI_SERVICE: i32 = -3010;
    pub const UV_EAI_SOCKTYPE: i32 = -3011;
    pub const UV_EAI_BADHINTS: i32 = -3013;
    pub const UV_UNKNOWN: i32 = -4094;
};

pub const AI_V4MAPPED: i32 = if (is_windows) 2048 else @intCast(@as(u32, @bitCast(std.c.AI{ .V4MAPPED = true })));
pub const AI_ADDRCONFIG: i32 = if (is_windows) 1024 else @intCast(@as(u32, @bitCast(std.c.AI{ .ADDRCONFIG = true })));
pub const AI_ALL: i32 = if (is_windows) 256 else @intCast(@as(u32, @bitCast(std.c.AI{ .ALL = true })));

@c {
    fn getaddrinfo(
        node: ([*:0]const u8!)?,
        service: ([*:0]const u8!)?,
        hints: (*const addrinfo!)?,
        res: *((*addrinfo!)?)!,
    ): i32;
    fn freeaddrinfo(res: *addrinfo!);
    fn getnameinfo(
        sa: *const std.posix.sockaddr!,
        salen: std.posix.socklen_t,
        host: [*]u8!,
        hostlen: std.posix.socklen_t,
        serv: [*]u8!,
        servlen: std.posix.socklen_t,
        flags: i32,
    ): i32;
}

pub enum AddrInfoLookupResult {
    ok: AddrInfoList,
    status: i32,
}

/// What `getaddrinfo` returns. Owned RAII list freed via `freeaddrinfo` on `~init()`.
pub struct AddrInfoList {
    head: (*addrinfo!)?,

    static fn lookup(
        host: ([:0]const u8)?,
        service: ([:0]const u8)?,
        hints: (*const addrinfo)?,
    ): AddrInfoLookupResult {
        let list: (*addrinfo!)? = null;
        const host_ptr: ([*:0]const u8!)? = if (h := host) h.ptr else null;
        const serv_ptr: ([*:0]const u8!)? = if (s := service) s.ptr else null;
        const hints_ptr: (*const addrinfo!)? = if (hp := hints) unsafe { @ptrCast(hp) } else null;
        const status = unsafe { getaddrinfo(host_ptr, serv_ptr, hints_ptr, &list) };
        if (status == 0) {
            if (head := list) {
                return .ok(AddrInfoList{ head: head });
            }
        }
        return .status(status);
    }

    fn addresses(): Addresses {
        if (h := _.head) {
            return Addresses{ current: unsafe { @ptrCast(h) } };
        }
        return Addresses{ current: null };
    }

    ~init() {
        if (h := _.head) {
            unsafe { freeaddrinfo(h); }
            _.head = null;
        }
    }
}

/// Iterator over the bytes of each non-null `ai_addr` of a `getaddrinfo` result.
pub struct Addresses {
    current: (*const addrinfo!)?,

    fn next(*_): ([]const u8)? {
        while (entry := _.current) {
            _.current = unsafe { entry.next };
            if (addr := unsafe { entry.addr }) {
                const len: usize = @intCast(unsafe { entry.addrlen });
                const raw: [*]const u8! = unsafe { @ptrCast(addr) };
                return unsafe { raw[0..len] };
            }
        }
        return null;
    }

    fn count(): usize {
        let iter = Addresses{ current: _.current };
        let total: usize = 0;
        while (iter.next() != null) {
            total += 1;
        }
        return total;
    }
}

/// `status` is an `EAI_*`, or 0.
pub fn getaddrinfoError(status: i32): DnsFault? {
    if (status == 0) return null;
    if (is_windows) {
        if (status == eai.AGAIN) return .EAI_AGAIN;
        if (status == eai.BADFLAGS) return .EBADFLAGS;
        if (status == eai.FAMILY) return .EBADFAMILY;
        if (status == eai.MEMORY) return .ENOMEM;
        if (status == eai.SERVICE) return .ESERVICE;
        if (status == eai.SOCKTYPE) return .ECONNREFUSED;
        if (status == eai.WSA_E_CANCELLED) return .ECANCELLED;
        return .ENOTFOUND;
    }
    if (status == eai.NODATA || status == eai.NONAME) return .ENOTFOUND;
    if (status == eai.ADDRFAMILY || status == eai.FAMILY) return .EBADFAMILY;
    if (status == eai.AGAIN) return .EAI_AGAIN;
    if (status == eai.FAIL) return .EBADRESP;
    if (is_gnu && status == eai.IDN_ENCODE) return .EBADSTR;
    if (status == eai.BADFLAGS) return .EBADFLAGS;
    if (status == eai.MEMORY) return .ENOMEM;
    if (status == eai.SERVICE) return .ESERVICE;
    if ((is_linux || is_android) && status == eai.SOCKTYPE) return .ECONNREFUSED;
    if (status == eai.SYSTEM) return .ESERVFAIL;
    return .ENOTIMP;
}

fn lastErrno(): i32 {
    if (is_windows) return 0;
    const e_ptr = std.c._errno();
    return unsafe { e_ptr.* };
}

fn translateSysError(status: i32): i32 {
    if (status < 0) return status;
    return uv.UV_UNKNOWN;
}

/// Reads `errno` on Unix when `status == EAI_SYSTEM`.
fn toUvError(status: i32): i32 {
    if (is_windows) {
        if (status == eai.AGAIN) return uv.UV_EAI_AGAIN;
        if (status == eai.BADFLAGS) return uv.UV_EAI_BADFLAGS;
        if (status == eai.FAIL) return uv.UV_EAI_FAIL;
        if (status == eai.FAMILY) return uv.UV_EAI_FAMILY;
        if (status == eai.MEMORY) return uv.UV_EAI_MEMORY;
        if (status == eai.NODATA) return uv.UV_EAI_NODATA;
        if (status == eai.NONAME) return uv.UV_EAI_NONAME;
        if (status == eai.SERVICE) return uv.UV_EAI_SERVICE;
        if (status == eai.SOCKTYPE) return uv.UV_EAI_SOCKTYPE;
        if (status == eai.WSA_E_CANCELLED) return uv.UV_EAI_CANCELED;
        const translated = translateSysError(status);
        return if (translated == uv.UV_UNKNOWN) uv.UV_EAI_NONAME else translated;
    }
    if (status == eai.ADDRFAMILY) return uv.UV_EAI_ADDRFAMILY;
    if (status == eai.AGAIN) return uv.UV_EAI_AGAIN;
    if (status == eai.BADFLAGS) return uv.UV_EAI_BADFLAGS;
    if (status == eai.FAMILY) return uv.UV_EAI_FAMILY;
    if (status == eai.MEMORY) return uv.UV_EAI_MEMORY;
    if (status == eai.NODATA) return uv.UV_EAI_NODATA;
    if (status == eai.NONAME) return uv.UV_EAI_NONAME;
    if (status == eai.OVERFLOW) return uv.UV_EAI_OVERFLOW;
    if (status == eai.SERVICE) return uv.UV_EAI_SERVICE;
    if (status == eai.SOCKTYPE) return uv.UV_EAI_SOCKTYPE;
    if (status == eai.BADHINTS) return uv.UV_EAI_BADHINTS;
    if (status == eai.PROTOCOL) return uv.UV_EAI_PROTOCOL;
    if (status == eai.SYSTEM) {
        const sys_errno = lastErrno();
        if (sys_errno != 0) return -sys_errno;
    }
    return uv.UV_EAI_FAIL;
}

/// Why the system's resolver gave no address.
pub struct AddrInfoFault {
    fault: DnsFault,
    /// The `UV_E*` that Node.js has for it.
    uv_code: i32,

    static const NOT_FOUND: AddrInfoFault = AddrInfoFault{
        fault: .ENOTFOUND,
        uv_code: uv.UV_EAI_NONAME,
    };

    /// As `getaddrinfoError`. Reads `errno`.
    static fn init(status: i32): AddrInfoFault? {
        if (f := getaddrinfoError(status)) {
            return AddrInfoFault{
                fault: f,
                uv_code: toUvError(status),
            };
        }
        return null;
    }
}

pub enum NameInfoLookupResult {
    ok: NameInfo,
    uv_code: i32,
}

fn sliceToNul(buf: []const u8): []const u8 {
    let i: usize = 0;
    while (i < buf.len) : (i += 1) {
        if (buf[i] == 0) return buf[0..i];
    }
    return buf;
}

/// As the system gives them. UTF-8 on Windows.
pub struct NameInfo {
    host: ByteBuf,
    service: ByteBuf,

    static const NI_MAXHOST: usize = 1025;
    static const NI_MAXSERV: usize = 32;

    /// Blocks. Error payload is a `UV_E*`.
    static fn lookup(address: Address): NameInfoLookupResult {
        const raw = address.asBytes();
        if (raw.len < @sizeOf(std.posix.sockaddr)) {
            return .uv_code(uv.UV_EAI_FAIL);
        }
        let host_buf: [NI_MAXHOST]u8 = @splat(0);
        let serv_buf: [NI_MAXSERV]u8 = @splat(0);
        const sa: *const std.posix.sockaddr! = unsafe { @ptrCast(@alignCast(raw.ptr)) };
        const status = unsafe {
            getnameinfo(
                sa,
                @intCast(raw.len),
                &host_buf,
                @intCast(NI_MAXHOST),
                &serv_buf,
                @intCast(NI_MAXSERV),
                sock.NI_NAMEREQD,
            )
        };
        if (status != 0) {
            return .uv_code(toUvError(status));
        }
        const host = ByteBuf.fromSlice(sliceToNul(host_buf[0..]));
        const service = ByteBuf.fromSlice(sliceToNul(serv_buf[0..]));
        return .ok(NameInfo{ host: move host, service: move service });
    }
}

/// What `getaddrinfoError` takes for the `EAI_*` called `name`.
pub fn getaddrinfoStatusByName(name: []const u8): i32? {
    if (std.mem.eql(u8, name, "EAI_AGAIN")) return eai.AGAIN;
    if (std.mem.eql(u8, name, "EAI_FAIL")) return eai.FAIL;
    if (std.mem.eql(u8, name, "EAI_NONAME")) return eai.NONAME;
    return null;
}

pub enum SocketType: u8 {
    unspecified = 0,
    stream = 1,
    dgram = 2,

    static fn fromString(text: []const u8): SocketType? {
        if (std.mem.eql(u8, text, "stream") || std.mem.eql(u8, text, "tcp")) return .stream;
        if (std.mem.eql(u8, text, "dgram") || std.mem.eql(u8, text, "udp")) return .dgram;
        return null;
    }

    fn toLibc(): i32 {
        return switch (_) {
            .unspecified => 0,
            .stream => sock.SOCK_STREAM,
            .dgram => sock.SOCK_DGRAM,
        };
    }
}

pub enum Protocol: u8 {
    unspecified = 0,
    tcp = 1,
    udp = 2,

    static fn fromString(text: []const u8): Protocol? {
        if (std.mem.eql(u8, text, "tcp")) return .tcp;
        if (std.mem.eql(u8, text, "udp")) return .udp;
        return null;
    }

    fn toLibc(): i32 {
        return switch (_) {
            .unspecified => 0,
            .tcp => sock.IPPROTO_TCP,
            .udp => sock.IPPROTO_UDP,
        };
    }
}

pub enum Backend: u8 {
    c_ares = 0,
    system = 1,
    libc = 2,

    static fn default(): Backend {
        if (is_macos || is_windows || is_android) return .system;
        return .c_ares;
    }

    static fn fromString(text: []const u8): Backend? {
        if (std.mem.eql(u8, text, "c-ares") || std.mem.eql(u8, text, "c_ares") ||
            std.mem.eql(u8, text, "cares") || std.mem.eql(u8, text, "async"))
        {
            return .c_ares;
        }
        if (std.mem.eql(u8, text, "libc") || std.mem.eql(u8, text, "getaddrinfo")) return .libc;
        if (std.mem.eql(u8, text, "system")) return .system;
        return null;
    }
}

pub fn familyFromString(text: []const u8): Family? {
    if (std.mem.eql(u8, text, "IPv4") || std.mem.eql(u8, text, "ipv4")) return .inet;
    if (std.mem.eql(u8, text, "IPv6") || std.mem.eql(u8, text, "ipv6")) return .inet6;
    if (std.mem.eql(u8, text, "any")) return .unspecified;
    return null;
}

pub enum OptionsFromJsFault: u8 {
    invalid_family,
    invalid_socket_type,
    invalid_protocol,
    invalid_backend,
    invalid_flags,

    fn asStr(): []const u8 {
        return switch (_) {
            .invalid_family => "InvalidFamily",
            .invalid_socket_type => "InvalidSocketType",
            .invalid_protocol => "InvalidProtocol",
            .invalid_backend => "InvalidBackend",
            .invalid_flags => "InvalidFlags",
        };
    }
}

/// Hashed as a packed u64 — bit layout: family:2, socktype:2, protocol:2,
/// backend:2, flags:32 (AI_*), _:24.
pub struct Options {
    family: Family = .unspecified,
    socktype: SocketType = .stream,
    protocol: Protocol = .unspecified,
    backend: Backend = Backend.default(),
    flags: i32 = 0,

    static fn default(): Options {
        return Options{
            family: .unspecified,
            socktype: .stream,
            protocol: .unspecified,
            backend: Backend.default(),
            flags: 0,
        };
    }

    fn toLibc(): addrinfo? {
        if (_.family == .unspecified && _.socktype == .unspecified && _.protocol == .unspecified && _.flags == 0) {
            return null;
        }
        let hints: addrinfo = std.mem.zeroes(addrinfo);
        hints.family = switch (_.family) {
            .unspecified => 0,
            .inet => sock.AF_INET,
            .inet6 => sock.AF_INET6,
        };
        hints.socktype = _.socktype.toLibc();
        hints.protocol = _.protocol.toLibc();
        hints.flags = @bitCast(_.flags);
        return hints;
    }

    /// Reconstructs the packed u64 byte layout for hashing.
    fn toPackedBytes(): [8]u8 {
        const fam_bits: u8 = @as(u8, @intFromEnum(_.family)) & 0b11;
        const sock_bits: u8 = (@as(u8, @intFromEnum(_.socktype)) & 0b11) << 2;
        const proto_bits: u8 = (@as(u8, @intFromEnum(_.protocol)) & 0b11) << 4;
        const back_bits: u8 = (@as(u8, @intFromEnum(_.backend)) & 0b11) << 6;
        let out: [8]u8 = @splat(0);
        out[0] = fam_bits | sock_bits | proto_bits | back_bits;
        const flag_u32: u32 = @bitCast(_.flags);
        const flag_bytes = std.mem.toBytes(flag_u32);
        out[1] = flag_bytes[0];
        out[2] = flag_bytes[1];
        out[3] = flag_bytes[2];
        out[4] = flag_bytes[3];
        return out;
    }
}

pub struct GetAddrInfo {
    name: ByteBuf,
    port: u16 = 0,
    options: Options = Options.default(),

    static fn init(): GetAddrInfo {
        return GetAddrInfo{
            name: ByteBuf.init(),
            port: 0,
            options: Options.default(),
        };
    }

    fn hash(): u64 {
        let hasher = std.hash.Wyhash.init(0);
        const port_bytes = std.mem.toBytes(_.port);
        hasher.update(port_bytes[0..]);
        const packed_opts = _.options.toPackedBytes();
        hasher.update(packed_opts[0..]);
        hasher.update(_.name.asSlice());
        return hasher.final();
    }
}

/// Raw sockaddr storage mirroring `bun_sys::net::Address`.
pub struct Address {
    storage: std.posix.sockaddr.storage = std.mem.zeroes(std.posix.sockaddr.storage),
    len: usize = 0,

    static fn fromBytes(bytes: []const u8): Address {
        let out = Address{};
        const copy_len = @min(bytes.len, @sizeOf(std.posix.sockaddr.storage));
        const dst: [*]u8! = unsafe { @ptrCast(&out.storage) };
        if (copy_len > 0) {
            unsafe { @memcpy(dst[0..copy_len], bytes[0..copy_len]); }
        }
        out.len = copy_len;
        return out;
    }

    fn asBytes(): []const u8 {
        const src: [*]const u8! = unsafe { @ptrCast(&_.storage) };
        return unsafe { src[0.._.len] };
    }

    fn asUnixPath(): ByteBuf? {
        if (is_windows) return null;
        if (_.len < @sizeOf(std.posix.sockaddr.un)) return null;
        if (_.storage.family != std.posix.AF.UNIX) return null;
        const un: *const std.posix.sockaddr.un! = unsafe { @ptrCast(@alignCast(&_.storage)) };
        return ByteBuf.fromSlice(sliceToNul(unsafe { un.path[0..] }));
    }

    fn toNetAddress(): std.net.Address? {
        if (_.storage.family == std.posix.AF.INET && _.len >= @sizeOf(std.posix.sockaddr.in)) {
            const sa_in: *const std.posix.sockaddr.in! = unsafe { @ptrCast(@alignCast(&_.storage)) };
            return std.net.Address{ in: std.net.Ip4Address{ sa: unsafe { sa_in.* } } };
        }
        if (_.storage.family == std.posix.AF.INET6 && _.len >= @sizeOf(std.posix.sockaddr.in6)) {
            const sa_in6: *const std.posix.sockaddr.in6! = unsafe { @ptrCast(@alignCast(&_.storage)) };
            return std.net.Address{ in6: std.net.Ip6Address{ sa: unsafe { sa_in6.* } } };
        }
        return null;
    }
}

pub struct GetAddrInfoResult {
    address: Address,
    ttl: u32,
}

pub type ResultList = OwnedList(GetAddrInfoResult);

pub fn toResultList(addr_info: AddrInfoList): ResultList {
    let iter = addr_info.addresses();
    let list = ResultList.init();
    list.reserveExact(iter.count());
    while (raw := iter.next()) {
        list.push(GetAddrInfoResult{
            address: Address.fromBytes(raw),
            // no TTL in POSIX getaddrinfo()
            ttl: 0,
        });
    }
    return move list;
}

pub fn addressToString(address: Address): ByteBuf {
    if (!is_windows) {
        if (un_path := address.asUnixPath()) {
            return move un_path;
        }
    }
    if (net_addr := address.toNetAddress()) {
        let buf: [96]u8 = @splat(0);
        if (net_addr.any.family == std.posix.AF.INET) {
            const b = @as([4]u8, @bitCast(net_addr.in.sa.addr));
            const s = std.fmt.bufPrint(buf[0..], "{d}.{d}.{d}.{d}", .{ b[0], b[1], b[2], b[3] }) catch return ByteBuf.init();
            return ByteBuf.fromSlice(s);
        }
        if (net_addr.any.family == std.posix.AF.INET6) {
            const scope = net_addr.in6.sa.scope_id;
            const s = if (scope != 0)
                (std.fmt.bufPrint(buf[0..], "{f}%{d}", .{ net_addr.in6, scope }) catch return ByteBuf.init())
            else
                (std.fmt.bufPrint(buf[0..], "{f}", .{ net_addr.in6 }) catch return ByteBuf.init());
            return ByteBuf.fromSlice(s);
        }
    }
    return ByteBuf.init();
}

// ──────────────────────────────────────────────────────────────────────────
// Order — DNS result ordering (verbatim/ipv4first/ipv6first).
// ──────────────────────────────────────────────────────────────────────────

pub enum Order: u8 {
    verbatim = 0,
    ipv4first = 4,
    ipv6first = 6,

    static fn fromString(order: []const u8): Order? {
        if (std.mem.eql(u8, order, "verbatim") || std.mem.eql(u8, order, "0")) return .verbatim;
        if (std.mem.eql(u8, order, "ipv4first") || std.mem.eql(u8, order, "4")) return .ipv4first;
        if (std.mem.eql(u8, order, "ipv6first") || std.mem.eql(u8, order, "6")) return .ipv6first;
        return null;
    }

    fn asStr(): []const u8 {
        return switch (_) {
            .verbatim => "verbatim",
            .ipv4first => "ipv4first",
            .ipv6first => "ipv6first",
        };
    }

    static fn fromStringOrDie(order: []const u8): Order {
        if (parsed := Order.fromString(order)) return parsed;
        std.debug.print(
            "error: Invalid --dns-result-order: \"{s}\". Must be \"verbatim\", \"ipv4first\" or \"ipv6first\"\n",
            .{ order },
        );
        std.process.exit(1);
    }

    /// The address family `fetch()` and `Bun.connect()` dial first.
    static fn forConnect(): Order {
        const raw = connect_order.load(.seq_cst);
        if (raw == 4) return .ipv4first;
        if (raw == 6) return .ipv6first;
        return .verbatim;
    }

    static fn setForConnect(order: Order) {
        connect_order.store(@intFromEnum(order), .seq_cst);
    }
}

let connect_order: std.atomic.Value(u8) = std.atomic.Value(u8).init(@intFromEnum(Order.verbatim));

fn isIpLiteral(name: []const u8): bool {
    if (v4 := std.net.Ip4Address.parse(name, 0) catch null) {
        * = v4;
        return true;
    }
    if (v6 := std.net.Ip6Address.parse(name, 0) catch null) {
        * = v6;
        return true;
    }
    if (percent := std.mem.indexOfScalar(u8, name, '%')) {
        if (percent > 0 && percent + 1 < name.len) {
            if (v6 := std.net.Ip6Address.parse(name[0..percent], 0) catch null) {
                * = v6;
                return true;
            }
        }
    }
    return false;
}

/// A numeric address, or a host name within the RFC 1035 limits made of the bytes
/// `dns_client` allows in one or of non-ASCII bytes (UTF-8 mDNS names).
pub fn isValidHostname(name: []const u8): bool {
    if (name.len == 0) return false;
    for (b of name) {
        if (b == 0) return false;
    }
    if (isIpLiteral(name)) return true;

    const trimmed = if (name[name.len - 1] == '.') name[0 .. name.len - 1] else name;
    if (trimmed.len == 0 || trimmed.len > 253) return false;

    let start: usize = 0;
    let i: usize = 0;
    while (i <= trimmed.len) : (i += 1) {
        if (i == trimmed.len || trimmed[i] == '.') {
            const label = trimmed[start..i];
            if (label.len == 0 || label.len > 63) return false;
            for (b of label) {
                if (!dns_client.isHostnameByte(b) && b < 0x80) return false;
            }
            start = i + 1;
        }
    }
    return true;
}

fn isAllAscii(bytes: []const u8): bool {
    for (b of bytes) {
        if (b >= 0x80) return false;
    }
    return true;
}

/// https://url.spec.whatwg.org/#ends-in-a-number-checker
pub fn hasNumericLastLabel(name: []const u8): bool {
    const trimmed = if (name.len > 0 && name[name.len - 1] == '.') name[0 .. name.len - 1] else name;
    let last_start: usize = 0;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        if (trimmed[i] == '.') last_start = i + 1;
    }
    const last = trimmed[last_start..];
    if (last.len >= 2 && last[0] == '0' && last[1] == 'x') {
        for (b of last[2..]) {
            if (!std.ascii.isHex(b)) return false;
        }
        return true;
    }
    for (b of last) {
        if (!std.ascii.isDigit(b)) return false;
    }
    return true;
}

/// UTS #46 ToASCII entry point (Windows IDN path; returns null if already ASCII or invalid).
pub fn toAscii(name: []const u8): ByteBuf? {
    const MAX_NAME_LEN: usize = 255;
    if (name.len > MAX_NAME_LEN || isAllAscii(name)) return null;
    if (isIpLiteral(name) || hasNumericLastLabel(name)) return null;
    if (!isValidHostname(name)) return null;
    return ByteBuf.fromSlice(name);
}
