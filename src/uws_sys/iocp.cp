// Source: bun-v1.5.0 src/uws_sys/iocp.rs | Eco: decouple
//! The Windows counterpart of `packages/bun-usockets/src/eventing/epoll_kqueue.c`.

pub type SocketDescriptor = usize;
pub type LoopCb = *const fn (*Loop!) callconv(.c) void;
pub type OptLoopCb = LoopCb?;
pub type IocpDispatchCb = *const fn (*!?, u32) callconv(.c) void;

pub const NOW_NS_UNKNOWN: u64 = std.math.maxInt(u64);
pub const LIBUS_SOCKET_READABLE: c_int = 1;
pub const LIBUS_SOCKET_WRITABLE: c_int = 2;
pub const LIBUS_SOCKET_READ_TO_END: c_int = 4;

const POLL_TYPE_SOCKET: u8 = 0;
const POLL_TYPE_SOCKET_SHUT_DOWN: u8 = 1;
const POLL_TYPE_SEMI_SOCKET: u8 = 2;
const POLL_TYPE_POLLING_OUT: u8 = 8;
const POLL_TYPE_POLLING_IN: u8 = 16;
const POLL_TYPE_KIND_MASK: u8 = 0b111;

/// Readiness bitflags mirroring `bun_iocp::Readiness`.
pub struct Readiness {
    bits: u32 = 0,

    static const RECEIVE: Readiness = Readiness{ bits: 1 << 0 };
    static const ACCEPT: Readiness = Readiness{ bits: 1 << 1 };
    static const SEND: Readiness = Readiness{ bits: 1 << 2 };
    static const CONNECT_FAIL: Readiness = Readiness{ bits: 1 << 3 };
    static const DISCONNECT: Readiness = Readiness{ bits: 1 << 4 };
    static const ABORT: Readiness = Readiness{ bits: 1 << 5 };
    static const POLL_FAILED: Readiness = Readiness{ bits: 1 << 6 };

    static fn empty(): Readiness { return Readiness{ bits: 0 }; }
    fn intersects(other: Readiness): bool { return (_.bits & other.bits) != 0; }
    fn contains(other: Readiness): bool { return (_.bits & other.bits) == other.bits; }
    fn insert(*_, other: Readiness) { _.bits |= other.bits; }
}

/// Result of translating IOCP readiness into libusockets `(error, eof, events)`.
pub struct TranslatedReadiness {
    err_flag: c_int,
    eof_flag: c_int,
    events: c_int,
}

/// Owned IOCP socket registration handle (`bun_iocp::SocketRegistration`) with deterministic RAII.
@c pub struct SocketRegistration {
    raw: *!? = null,

    ~init() {
        if (p := _.raw) {
            unsafe { bun_iocp_registration_drop(p); }
            _.raw = null;
        }
    }

    fn setInterest(interest: Readiness) {
        if (p := _.raw) unsafe { bun_iocp_registration_set_interest(p, interest.bits); }
    }

    fn setUserData(user_data: *!) {
        if (p := _.raw) unsafe { bun_iocp_registration_set_user_data(p, user_data); }
    }

    fn setShared() {
        if (p := _.raw) unsafe { bun_iocp_registration_set_shared(p); }
    }

    fn takeRaw(*_): *!? {
        const p = _.raw;
        _.raw = null;
        return p;
    }
}

/// Owned IOCP waker handle (`bun_iocp::Waker`) with deterministic RAII.
pub struct Waker {
    raw: *!? = null,

    ~init() {
        if (p := _.raw) {
            unsafe { bun_iocp_waker_drop(p); }
            _.raw = null;
        }
    }

    fn wake() {
        if (p := _.raw) unsafe { bun_iocp_waker_wake(p); }
    }
}

/// Owned IOCP completion port (`bun_iocp::Port`) with deterministic RAII.
pub struct Port {
    raw: *!? = null,

    static fn create(): Port? {
        const p = unsafe { bun_iocp_port_create() };
        if (p == null) return null;
        return Port{ raw: p };
    }

    ~init() {
        if (p := _.raw) {
            unsafe { bun_iocp_port_drop(p); }
            _.raw = null;
        }
    }

