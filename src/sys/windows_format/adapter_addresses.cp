// Source: bun-v1.5.0 src/sys/windows_format/adapter_addresses.rs | Eco: standalone
//! Parser for `GetAdaptersAddresses` output: linked lists with pointers into the same buffer.

import builtin from "builtin";
import addr_info from "./addr_info.cp";
import wtf16 from "./wtf16.cp";

/// The leading fields of `IP_ADAPTER_ADDRESSES_LH`.
@c struct Adapter {
    length: u32,
    if_index: u32,
    next: usize,
    adapter_name: usize,
    first_unicast_address: usize,
    first_anycast_address: usize,
    first_multicast_address: usize,
    first_dns_server_address: usize,
    dns_suffix: usize,
    description: usize,
    friendly_name: usize,
    physical_address: [8]u8,
    physical_address_length: u32,
    flags: u32,
    mtu: u32,
    if_type: u32,
    oper_status: u32,
    ipv6_if_index: u32,
}

/// `IP_ADAPTER_UNICAST_ADDRESS_LH`.
@c struct UnicastAddress {
    length: u32,
    flags: u32,
    next: usize,
    sockaddr: usize,
    sockaddr_length: u32,
    padding: u32,
    prefix_origin: u32,
    suffix_origin: u32,
    dad_state: u32,
    valid_lifetime: u32,
    preferred_lifetime: u32,
    lease_lifetime: u32,
    on_link_prefix_length: u8,
    tail_padding: [7]u8,
}

@c struct SockaddrIn {
    family: u16,
    port: u16,
    address: [4]u8,
    zero: [8]u8,
}

@c struct SockaddrIn6 {
    family: u16,
    port: u16,
    flow_info: u32,
    address: [16]u8,
    scope_id: u32,
}

comptime {
    if (@sizeOf(SockaddrIn) != 16) @compileError("SockaddrIn size mismatch");
    if (@sizeOf(SockaddrIn6) != 28) @compileError("SockaddrIn6 size mismatch");
    if (@sizeOf(usize) == 8) {
        if (@offsetOf(Adapter, "first_unicast_address") != 24) @compileError("Adapter.first_unicast_address offset");
        if (@offsetOf(Adapter, "friendly_name") != 72) @compileError("Adapter.friendly_name offset");
        if (@offsetOf(Adapter, "physical_address") != 80) @compileError("Adapter.physical_address offset");
        if (@offsetOf(Adapter, "physical_address_length") != 88) @compileError("Adapter.physical_address_length offset");
        if (@offsetOf(Adapter, "if_type") != 100) @compileError("Adapter.if_type offset");
        if (@offsetOf(Adapter, "oper_status") != 104) @compileError("Adapter.oper_status offset");
        if (@offsetOf(UnicastAddress, "sockaddr") != 16) @compileError("UnicastAddress.sockaddr offset");
        if (@offsetOf(UnicastAddress, "on_link_prefix_length") != 56) @compileError("UnicastAddress.on_link_prefix_length offset");
        if (@sizeOf(UnicastAddress) != 64) @compileError("UnicastAddress size mismatch");
    }
}

const IF_OPER_STATUS_UP: u32 = 1;
const IF_TYPE_SOFTWARE_LOOPBACK: u32 = 24;

pub union(enum) IpAddr {
    v4: [4]u8,
    v6: [16]u8,
}

pub struct InterfaceAddress {
    ip: IpAddr,
    prefix_len: u8,
    /// `null` for IPv4.
    scope_id: u32? = null,

    fn netmask(): IpAddr {
        return switch (_.ip) {
            .v4 => {
                let out: [4]u8 = [0xFF, 0xFF, 0xFF, 0xFF];
                if (_.prefix_len < 32) {
                    const mask: u32 = ~(@as(u32, 0xFFFF_FFFF) >> @as(u5, @intCast(_.prefix_len)));
                    std.mem.writeInt(u32, &out, mask, .big);
                }
                return IpAddr{ v4: out };
            },
            .v6 => {
                let out: [16]u8 = [0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF];
                if (_.prefix_len < 128) {
                    const mask: u128 = ~(@as(u128, std.math.maxInt(u128)) >> @as(u7, @intCast(_.prefix_len)));
                    std.mem.writeInt(u128, &out, mask, .big);
                }
                return IpAddr{ v6: out };
            },
        };
    }
}

