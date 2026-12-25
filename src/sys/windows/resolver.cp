// Source: bun-v1.5.0 src/sys/windows/resolver.rs | Eco: decouple
//! Host name resolution with `GetAddrInfoW`.

import addr_info from "../windows_format/addr_info.cp";

pub const EAI_NONAME: i32 = 11001;
pub const EAI_FAMILY: i32 = 10047;
pub const EAI_SERVICE: i32 = 10109;
pub const AF_INET: i32 = 2;
pub const AF_INET6: i32 = 23;
pub const SOCK_STREAM: i32 = 1;

pub const MAX_NAME_LEN: usize = 255;
const NI_MAXSERV: usize = 32;
const WSADATA_SIZE: usize = 408;

/// Input hints matching `ws2_32::addrinfo`.
@c pub struct AddrInfoHints {
    ai_flags: i32 = 0,
    ai_family: i32 = 0,
    ai_socktype: i32 = 0,
    ai_protocol: i32 = 0,
}

@c pub struct ADDRINFOW {
    ai_flags: i32 = 0,
    ai_family: i32 = 0,
    ai_socktype: i32 = 0,
    ai_protocol: i32 = 0,
    ai_addrlen: usize = 0,
    ai_canonname: ([*]u16!)? = null,
    ai_addr: ([*]u8!)? = null,
    ai_next: (*ADDRINFOW!)? = null,
}

comptime {
    if (@sizeOf(usize) == 8) {
        if (@sizeOf(ADDRINFOW) != 48) @compileError("ADDRINFOW size mismatch");
        if (@offsetOf(ADDRINFOW, "ai_addrlen") != 16) @compileError("ADDRINFOW ai_addrlen offset mismatch");
        if (@offsetOf(ADDRINFOW, "ai_addr") != 32) @compileError("ADDRINFOW ai_addr offset mismatch");
        if (@offsetOf(ADDRINFOW, "ai_next") != 40) @compileError("ADDRINFOW ai_next offset mismatch");
    }
}

pub type AddrInfoWPtr = (*ADDRINFOW!)?;

@c {
    fn GetAddrInfoW(
        pNodeName: ([*:0]const u16!)?,
        pServiceName: ([*:0]const u16!)?,
        pHints: (*const ADDRINFOW!)?,
        ppResult: *AddrInfoWPtr!,
    ): i32;
    fn FreeAddrInfoW(pAddrInfo: AddrInfoWPtr);
    fn WSAStartup(wVersionRequired: u16, lpWSAData: *!): i32;
}

let wsa_started: std.atomic.Value(bool) = std.atomic.Value(bool).init(false);

fn ensureWsaStarted() {
    if (wsa_started.load(.acquire)) return;
    let wsa_data: [WSADATA_SIZE]u8 = std.mem.zeroes([WSADATA_SIZE]u8);
    // Request Winsock 2.2.
    * = unsafe { WSAStartup(0x0202, @ptrCast(&wsa_data[0])) };
    wsa_started.store(true, .release);
}

/// Iterator over the `sockaddr_in` and `sockaddr_in6` byte slices in an `AddrInfoList`.
pub struct AddressIter {
    current: AddrInfoWPtr = null,

    fn next(*_): ([]const u8)? {
        while (ai := _.current) {
            _.current = unsafe { ai.ai_next };
            const addr_ptr = unsafe { ai.ai_addr };
            if (addr_ptr == null) continue;
            const raw_len = unsafe { ai.ai_addrlen };
            const len = @min(raw_len, addr_info.SOCKADDR_IN6_LEN);
            const slice = unsafe { addr_ptr.?[0..len] };
            if (ip := addr_info.extractIpSockaddr(slice)) {
                return ip;
            }
        }
        return null;
    }
}

/// Result of `AddrInfoList.lookup`. `status == 0` with `list.head != null` indicates success.
pub struct LookupResult {
    list: AddrInfoList = AddrInfoList{},
    status: i32 = 0,

    fn isOk(): bool {
        return _.status == 0 && _.list.head != null;
    }
}

/// The list that `GetAddrInfoW` returns. Deterministically freed via `~init()`.
pub struct AddrInfoList {
    head: AddrInfoWPtr = null,

    /// `status` is the `EAI_*` error code, or 0 for an empty list when `head == null`.
    static fn lookup(
        host: ([]const u8)?,
        service: ([]const u8)?,
        hints: AddrInfoHints?,
    ): LookupResult {
        let host_buf: [MAX_NAME_LEN + 1]u16 = std.mem.zeroes([MAX_NAME_LEN + 1]u16);
        let host_ptr: ([*:0]const u16!)? = null;
        if (h := host) {
            if (addr_info.encodeName(h, host_buf[0..]) == null) {
                return LookupResult{ status: EAI_NONAME };
            }
            host_ptr = unsafe { @ptrCast(&host_buf[0]) };
        }

        let service_buf: [NI_MAXSERV]u16 = std.mem.zeroes([NI_MAXSERV]u16);
        let service_ptr: ([*:0]const u16!)? = null;
        if (s := service) {
            if (addr_info.encodeName(s, service_buf[0..]) == null) {
                return LookupResult{ status: EAI_NONAME };
            }
            service_ptr = unsafe { @ptrCast(&service_buf[0]) };
        }

        let hints_w = ADDRINFOW{};
        let hints_ptr: (*const ADDRINFOW!)? = null;
        if (hi := hints) {
            hints_w = ADDRINFOW{
                ai_flags: hi.ai_flags,
                ai_family: hi.ai_family,
                ai_socktype: hi.ai_socktype,
                ai_protocol: hi.ai_protocol,
            };
            hints_ptr = unsafe { &hints_w };
        }

        ensureWsaStarted();

        let list: AddrInfoWPtr = null;
        // SAFETY: each argument is null or valid for the call. The names are NUL-terminated.
        const status = unsafe { GetAddrInfoW(host_ptr, service_ptr, hints_ptr, &list) };
        if (status == 0 && list != null) {
            return LookupResult{
                list: AddrInfoList{ head: list },
                status: 0,
            };
        }
        if (list != null) {
            unsafe { FreeAddrInfoW(list); }
        }
        return LookupResult{ status: status };
    }

    /// The bytes of each `sockaddr_in` and `sockaddr_in6`, in list order.
    fn addresses(): AddressIter {
        return AddressIter{ current: _.head };
    }

    ~init() {
        if (_.head != null) {
            // SAFETY: the list is from `GetAddrInfoW`.
            unsafe { FreeAddrInfoW(_.head); }
            _.head = null;
        }
    }
}