    fn shutdown() {
        if (p := _.raw) unsafe { bun_iocp_port_shutdown(p); }
    }

    fn hasAbandonedRequests(): bool {
        if (p := _.raw) return unsafe { bun_iocp_port_has_abandoned(p) } != 0;
        return false;
    }

    fn prepare(): c_int {
        if (p := _.raw) return unsafe { bun_iocp_port_prepare(p) };
        return 0;
    }

    fn wait(has_timeout: bool, timeout_ns: u64, has_start: bool, start_ns: u64): usize {
        if (p := _.raw) {
            return unsafe { bun_iocp_port_wait(p, if (has_timeout) 1 else 0, timeout_ns, if (has_start) 1 else 0, start_ns) };
        }
        return 0;
    }

    fn createWaker(): *!? {
        if (p := _.raw) return unsafe { bun_iocp_port_waker(p) };
        return null;
    }
}

/// `us_poll_t` (32-byte C ABI layout, 16-byte aligned).
@c @align(16) pub struct Poll {
    registration: SocketRegistration = SocketRegistration{},
    fd: SocketDescriptor = 0,
    poll_type: u8 = 0,
    /// Cleared by `setType`.
    is_eof_reported: bool = false,
    _pad: [14]u8 = undefined,

    ~init() {
        _.registration.~init();
    }

    fn kind(): u8 { return _.poll_type & POLL_TYPE_KIND_MASK; }

    fn events(): c_int {
        let ev: c_int = 0;
        if ((_.poll_type & POLL_TYPE_POLLING_IN) != 0) ev |= LIBUS_SOCKET_READABLE;
        if ((_.poll_type & POLL_TYPE_POLLING_OUT) != 0) ev |= LIBUS_SOCKET_WRITABLE;
        return ev;
    }

    fn setType(*_, kind_val: u8, ev: c_int) {
        const polling_in: u8 = if ((ev & LIBUS_SOCKET_READABLE) != 0) POLL_TYPE_POLLING_IN else 0;
        const polling_out: u8 = if ((ev & LIBUS_SOCKET_WRITABLE) != 0) POLL_TYPE_POLLING_OUT else 0;
        _.poll_type = kind_val | polling_in | polling_out;
        _.is_eof_reported = false;
        _.updateInterest();
    }

    /// `us_internal_dispatch_ready_poll` closes these on error.
    fn isConnectedStream(): bool {
        const k = _.kind();
        return k == POLL_TYPE_SOCKET || k == POLL_TYPE_SOCKET_SHUT_DOWN;
    }

    fn updateInterest(*_) {
        let interest = Readiness.empty();
        const ev = _.events();
        if ((ev & LIBUS_SOCKET_READABLE) != 0) {
            interest.insert(Readiness.RECEIVE);
            interest.insert(Readiness.ACCEPT);
            interest.insert(Readiness.DISCONNECT);
        }
        if ((ev & LIBUS_SOCKET_WRITABLE) != 0) {
            interest.insert(Readiness.SEND);
            interest.insert(Readiness.CONNECT_FAIL);
        }
        if (ev != 0 || _.kind() == POLL_TYPE_SOCKET) interest.insert(Readiness.ABORT);
        if (_.kind() == POLL_TYPE_SOCKET_SHUT_DOWN && !_.is_eof_reported) {
            interest.insert(Readiness.DISCONNECT);
        }
        _.registration.setInterest(interest);
    }

