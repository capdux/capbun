// Source: bun-v1.5.0 src/uws_sys/udp.rs | Eco: decouple

import bun from "bun";
import { Loop } from "./Loop.cp";

pub type ConstRawPtr = *!?;
pub type PayloadPtr = [*]const u8!;
pub const UdpDataCbFn = *const fn (*Socket, *PacketBuffer, i32) callconv(.c) void;
pub type OptUdpDataCb = UdpDataCbFn?;
pub const UdpSimpleCbFn = *const fn (*Socket) callconv(.c) void;
pub type OptUdpSimpleCb = UdpSimpleCbFn?;
pub const UdpRecvErrCbFn = *const fn (*Socket, i32) callconv(.c) void;
pub type OptUdpRecvErrCb = UdpRecvErrCbFn?;

pub enum SocketBuffer: u8 {
    Send = 0,
    Receive = 1,
}

pub enum Membership: u8 {
    Add = 0,
    Drop = 1,
}

/// Mirrors `struct us_udp_datagram_t` (payload slice + optional peer address).
@c pub struct Datagram {
    payload_ptr: [*]const u8!,
    payload_len: usize,
    address: *!?,
}

@c {
    fn us_create_udp_socket(loop: (*Loop)?, data_cb: OptUdpDataCb, drain_cb: OptUdpSimpleCb, close_cb: OptUdpSimpleCb, recv_error_cb: OptUdpRecvErrCb, host: cstr?, port: u16, options: i32, err_out: (*i32)?, user_data: *!?): (*Socket)?;
    fn us_create_udp_socket_from_fd(loop: (*Loop)?, data_cb: OptUdpDataCb, drain_cb: OptUdpSimpleCb, close_cb: OptUdpSimpleCb, recv_error_cb: OptUdpRecvErrCb, fd: i32, user_data: *!?): (*Socket)?;
    fn us_udp_socket_fd(socket: *Socket): i32;
    fn us_udp_socket_connect(socket: *Socket, hostname: cstr, port: u32): i32;
    fn us_udp_socket_disconnect(socket: *Socket): i32;
    fn us_udp_socket_send(socket: *Socket, payloads: [*c]const [*c]const u8, lengths: [*c]const usize, addresses: [*c]const ConstRawPtr, count: i32): i32;
    fn us_udp_socket_user(socket: *Socket): *!?;
    fn us_udp_socket_bind(socket: *Socket, hostname: cstr, port: u32): i32;
    fn us_udp_socket_bound_port(socket: *Socket): i32;
    fn us_udp_socket_bound_ip(socket: *Socket, buf: [*c]u8, length: *i32);
    fn us_udp_socket_remote_ip(socket: *Socket, buf: [*c]u8, length: *i32);
    fn us_udp_socket_close(socket: *Socket);
    fn us_udp_socket_buffer_size(socket: *Socket, is_recv: i32, size: i32, out: *i32): i32;
    fn us_udp_socket_set_broadcast(socket: *Socket, enabled: i32): i32;
    fn us_udp_socket_set_ttl_unicast(socket: *Socket, ttl: i32): i32;
    fn us_udp_socket_set_ttl_multicast(socket: *Socket, ttl: i32): i32;
    fn us_udp_socket_set_multicast_loopback(socket: *Socket, enabled: i32): i32;
    fn us_udp_socket_set_multicast_interface(socket: *Socket, iface: *const std.posix.sockaddr.storage): i32;
    fn us_udp_socket_set_membership(socket: *Socket, address: *const std.posix.sockaddr.storage, iface: (*const std.posix.sockaddr.storage)?, drop: i32): i32;
    fn us_udp_socket_set_source_specific_membership(socket: *Socket, source: *const std.posix.sockaddr.storage, group: *const std.posix.sockaddr.storage, iface: (*const std.posix.sockaddr.storage)?, drop: i32): i32;

    fn us_udp_packet_buffer_peer(buf: *PacketBuffer, index: i32): *std.posix.sockaddr.storage;
    fn us_udp_packet_buffer_payload(buf: *PacketBuffer, index: i32): [*]u8!;
    fn us_udp_packet_buffer_payload_length(buf: *PacketBuffer, index: i32): i32;
    fn us_udp_packet_buffer_truncated(buf: *PacketBuffer, index: i32): i32;

    fn bsd_create_socket(domain: i32, sock_type: i32, protocol: i32, err_out: *i32): i32;
    fn bsd_close_socket(fd: i32);
    fn bsd_set_reuseaddr(fd: i32): i32;
    fn bsd_bind_udp_fd(fd: i32, addr: *const !, addrlen: i32, flags: i32): i32;
}