/// RAII list of `InterfaceAddress` with deterministic `~init()` cleanup.
pub struct AddressList {
    ptr: [*]InterfaceAddress! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): AddressList { return AddressList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const InterfaceAddress {
        if (_.len_val == 0) { let empty: [0]InterfaceAddress = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn push(*_, item: InterfaceAddress) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(InterfaceAddress, new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
}

/// An adapter that is up and has at least one unicast address.
pub struct Interface {
    /// WTF-8.
    name: wtf16.OwnedBytes,
    /// All zeros unless the physical address is six bytes long.
    mac: [6]u8,
    is_loopback: bool,
    addresses: AddressList,

    ~init() {
        _.name.~init();
        _.addresses.~init();
    }
}

/// RAII list of `Interface` that releases each interface on `~init()`.
pub struct InterfaceList {
    ptr: [*]Interface! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): InterfaceList { return InterfaceList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn slice(): []const Interface {
        if (_.len_val == 0) { let empty: [0]Interface = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn push(*_, move item: Interface) {
        if (_.len_val >= _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(Interface, new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr[_.len_val] = move item; }
        _.len_val += 1;
    }
    ~init() {
        if (_.cap_val > 0) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { _.ptr[i].~init(); }
            }
            unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

fn readPrefix(comptime T: type, bytes: []const u8): T? {
    if (bytes.len < @sizeOf(T)) return null;
    let value: T = undefined;
    @memcpy(std.mem.asBytes(&value), bytes[0..@sizeOf(T)]);
    return value;
}

fn readNativeU16(bytes: []const u8, offset: usize): u16 {
    return std.mem.readInt(u16, bytes[offset..][0..2], builtin.cpu.arch.endian());
}

fn nextNativeUtf16Codepoint(bytes: []const u8, idx: *usize): u32 {
    const i = idx.*;
    const u = readNativeU16(bytes, i);
    if (u >= 0xD800 && u <= 0xDBFF && i + 3 < bytes.len) {
        const next = readNativeU16(bytes, i + 2);
        if (next >= 0xDC00 && next <= 0xDFFF) {
            idx.* = i + 4;
            return 0x10000 + ((@as(u32, u - 0xD800) << 10) | @as(u32, next - 0xDC00));
        }
    }
    idx.* = i + 2;
    return u;
}

fn decodeUnalignedWtf16UntilNul(bytes: []const u8): wtf16.OwnedBytes {
    const even_len = bytes.len - (bytes.len & 1);
    let end: usize = 0;
    while (end < even_len) : (end += 2) {
        if (readNativeU16(bytes, end) == 0) break;
    }
    const prefix = bytes[0..end];
    let total: usize = 0;
    let i: usize = 0;
    while (i < prefix.len) {
        let tmp: [4]u8 = [0, 0, 0, 0];
        total += wtf16.encodeWtf8Rune(&tmp, nextNativeUtf16Codepoint(prefix, &i));
    }
    let out = wtf16.OwnedBytes.init();
    out.allocExact(total);
    const dst = out.sliceMut();
    let written: usize = 0;
    i = 0;
    while (i < prefix.len) {
        let tmp: [4]u8 = [0, 0, 0, 0];
        const seq_len = wtf16.encodeWtf8Rune(&tmp, nextNativeUtf16Codepoint(prefix, &i));
        @memcpy(dst[written .. written + seq_len], tmp[0..seq_len]);
        written += seq_len;
    }
    return move out;
}

struct Buffer {
    bytes: []const u8,
    base_address: usize,

    /// The bytes from `address` to the end. Empty if `address` does not point into the buffer.
    fn resolvePointer(address: usize): []const u8 {
        const offset = address -% _.base_address;
        if (offset > _.bytes.len) return "";
        return _.bytes[offset..];
    }

    fn parseAddress(unicast: UnicastAddress): InterfaceAddress? {
        const raw = _.resolvePointer(unicast.sockaddr);
        const sockaddr_len: usize = unicast.sockaddr_length;
        if (sockaddr_len > raw.len) return null;
        const sockaddr = raw[0..sockaddr_len];
        const family = readPrefix(u16, sockaddr) ?? return null;
        if (family == addr_info.AF_INET) {
            const sa = readPrefix(SockaddrIn, sockaddr) ?? return null;
            const prefix_len: u8 = if (unicast.on_link_prefix_length < 32) unicast.on_link_prefix_length else 32;
            return InterfaceAddress{ ip: IpAddr{ v4: sa.address }, prefix_len: prefix_len, scope_id: null };
        }
        if (family == addr_info.AF_INET6) {
            const sa = readPrefix(SockaddrIn6, sockaddr) ?? return null;
            const prefix_len: u8 = if (unicast.on_link_prefix_length < 128) unicast.on_link_prefix_length else 128;
            return InterfaceAddress{ ip: IpAddr{ v6: sa.address }, prefix_len: prefix_len, scope_id: sa.scope_id };
        }
        return null;
    }

    fn parseInterface(adapter: Adapter): Interface {
        const name = decodeUnalignedWtf16UntilNul(_.resolvePointer(adapter.friendly_name));
        let mac: [6]u8 = [0, 0, 0, 0, 0, 0];
        if (adapter.physical_address_length == 6) {
            @memcpy(mac[0..6], adapter.physical_address[0..6]);
        }
        let addresses = AddressList.init();
        const max_nodes = _.bytes.len / @sizeOf(UnicastAddress);
        let cur_addr = adapter.first_unicast_address;
        let step: usize = 0;
        while (step < max_nodes) : (step += 1) {
            const unicast = readPrefix(UnicastAddress, _.resolvePointer(cur_addr)) ?? break;
            if (parsed := _.parseAddress(unicast)) {
                addresses.push(parsed);
            }
            cur_addr = unicast.next;
        }
        return Interface{
            name: move name,
            mac: mac,
            is_loopback: adapter.if_type == IF_TYPE_SOFTWARE_LOOPBACK,
            addresses: move addresses,
        };
    }
}

/// `base_address` is the address that `bytes` had when the system filled it.
pub fn parseInterfaces(bytes: []const u8, base_address: usize): InterfaceList {
    const buffer = Buffer{ bytes: bytes, base_address: base_address };
    let list = InterfaceList.init();
    const max_adapters = bytes.len / @sizeOf(Adapter);
    let cur_addr = base_address;
    let step: usize = 0;
    while (step < max_adapters) : (step += 1) {
        const adapter = readPrefix(Adapter, buffer.resolvePointer(cur_addr)) ?? break;
        if (adapter.oper_status == IF_OPER_STATUS_UP) {
            let iface = buffer.parseInterface(adapter);
            if (!iface.addresses.isEmpty()) {
                list.push(move iface);
            }
        }
        cur_addr = adapter.next;
    }
    return move list;
}