    /// Returns the `error`, `eof` and `events` arguments of `us_internal_dispatch_ready_poll`.
    fn translateReadiness(*_, ready: Readiness): TranslatedReadiness {
        const is_stream = _.isConnectedStream() || _.kind() == POLL_TYPE_SEMI_SOCKET;
        const fail_bits = Readiness{ bits: Readiness.POLL_FAILED.bits | Readiness.CONNECT_FAIL.bits };
        const has_error = ready.intersects(fail_bits) || (ready.contains(Readiness.ABORT) && is_stream);
        // AFD can report DISCONNECT while data is in flight, so other sockets detect EOF through `recv`.
        const is_eof = ready.contains(Readiness.DISCONNECT) && _.kind() == POLL_TYPE_SOCKET_SHUT_DOWN;
        if (is_eof && !_.is_eof_reported) {
            _.is_eof_reported = true;
            _.updateInterest();
        }
        let ev: c_int = 0;
        const read_bits = Readiness{
            bits: Readiness.RECEIVE.bits | Readiness.ACCEPT.bits | Readiness.DISCONNECT.bits | Readiness.ABORT.bits,
        };
        if (ready.intersects(read_bits)) ev |= LIBUS_SOCKET_READABLE;
        const write_bits = Readiness{ bits: Readiness.SEND.bits | Readiness.CONNECT_FAIL.bits };
        if (ready.intersects(write_bits)) ev |= LIBUS_SOCKET_WRITABLE;
        ev &= _.events();
        if (ready.contains(Readiness.DISCONNECT) && _.isConnectedStream()) ev |= LIBUS_SOCKET_READ_TO_END;
        return TranslatedReadiness{ err_flag: if (has_error) 1 else 0, eof_flag: if (is_eof) 1 else 0, events: ev };
    }
}

/// `struct timespec`
@c pub struct CTimespec { sec: i64, nsec: c_long }

/// Minimal IOCP loop layout matching libusockets Windows loop fields.
@c pub struct Loop {
    port_ptr: (*Port!)? = null,
    num_polls: c_int = 0,
    num_ready_polls: c_int = 0,

    fn port(): *Port! { return _.port_ptr ?? @panic("iocp loop port is null"); }
    fn pollCount(): c_int { return _.num_polls; }
}

@c {
    fn malloc(size: usize): *!?;
    fn free(ptr: *!?);
    fn us_internal_loop_data_init(loop_ptr: *Loop!, pre_cb: OptLoopCb, post_cb: OptLoopCb): c_int;
    fn us_internal_loop_data_free(loop_ptr: *Loop!);
    fn us_internal_dispatch_ready_poll(p: *!?, err_flag: c_int, eof_flag: c_int, events: c_int);
    fn _set_errno(value: c_int): c_int;
    fn bun_iocp_set_last_error(code: u32);
    fn bun_iocp_winsock_ensure();
    fn bun_iocp_monotonic_ns(): u64;
    fn bun_iocp_port_create(): *!?;
    fn bun_iocp_port_drop(port: *!?);
    fn bun_iocp_port_shutdown(port: *!?);
    fn bun_iocp_port_has_abandoned(port: *!?): c_int;
    fn bun_iocp_port_prepare(port: *!?): c_int;
    fn bun_iocp_port_wait(port: *!?, has_timeout: c_int, timeout_ns: u64, has_start: c_int, start_ns: u64): usize;
    fn bun_iocp_port_dispatch(port: *!?, cb: IocpDispatchCb);
    fn bun_iocp_port_waker(port: *!?): *!?;
    fn bun_iocp_waker_drop(waker: *!?);
    fn bun_iocp_waker_wake(waker: *!?);
    fn bun_iocp_register_socket(port: *!?, fd: SocketDescriptor, user_data: *!, out_err: *u32!): *!?;
    fn bun_iocp_registration_drop(reg: *!?);
    fn bun_iocp_registration_set_interest(reg: *!?, bits: u32);
    fn bun_iocp_registration_set_user_data(reg: *!?, user_data: *!);
    fn bun_iocp_registration_set_shared(reg: *!?);
}

fn allocateExt(comptime T: type, ext_size: c_uint): *T! {
    const block = unsafe { malloc(@sizeOf(T) + @as(usize, ext_size)) } ?? @panic("OOM");
    return unsafe { @ptrCast(@alignCast(block)) };
}

fn iocpDispatchEvent(user_data: *!?, ready_bits: u32) callconv(.c) {
    if (ud := user_data) {
        let poll: *Poll! = unsafe { @ptrCast(@alignCast(ud)) };
        const res = unsafe { poll.translateReadiness(Readiness{ bits: ready_bits }) };
        unsafe { us_internal_dispatch_ready_poll(ud, res.err_flag, res.eof_flag, res.events); }
    }
}