/// Raw POSIX UDP socket helpers (delegating to bsd.cpp).
pub fn rawCreateSocket(domain: i32, sock_type: i32, protocol: i32, err_out: *i32): i32 {
    return bsd_create_socket(domain, sock_type, protocol, err_out);
}

pub fn rawCloseSocket(fd: i32) {
    bsd_close_socket(fd);
}

pub fn rawSetReuseAddr(fd: i32): i32 {
    return bsd_set_reuseaddr(fd);
}

pub fn rawBindUdpFd(fd: i32, addr: *const !, addrlen: i32, flags: i32): i32 {
    return unsafe { bsd_bind_udp_fd(fd, addr, addrlen, flags) };
}

/// Owned handle for `us_udp_socket_t`; closes on drop unless transferred via `intoRaw`.
pub struct OwnedSocket {
    raw: (*Socket)? = null,

    ~init() {
        if (s := _.raw) {
            _.raw = null;
            us_udp_socket_close(s);
        }
    }

    static fn fromRaw(s: *Socket): OwnedSocket {
        return OwnedSocket{ raw: s };
    }

    fn asSocket(): (*Socket)? {
        return _.raw;
    }

    fn intoRaw(*_): (*Socket)? {
        let s = _.raw;
        _.raw = null;
        return s;
    }
}

