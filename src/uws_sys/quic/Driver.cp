// Source: bun-v1.5.0 src/uws_sys/quic/Driver.rs | Eco: decouple
//! `us_quic_driver_t` and `us_quic_udp_t`, which every lsquic engine in Bun runs on.
//! The HTTP/3 contexts use them from C, `node:quic` from here.

/// Opaque handles (`us_loop_t`, `SSL_CTX`, `us_udp_socket_t`, `us_udp_packet_buffer_t`).
@opaque pub struct Loop {}
@opaque pub struct SslCtx {}
@opaque pub struct UdpSocket {}
@opaque pub struct UdpPacketBuffer {}

/// Mirrors `struct sockaddr_storage` (128 bytes, 8-byte aligned).
@c @align(8) pub struct SockaddrStorage {
    ss_family: u16 = 0,
    __pad: [126]u8 = undefined,
}

/// Error reported when binding a UDP socket fails.
@c pub struct ListenError {
    error_code: c_int = 0,
    dns_error: c_int = 0,
}

/// `enum us_quic_pass_point`.
pub enum PassPoint: c_int {
    BeforePoll = 0,
    /// The loop has dispatched what the poll returned.
    AfterPoll = 1,
    AfterMicrotasks = 2,
}

/// Runs the owner's engines if they have work. Returns the us until they want the next pass, or -1.
/// It may free the driver. The poll's timeout predates `BeforePoll`, so a pass that ran the
/// application's code there returns 0.
pub const Pass = *const fn (*const Driver!, PassPoint) callconv(.c) c_int;

pub const UdpDataCb = *const fn (*UdpSocket!, *UdpPacketBuffer!, c_int) callconv(.c) void;
pub const UdpRecvErrorCb = *const fn (*UdpSocket!, c_int) callconv(.c) void;

/// Result of creating a QUIC UDP socket.
pub union(enum) CreateUdpResult {
    ok: *const Udp!,
    fail: ListenError,
}

@c {
    fn us_quic_driver_create(loop_ptr: *const Loop!, pass: Pass, owner: *!?): *Driver!;
    fn us_quic_driver_close(driver: *const Driver!);
    fn us_quic_driver_free(driver: *Driver!);
    fn us_quic_driver_owner(driver: *const Driver!): *!?;
    fn us_quic_driver_remove_engine(driver: *Driver!, engine: *!?);
    fn us_quic_driver_process(driver: *const Driver!);
    fn us_quic_driver_next_tick_us(driver: *const Driver!): c_int;
    fn us_quic_driver_set_pending(driver: *const Driver!);
    fn us_quic_driver_is_pending(driver: *const Driver!): c_int;
    fn us_quic_driver_set_ssl_ctx(driver: *Driver!, ssl_ctx: *SslCtx!);
    fn us_quic_udp_create(
        driver: *const Driver!,
        host: ([*:0]const u8!)?,
        port: c_int,
        flags: c_int,
        err_out: *c_int!,
        dns_err_out: *c_int!,
        on_data: UdpDataCb,
        on_recv_error: UdpRecvErrorCb,
    ): (*const Udp!)?;
    fn us_quic_udp_owner(udp: *const Udp!): *!?;
    fn us_quic_udp_socket(udp: *const Udp!): (*const UdpSocket!)?;
    fn us_quic_udp_local(udp: *const Udp!): *const SockaddrStorage!;
    fn us_quic_udp_count_sent(udp: *Udp!, packets: *u64!, bytes: *u64!);
    fn us_quic_udp_connect(
        udp: *Udp!,
        engine: *!?,
        peer: *!?,
        ssl_ctx: *SslCtx!,
        conn_ctx: *!?,
        sni: ([*:0]const u8!)?,
        session_resume: ([*]const u8!)?,
        session_resume_len: usize,
    ): *!?;
}

/// Owns a `us_quic_driver_t` handle and releases it deterministically via `us_quic_driver_free`.
pub struct OwnedDriver {
    raw: (*Driver!)?,

    /// `pass` runs before and after each poll of `loop_ptr` and, while the driver is pending,
    /// after a microtask drain and at exit.
    static fn init(loop_ptr: *const Loop!, pass: Pass, owner: *!?): OwnedDriver {
        const handle = unsafe { us_quic_driver_create(loop_ptr, pass, owner) };
        return OwnedDriver{ raw: handle };
    }

    ~init() {
        if (ptr := _.raw) {
            unsafe { us_quic_driver_free(ptr); }
            _.raw = null;
        }
    }

    /// Borrows the underlying driver pointer.
    fn asRef(): (*const Driver!)? {
        if (ptr := _.raw) return ptr;
        return null;
    }