@callconv(.c)
pub fn us_create_loop(pre_cb: OptLoopCb, post_cb: OptLoopCb, ext_size: c_uint): (*Loop!)? {
    const port_val = Port.create() ?? return null;
    const port_raw = unsafe { malloc(@sizeOf(Port)) } ?? @panic("OOM");
    let port_box: *Port! = unsafe { @ptrCast(@alignCast(port_raw)) };
    unsafe { port_box.* = move port_val; }
    let loop_ptr = allocateExt(Loop, ext_size);
    const total = @sizeOf(Loop) + @as(usize, ext_size);
    unsafe {
        const bytes: [*]u8! = @ptrCast(loop_ptr);
        @memset(bytes[0..total], 0);
        loop_ptr.port_ptr = port_box;
        * = us_internal_loop_data_init(loop_ptr, pre_cb, post_cb);
    }
    return loop_ptr;
}

@callconv(.c)
pub fn us_loop_free(loop_ptr: *Loop!) {
    let lp = loop_ptr;
    unsafe {
        lp.port().shutdown();
        us_internal_loop_data_free(lp);
        if (port_box := lp.port_ptr) {
            let mut_port = port_box;
            mut_port.~init();
            free(@ptrCast(mut_port));
            lp.port_ptr = null;
        }
        free(@ptrCast(lp));
    }
}

@callconv(.c)
pub fn us_internal_monotonic_ns(): u64 {
    return unsafe { bun_iocp_monotonic_ns() };
}

@callconv(.c)
pub fn us_internal_loop_has_polls(loop_ptr: *const Loop!): c_int {
    const active = unsafe { loop_ptr.pollCount() != 0 || loop_ptr.port().hasAbandonedRequests() };
    return if (active) 1 else 0;
}

@callconv(.c)
pub fn us_internal_loop_prepare_wait(loop_ptr: *const Loop!): c_int {
    return unsafe { loop_ptr.port().prepare() };
}

@callconv(.c)
pub fn us_internal_loop_wait(loop_ptr: *Loop!, timeout: (*const CTimespec!)?, now_ns: u64, _will_idle: c_int) {
    * = _will_idle;
    let has_timeout = false;
    let timeout_ns: u64 = 0;
    if (ts := timeout) {
        has_timeout = true;
        const sec = unsafe { ts.sec };
        const nsec: i64 = @intCast(unsafe { ts.nsec });
        if (sec >= 0) {
            timeout_ns = @as(u64, @intCast(sec)) * 1_000_000_000 + @as(u64, @intCast(nsec));
        }
    }
    const ready_count = unsafe { loop_ptr.port().wait(has_timeout, timeout_ns, now_ns != NOW_NS_UNKNOWN, now_ns) };
    let lp = loop_ptr;
    unsafe { lp.num_ready_polls = @intCast(ready_count); }
}

@callconv(.c)
pub fn us_internal_loop_dispatch(loop_ptr: *const Loop!) {
    unsafe {
        if (raw := loop_ptr.port().raw) bun_iocp_port_dispatch(raw, iocpDispatchEvent);
    }
}

@callconv(.c)
pub fn us_internal_create_async(loop_ptr: *const Loop!): *Waker! {
    const waker_raw = unsafe { malloc(@sizeOf(Waker)) } ?? @panic("OOM");
    let waker_box: *Waker! = unsafe { @ptrCast(@alignCast(waker_raw)) };
    const handle = unsafe { loop_ptr.port().createWaker() };
    unsafe { waker_box.* = Waker{ raw: handle }; }
    return waker_box;
}

@callconv(.c)
pub fn us_internal_async_close(a: (*Waker!)?) {
    if (p := a) {
        let mut_p = p;
        unsafe { mut_p.~init(); free(@ptrCast(mut_p)); }
    }
}

@callconv(.c)
pub fn us_internal_async_wakeup(a: *const Waker!) {
    unsafe { a.wake(); }
}