export @opaque class Socket {
    pub static fn create(loop: *Loop, data_cb: OptUdpDataCb, drain_cb: OptUdpSimpleCb, close_cb: OptUdpSimpleCb, recv_error_cb: OptUdpRecvErrCb, host: cstr?, port: u16, options: i32, err_out: (*i32)?, user_data: *!?): (*Socket)? {
        return us_create_udp_socket(loop, data_cb, drain_cb, close_cb, recv_error_cb, host, port, options, err_out, user_data);
    }

    pub static fn createFromFd(loop: *Loop, data_cb: OptUdpDataCb, drain_cb: OptUdpSimpleCb, close_cb: OptUdpSimpleCb, recv_error_cb: OptUdpRecvErrCb, fd_val: bun.FD, user_data: *!?): (*Socket)? {
        return us_create_udp_socket_from_fd(loop, data_cb, drain_cb, close_cb, recv_error_cb, fd_val.native(), user_data);
    }

    pub fn fd(*_): bun.FD {
        return bun.FD.fromNative(us_udp_socket_fd(_));
    }

    pub fn send(*_, payloads: []const PayloadPtr, lengths: []const usize, addresses: []const ConstRawPtr): i32 {
        bun.assert(payloads.len == lengths.len && payloads.len == addresses.len);
        return unsafe { us_udp_socket_send(_, @ptrCast(payloads.ptr), lengths.ptr, addresses.ptr, @intCast(payloads.len)) };
    }

    pub fn user(*_): *!? {
        return us_udp_socket_user(_);
    }

    pub fn bind(*_, hostname: cstr, port: u32): i32 {
        return us_udp_socket_bind(_, hostname, port);
    }

    pub fn boundIp(*_, buf: [*c]u8, length: *i32) {
        us_udp_socket_bound_ip(_, buf, length);
    }

    pub fn remoteIp(*_, buf: [*c]u8, length: *i32) {
        us_udp_socket_remote_ip(_, buf, length);
    }

    pub fn connect(*_, hostname: cstr, port: u32): i32 {
        return us_udp_socket_connect(_, hostname, port);
    }

    pub fn bufferSize(*_, buffer: SocketBuffer, size: i32, out: *i32): i32 {
        let is_recv: i32 = if (buffer == SocketBuffer.Receive) 1 else 0;
        return us_udp_socket_buffer_size(_, is_recv, size, out);
    }

    pub fn setBroadcast(*_, enabled: bool): i32 {
        let en: i32 = if (enabled) 1 else 0;
        return us_udp_socket_set_broadcast(_, en);
    }

    pub fn setUnicastTTL(*_, ttl: i32): i32 {
        return us_udp_socket_set_ttl_unicast(_, ttl);
    }

    pub fn setMulticastTTL(*_, ttl: i32): i32 {
        return us_udp_socket_set_ttl_multicast(_, ttl);
    }

    pub fn setMulticastLoopback(*_, enabled: bool): i32 {
        let en: i32 = if (enabled) 1 else 0;
        return us_udp_socket_set_multicast_loopback(_, en);
    }

    pub fn setMulticastInterface(*_, iface: *const std.posix.sockaddr.storage): i32 {
        return us_udp_socket_set_multicast_interface(_, iface);
    }

    pub fn setMembership(*_, address: *const std.posix.sockaddr.storage, iface: (*const std.posix.sockaddr.storage)?, drop: bool): i32 {
        let d: i32 = if (drop) 1 else 0;
        return us_udp_socket_set_membership(_, address, iface, d);
    }

    pub fn setMembershipChange(*_, address: *const std.posix.sockaddr.storage, iface: (*const std.posix.sockaddr.storage)?, change: Membership): i32 {
        return _.setMembership(address, iface, change == Membership.Drop);
    }

    pub fn setSourceSpecificMembership(*_, source: *const std.posix.sockaddr.storage, group: *const std.posix.sockaddr.storage, iface: (*const std.posix.sockaddr.storage)?, drop: bool): i32 {
        let d: i32 = if (drop) 1 else 0;
        return us_udp_socket_set_source_specific_membership(_, source, group, iface, d);
    }

    pub fn setSourceSpecificMembershipChange(*_, source: *const std.posix.sockaddr.storage, group: *const std.posix.sockaddr.storage, iface: (*const std.posix.sockaddr.storage)?, change: Membership): i32 {
        return _.setSourceSpecificMembership(source, group, iface, change == Membership.Drop);
    }

    pub fn boundPort(*_): i32 {
        return us_udp_socket_bound_port(_);
    }

    pub fn close(*_) {
        us_udp_socket_close(_);
    }

    pub fn disconnect(*_): i32 {
        return us_udp_socket_disconnect(_);
    }
}

pub struct Packet {
    buf: *PacketBuffer,
    index: i32,

    fn peer(): *std.posix.sockaddr.storage {
        return us_udp_packet_buffer_peer(_.buf, _.index);
    }

    fn payload(): []const u8 {
        let p = us_udp_packet_buffer_payload(_.buf, _.index);
        let len = us_udp_packet_buffer_payload_length(_.buf, _.index);
        return unsafe { p[0..(len as usize)] };
    }

    fn isTruncated(): bool {
        return us_udp_packet_buffer_truncated(_.buf, _.index) != 0;
    }
}

pub struct Packets {
    buf: *PacketBuffer,
    next_index: i32,
    count: i32,

    static fn init(buf: *PacketBuffer, count: i32): Packets {
        return Packets{ buf: buf, next_index: 0, count: count };
    }

    fn next(*_): Packet? {
        if (_.next_index >= _.count) return null;
        let idx = _.next_index;
        _.next_index += 1;
        return Packet{ buf: _.buf, index: idx };
    }
}

export @opaque class PacketBuffer {
    pub fn getPeer(*_, index: i32): *std.posix.sockaddr.storage {
        return us_udp_packet_buffer_peer(_, index);
    }

    pub fn getPayload(*_, index: i32): u8[] {
        let payload = us_udp_packet_buffer_payload(_, index);
        let len = us_udp_packet_buffer_payload_length(_, index);
        return unsafe { payload[0..(len as usize)] };
    }

    pub fn getTruncated(*_, index: i32): bool {
        return us_udp_packet_buffer_truncated(_, index) != 0;
    }

    pub fn packets(*_, count: i32): Packets {
        return Packets.init(_, count);
    }
}