    /// Borrows the underlying mutable driver pointer.
    fn asMut(*_): (*Driver!)? {
        return _.raw;
    }

    /// Transfers ownership of the raw driver pointer out of this RAII wrapper.
    fn intoRaw(*_): (*Driver!)? {
        const ptr = _.raw;
        _.raw = null;
        return ptr;
    }
}

/// Owns lsquic engines and their UDP sockets, sends their packets and runs them from the loop.
@opaque pub struct Driver {
    /// Closes the UDP sockets and destroys the engines. `pass` keeps running.
    /// Safety: no engine is on the stack, and no engine or `Udp` of this driver is used afterwards.
    static fn close(driver: *const Driver!) {
        unsafe { us_quic_driver_close(driver); }
    }

    static fn owner(driver: *const Driver!): *!? {
        return unsafe { us_quic_driver_owner(driver) };
    }

    /// Destroys `engine`, one of this driver's. No engine may be on the stack.
    static fn removeEngine(driver: *Driver!, engine: *!?) {
        unsafe { us_quic_driver_remove_engine(driver, engine); }
    }

    /// `lsquic_engine_process_conns` on every engine. Does nothing while an engine is on the stack.
    static fn process(driver: *const Driver!) {
        unsafe { us_quic_driver_process(driver); }
    }

    /// The us until an engine wants the next `process`, or -1.
    static fn nextTickUs(driver: *const Driver!): c_int {
        return unsafe { us_quic_driver_next_tick_us(driver) };
    }

    /// The owner queued work in an engine. `process` clears it.
    static fn setPending(driver: *const Driver!) {
        unsafe { us_quic_driver_set_pending(driver); }
    }

    static fn isPending(driver: *const Driver!): bool {
        return unsafe { us_quic_driver_is_pending(driver) } != 0;
    }

    /// What a server engine starts a handshake with, before SNI. `ssl_ctx` must outlive the engines.
    static fn setSslCtx(driver: *Driver!, ssl_ctx: *SslCtx!) {
        unsafe { us_quic_driver_set_ssl_ctx(driver, ssl_ctx); }
    }

    /// Binds a UDP socket to the NUL-terminated `host`. Its user data is the returned `Udp`.
    /// Safety: a callback does not use the `Udp` after the driver is closed or dropped.
    static fn createUdp(
        driver: *const Driver!,
        host: ([*:0]const u8!)?,
        port: u16,
        flags: c_int,
        on_data: UdpDataCb,
        on_recv_error: UdpRecvErrorCb,
    ): CreateUdpResult {
        let failure = ListenError{};
        const udp_opt = unsafe {
            us_quic_udp_create(driver, host, @as(c_int, port), flags, &failure.error_code, &failure.dns_error, on_data, on_recv_error)
        };
        if (udp := udp_opt) return .{ .ok = udp };
        return .{ .fail = failure };
    }
}

/// A driver's UDP socket. Valid until `Driver.close`.
@opaque pub struct Udp {
    /// The `owner` of this socket's driver.
    static fn owner(udp: *const Udp!): *!? {
        return unsafe { us_quic_udp_owner(udp) };
    }

    /// `null` once the fd has closed.
    static fn socket(udp: *const Udp!): (*const UdpSocket!)? {
        return unsafe { us_quic_udp_socket(udp) };
    }

    /// The bound `sockaddr`, which is the `sa_local` of every `lsquic_engine_packet_in` call.
    static fn local(udp: *const Udp!): SockaddrStorage {
        return unsafe { us_quic_udp_local(udp).* };
    }

    /// Adds every datagram this socket sends to the two counters, which must stay valid until `Driver.close`.
    static fn countSent(udp: *Udp!, packets: *u64!, bytes: *u64!) {
        unsafe { us_quic_udp_count_sent(udp, packets, bytes); }
    }

    /// `lsquic_engine_connect` on `engine`, one of the driver's, from this socket.
    /// Returns the `lsquic_conn_t`, or null. `sni` is null or NUL-terminated.
    static fn connect(
        udp: *Udp!,
        engine: *!?,
        peer: *!?,
        ssl_ctx: *SslCtx!,
        conn_ctx: *!?,
        sni: ([*:0]const u8!)?,
        session_resume: []const u8,
    ): *!? {
        const resume_ptr: ([*]const u8!)? = if (session_resume.len == 0) null else session_resume.ptr;
        return unsafe { us_quic_udp_connect(udp, engine, peer, ssl_ctx, conn_ctx, sni, resume_ptr, session_resume.len) };
    }
}
