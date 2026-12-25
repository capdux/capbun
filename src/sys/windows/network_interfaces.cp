// Source: bun-v1.5.0 src/sys/windows/network_interfaces.rs | Eco: decouple
//! Network adapters and their addresses.

import adapter_addresses from "../windows_format/adapter_addresses.cp";

pub type ULONG = u32;
pub type DWORD = u32;

const AF_UNSPEC: ULONG = 0;
const GAA_FLAG_SKIP_ANYCAST: ULONG = 0x2;
const GAA_FLAG_SKIP_MULTICAST: ULONG = 0x4;
const GAA_FLAG_SKIP_DNS_SERVER: ULONG = 0x8;

const ERROR_SUCCESS: DWORD = 0;
const ERROR_ACCESS_DENIED: DWORD = 5;
const ERROR_NOT_ENOUGH_MEMORY: DWORD = 8;
const ERROR_INVALID_PARAMETER: DWORD = 87;
const ERROR_BUFFER_OVERFLOW: DWORD = 111;
const ERROR_NO_DATA: DWORD = 232;
const ERROR_ADDRESS_NOT_ASSOCIATED: DWORD = 1228;

/// An adapter takes about 1.6 KiB, and a call that only returns the required size is as slow as a successful one.
const INITIAL_BUFFER_SIZE: ULONG = 32 * 1024;

@c {
    fn GetAdaptersAddresses(
        Family: ULONG,
        Flags: ULONG,
        Reserved: *!?,
        AdapterAddresses: ([*]u64!)?,
        SizePointer: *ULONG!,
    ): ULONG;
}

pub enum NodeErrno: u16 {
    ok = 0,
    eunknown = 1,
    eagain = 11,
    enomem = 12,
    eacces = 13,
    einval = 22,
    enobufs = 105,
}

pub struct Win32Error {
    code: DWORD = 0,

    fn toNodeErrno(): NodeErrno {
        if (_.code == ERROR_SUCCESS) return .ok;
        if (_.code == ERROR_ACCESS_DENIED) return .eacces;
        if (_.code == ERROR_NOT_ENOUGH_MEMORY) return .enomem;
        if (_.code == ERROR_INVALID_PARAMETER) return .einval;
        return .eunknown;
    }
}

/// 8-byte aligned heap buffer for `IP_ADAPTER_ADDRESSES`, freed deterministically via `~init()`.
struct AlignedU64Buf {
    ptr: ([*]u64!)? = null,
    len_val: usize = 0,

    static fn allocZeroed(n_u64: usize): AlignedU64Buf {
        if (n_u64 == 0) return AlignedU64Buf{};
        const slice = unsafe { std.heap.c_allocator.alloc(u64, n_u64) catch @panic("OOM") };
        @memset(slice, 0);
        return AlignedU64Buf{ ptr: slice.ptr, len_val: n_u64 };
    }

    fn asBytes(): []const u8 {
        if (p := _.ptr) {
            const byte_len = _.len_val * @sizeOf(u64);
            const raw: [*]const u8! = unsafe { @ptrCast(p) };
            return unsafe { raw[0..byte_len] };
        }
        return "";
    }

    fn baseAddress(): usize {
        if (p := _.ptr) return unsafe { @intFromPtr(p) };
        return 0;
    }

    ~init() {
        if (p := _.ptr) {
            if (_.len_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.len_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
    }
}

pub struct InterfacesResult {
    interfaces: adapter_addresses.InterfaceList = adapter_addresses.InterfaceList.init(),
    errno: NodeErrno = .ok,

    fn isOk(): bool {
        return _.errno == .ok;
    }
}

pub fn networkInterfaces(): InterfacesResult {
    return queryInterfaces(INITIAL_BUFFER_SIZE);
}

pub fn queryInterfaces(initial_size: ULONG): InterfacesResult {
    let size: ULONG = initial_size;
    while (true) {
        const capacity = size;
        const word_count = (@as(usize, capacity) + @sizeOf(u64) - 1) / @sizeOf(u64);
        const buf = AlignedU64Buf.allocZeroed(word_count);
        const result = unsafe {
            GetAdaptersAddresses(
                AF_UNSPEC,
                GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER,
                null,
                buf.ptr,
                &size,
            )
        };
        if (result == ERROR_SUCCESS) {
            const bytes = buf.asBytes();
            return InterfacesResult{
                interfaces: adapter_addresses.parseInterfaces(bytes, buf.baseAddress()),
                errno: .ok,
            };
        }
        if (result == ERROR_BUFFER_OVERFLOW && size > capacity) {
            continue;
        }
        if (result == ERROR_NO_DATA) {
            return InterfacesResult{
                interfaces: adapter_addresses.InterfaceList.init(),
                errno: .ok,
            };
        }
        if (result == ERROR_ADDRESS_NOT_ASSOCIATED) {
            return InterfacesResult{ errno: .eagain };
        }
        if (result == ERROR_BUFFER_OVERFLOW || result == ERROR_INVALID_PARAMETER) {
            return InterfacesResult{ errno: .enobufs };
        }
        const err = Win32Error{ code: result };
        return InterfacesResult{ errno: err.toNodeErrno() };
    }
}