@callconv(.c)
pub fn us_create_poll(loop_ptr: *Loop!, ext_size: c_uint): *Poll! {
    let lp = loop_ptr;
    unsafe { lp.num_polls += 1; }
    let p = allocateExt(Poll, ext_size);
    unsafe { p.* = Poll{}; }
    return p;
}

@callconv(.c)
pub fn us_poll_free(p: *Poll!, loop_ptr: *Loop!) {
    let lp = loop_ptr;
    let mut_p = p;
    unsafe {
        lp.num_polls -= 1;
        mut_p.~init();
        free(@ptrCast(mut_p));
    }
}

@callconv(.c)
pub fn us_poll_resize(p: *Poll!, loop_ptr: *Loop!, old_ext_size: c_uint, ext_size: c_uint): *Poll! {
    if (ext_size <= old_ext_size) return p;
    let lp = loop_ptr;
    let old_p = p;
    // `us_poll_free` decrements the count when the old poll is freed.
    unsafe { lp.num_polls += 1; }
    let new_p = allocateExt(Poll, ext_size);
    const old_size = @sizeOf(Poll) + @as(usize, old_ext_size);
    const new_size = @sizeOf(Poll) + @as(usize, ext_size);
    // Safety: the registration is moved out of `p` before the copy, so it has a single owner.
    unsafe {
        const reg_raw = old_p.registration.takeRaw();
        const dst: [*]u8! = @ptrCast(new_p);
        const src: [*]const u8! = @ptrCast(old_p);
        @memcpy(dst[0..old_size], src[0..old_size]);
        @memset(dst[old_size..new_size], 0);
        new_p.registration = SocketRegistration{ raw: reg_raw };
        if (reg_raw != null) new_p.registration.setUserData(@ptrCast(new_p));
    }
    return new_p;
}

@callconv(.c)
pub fn us_poll_init(p: *Poll!, fd: SocketDescriptor, poll_type: c_int) {
    let mut_p = p;
    unsafe { mut_p.fd = fd; mut_p.poll_type = @intCast(poll_type); }
}

@callconv(.c)
pub fn us_poll_events(p: *const Poll!): c_int { return unsafe { p.events() }; }

@callconv(.c)
pub fn us_poll_fd(p: *const Poll!): SocketDescriptor { return unsafe { p.fd }; }

@callconv(.c)
pub fn us_internal_poll_type(p: *const Poll!): c_int { return @as(c_int, unsafe { p.kind() }); }

@callconv(.c)
pub fn us_internal_poll_set_type(p: *Poll!, kind_val: c_int) {
    let mut_p = p;
    unsafe { mut_p.setType(@intCast(kind_val), mut_p.events()); }
}

@callconv(.c)
pub fn us_poll_start_rc(p: *Poll!, loop_ptr: *const Loop!, events: c_int): c_int {
    let mut_p = p;
    let err_code: u32 = 0;
    const reg_raw = unsafe {
        bun_iocp_register_socket(loop_ptr.port().raw, mut_p.fd, @ptrCast(mut_p), &err_code)
    };
    if (reg_raw != null) {
        unsafe {
            mut_p.registration.~init();
            mut_p.registration = SocketRegistration{ raw: reg_raw };
            mut_p.setType(mut_p.kind(), events);
        }
        return 0;
    }
    // Some callers read `errno`, others `WSAGetLastError()`.
    unsafe { * = _set_errno(@intCast(err_code)); bun_iocp_set_last_error(err_code); }
    return -1;
}

@callconv(.c)
pub fn us_internal_poll_set_shared(p: *const Poll!) {
    unsafe { p.registration.setShared(); }
}

@callconv(.c)
pub fn us_poll_change(p: *Poll!, _loop: *const Loop!, events: c_int): c_int {
    * = _loop;
    let mut_p = p;
    unsafe { if (mut_p.events() != events) mut_p.setType(mut_p.kind(), events); }
    return 0;
}

@callconv(.c)
pub fn us_poll_stop(p: *Poll!, _loop: *const Loop!) {
    * = _loop;
    let mut_p = p;
    unsafe { mut_p.registration.~init(); }
}

@callconv(.c)
pub fn bsd_winsock_ensure() {
    unsafe { bun_iocp_winsock_ensure(); }
}
