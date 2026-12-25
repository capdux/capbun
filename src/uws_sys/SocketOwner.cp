// Source: bun-v1.5.0 src/uws_sys/SocketOwner.rs | Eco: decouple
//! Where a socket is stored, and the ref-counted object that its events go to.

import { SocketKind } from "./SocketKind.cp";

pub const EXT_SIZE: c_int = @sizeOf(*!?);

/// Opaque libusockets handles and TLS structures.
@opaque pub struct UsSocket {}
@opaque pub struct ConnectingSocket {}
@opaque pub struct SocketGroup {}
@opaque pub struct SslCtx {}
@opaque pub struct VTable {}

/// Close reason code matching `CloseCode`, and TLS role for adoption.
pub enum CloseCode: c_int { Normal = 0, Failure = 1 }
pub enum TlsRole: u8 { Client = 0, Server = 1 }

/// Mirrors `us_bun_verify_error_t`.
@c pub struct VerifyError {
    error_no: c_int = 0,
    code: ([*:0]const u8!)? = null,
    reason: ([*:0]const u8!)? = null,
}

@c {
    fn us_socket_set_kind(s: *UsSocket!, kind: u8);
    fn us_socket_kind(s: *const UsSocket!): u8;
    fn us_socket_ext(ssl: c_int, s: *UsSocket!): *!?;
    fn us_socket_close(ssl: c_int, s: *UsSocket!, code: c_int, reason: *!?): (*UsSocket!)?;
    fn us_socket_adopt(s: *UsSocket!, group: *SocketGroup!, kind: u8, ext_size: c_int, connecting_ext_size: c_int): (*UsSocket!)?;
    fn us_socket_adopt_tls(
        s: *UsSocket!, group: *SocketGroup!, kind: u8, ssl_ctx: *const SslCtx!, sni: ([*:0]const u8!)?,
        is_client: c_int, request_cert: c_int, reject_unauthorized: c_int, ext_size: c_int, connecting_ext_size: c_int,
    ): (*UsSocket!)?;
}

/// Typed socket handle parameterized by TLS flag `SSL`.
pub fn SocketHandle(comptime SSL: bool): type {
    return struct {
        raw: (*UsSocket!)? = null,

        static fn empty(): SocketHandle(SSL) {
            return SocketHandle(SSL){ raw: null };
        }

        static fn fromSocket(s: *UsSocket!): SocketHandle(SSL) {
            return SocketHandle(SSL){ raw: s };
        }

        static fn fromConnecting(cs: *ConnectingSocket!): SocketHandle(SSL) {
            return SocketHandle(SSL){ raw: unsafe { @ptrCast(cs) } };
        }

        fn get(): (*UsSocket!)? {
            return _.raw;
        }

        fn extRaw(): *!? {
            const s = _.raw ?? return null;
            return unsafe { us_socket_ext(if (SSL) 1 else 0, s) };
        }

        fn close(code: CloseCode) {
            if (s := _.raw) {
                unsafe { * = us_socket_close(if (SSL) 1 else 0, s, @intFromEnum(code), null); }
            }
        }
    };
}

/// Type-erased socket handle that may represent either plain or TLS.
pub struct AnySocket {
    raw: (*UsSocket!)? = null,
    is_ssl: bool = false,

    static fn empty(): AnySocket {
        return AnySocket{};
    }

    static fn fromHandle(comptime SSL: bool, h: SocketHandle(SSL)): AnySocket {
        return AnySocket{ raw: h.raw, is_ssl: SSL };
    }

    fn tryInto(comptime SSL: bool): SocketHandle(SSL)? {
        if (_.raw == null) return SocketHandle(SSL).empty();
        if (_.is_ssl != SSL) return null;
        return SocketHandle(SSL){ raw: _.raw };
    }
}

/// Lends the socket that it stores for no longer than it is borrowed.
pub struct HandleCell<H> {
    inner: H,

    static fn init(val: H): HandleCell<H> {
        return HandleCell<H>{ inner: val };
    }

    static fn empty(): HandleCell<H> {
        return HandleCell<H>{ inner: H.empty() };
    }

    fn set(*_, other: HandleCell<H>) {
        _.inner = other.inner;
    }

    fn detach(*_) {
        _.inner = H.empty();
    }

    fn get(): H {
        return _.inner;
    }
}

pub type PlainHandle = SocketHandle(false);
pub type TlsHandle = SocketHandle(true);
pub type PlainCell = HandleCell<PlainHandle>;
pub type TlsCell = HandleCell<TlsHandle>;
pub type AnySocketCell = HandleCell<AnySocket>;

/// Whether the ext of such a socket can change its type, which no reference to it may outlast.
pub fn canBeAdopted(kind: SocketKind): bool {
    return switch (kind) {
        .bun_socket_tcp,
        .bun_socket_tls,
        .postgres,
        .mysql,
        .ws_client_upgrade,
        .ws_client_upgrade_tls => true,
        else => false,
    };
}

/// Intrusive ref-counted pointer to an owner `O` (requiring `O.ref(*_)` and `O.deref(*_)`).
pub struct OwnerRefPtr<O> {
    raw: (*O!)? = null,

    static fn fromOwned(ptr: *O!): OwnerRefPtr<O> {
        return OwnerRefPtr<O>{ raw: ptr };
    }

    ~init() {
        if (p := _.raw) {
            unsafe { p.deref(); }
            _.raw = null;
        }
    }

    fn isNull(): bool {
        return _.raw == null;
    }

    fn get(): (*O!)? {
        return _.raw;
    }

    fn clone(): OwnerRefPtr<O> {
        if (p := _.raw) {
            unsafe { p.ref(); }
            return OwnerRefPtr<O>{ raw: p };
        }
        return OwnerRefPtr<O>{ raw: null };
    }

    fn intoRaw(*_): (*O!)? {
        const p = _.raw;
        _.raw = null;
        return p;
    }
}

/// The ref that a socket holds on its owner, which is detached from the socket when given up.
pub fn SocketOwnerRef(comptime O: type, comptime SSL: bool): type {
    return struct {
        owner: OwnerRefPtr<O>,

        static fn init(move owner_ref: OwnerRefPtr<O>): SocketOwnerRef(O, SSL) {
            return SocketOwnerRef(O, SSL){ owner: move owner_ref };
        }

        static fn empty(): SocketOwnerRef(O, SSL) {
            return SocketOwnerRef(O, SSL){ owner: OwnerRefPtr<O>{} };
        }

        ~init() {
            if (p := _.owner.get()) {
                unsafe { p.socket().detach(); }
            }
            _.owner.~init();
        }

        fn set(*_, move new_owner: OwnerRefPtr<O>) {
            if (old := _.owner.get()) {
                unsafe { old.socket().detach(); }
            }
            _.owner.~init();
            _.owner = move new_owner;
        }

        fn isNone(): bool {
            return _.owner.isNull();
        }

        fn cloned(): OwnerRefPtr<O> {
            return _.owner.clone();
        }

        fn take(*_): OwnerRefPtr<O> {
            const raw = _.owner.intoRaw();
            if (p := raw) {
                unsafe { p.socket().detach(); }
                return OwnerRefPtr<O>.fromOwned(p);
            }
            return OwnerRefPtr<O>{};
        }

        /// Lends the ref without bumping the refcount.
        /// Safety: caller must not close the socket or take the ref before its last use.
        fn borrowRaw(): (*O!)? {
            return _.owner.get();
        }
    };
}

/// Pairs a socket handle with its borrowed `SocketOwnerRef` stored in the socket's ext.
pub fn SocketWithOwner(comptime O: type, comptime SSL: bool): type {
    return struct {
        owner_ref: *SocketOwnerRef(O, SSL)!,
        sock: SocketHandle(SSL),

        static fn init(owner_ref: *SocketOwnerRef(O, SSL)!, sock: SocketHandle(SSL)): SocketWithOwner(O, SSL) {
            return SocketWithOwner(O, SSL){ owner_ref: owner_ref, sock: sock };
        }

        /// Resolves the live `SocketWithOwner` attached to `owner_ptr`, returning `null` if detached or adopted.
        static fn of(owner_ptr: *const O!): SocketWithOwner(O, SSL)? {
            const h = unsafe { owner_ptr.socket().get() };
            const sock: SocketHandle(SSL) = if (@TypeOf(h) == AnySocket)
                (h.tryInto(SSL) ?? return null)
            else
                h;
            if (s := sock.get()) {
                const actual_kind = unsafe { us_socket_kind(s) };
                if (actual_kind != @intFromEnum(O.KIND)) return null;
            }
            const raw_ext = sock.extRaw() ?? return null;
            const ext_ref: *SocketOwnerRef(O, SSL)! = unsafe { @ptrCast(@alignCast(raw_ext)) };
            return SocketWithOwner(O, SSL){ owner_ref: ext_ref, sock: sock };
        }

        fn socket(): SocketHandle(SSL) { return _.sock; }
        fn owner(): *SocketOwnerRef(O, SSL)! { return _.owner_ref; }

        /// Stores the socket handle inside its owner's cell.
        fn attach() {
            const owner_ptr = unsafe { _.owner_ref.borrowRaw() } ?? return;
            const cur = unsafe { owner_ptr.socket().get() };
            if (@TypeOf(cur) == AnySocket) {
                unsafe { owner_ptr.socket().set(AnySocketCell.init(AnySocket.fromHandle(SSL, _.sock))); }
            } else if (comptime SSL) {
                unsafe { owner_ptr.socket().set(TlsCell.init(_.sock)); }
            } else {
                unsafe { owner_ptr.socket().set(PlainCell.init(_.sock)); }
            }
        }
    };
}

/// Closes a socket owned by `owner` without firing `on_close`, returning the detached ref.
pub fn closeWithoutEvent(comptime O: type, comptime SSL: bool, owner: *const O!): OwnerRefPtr<O> {
    const sw = SocketWithOwner(O, SSL).of(owner) ?? return OwnerRefPtr<O>{};
    let taken = unsafe { sw.owner().take() };
    sw.socket().close(.Failure);
    return move taken;
}

/// The one way to give an owner to a socket whose ext holds no ref.
pub struct UnownedSocket {
    raw: *UsSocket!,

    /// `null` leaves a socket that is still connecting as it is.
    static fn takeFrom(comptime O: type, comptime SSL: bool, owner: *const O!): UnownedTakeResult<O>? {
        comptime {
            if (O.KIND != .ws_client_upgrade && O.KIND != .ws_client_upgrade_tls) {
                @compileError("UnownedSocket.takeFrom only supports WsClientUpgrade / WsClientUpgradeTls");
            }
        }
        const sw = SocketWithOwner(O, SSL).of(owner) ?? return null;
        const raw_sock = sw.socket().get() ?? return null;
        let taken = unsafe { sw.owner().take() };
        if (taken.isNull()) return null;
        return UnownedTakeResult<O>{
            unowned: UnownedSocket{ raw: raw_sock },
            owner: move taken,
        };
    }

    fn socket(): *UsSocket! {
        return _.raw;
    }

    /// Writes `owner` into the socket's ext and attaches the socket to its owner.
    /// Safety: the socket is open and of kind `O.KIND`.
    fn setOwner(comptime O: type, comptime SSL: bool, move owner_ref: OwnerRefPtr<O>) {
        const ext_raw = unsafe { us_socket_ext(if (SSL) 1 else 0, _.raw) } ?? @panic("socket ext is null");
        const ext_ptr: *SocketOwnerRef(O, SSL)! = unsafe { @ptrCast(@alignCast(ext_raw)) };
        unsafe { ext_ptr.* = SocketOwnerRef(O, SSL).init(move owner_ref); }
        const sw = SocketWithOwner(O, SSL).init(ext_ptr, SocketHandle(SSL).fromSocket(_.raw));
        sw.attach();
    }
}

/// Return value for `UnownedSocket.takeFrom`.
pub struct UnownedTakeResult<O> {
    unowned: UnownedSocket,
    owner: OwnerRefPtr<O>,
}

/// Sets the kind and owner on a freshly accepted listen socket.
/// Safety: `s` has just been accepted and its ext holds nothing yet.
pub fn setAcceptedSocketOwner(
    comptime O: type,
    comptime SSL: bool,
    s: *UsSocket!,
    move owner_ref: OwnerRefPtr<O>,
) {
    unsafe { us_socket_set_kind(s, @intFromEnum(O.KIND)); }
    const unowned = UnownedSocket{ raw: s };
    unowned.setOwner(O, SSL, move owner_ref);
}

/// Adopts an unowned socket into `group` with kind `O.KIND` and attaches `owner_ref`.
/// Returns `false` if the socket is closed or shut down.
pub fn adoptSocket(
    comptime O: type,
    comptime SSL: bool,
    group: *SocketGroup!,
    s: UnownedSocket,
    move owner_ref: OwnerRefPtr<O>,
): bool {
    const adopted = unsafe {
        us_socket_adopt(s.socket(), group, @intFromEnum(O.KIND), EXT_SIZE, EXT_SIZE)
    };
    if (adopted != null) {
        s.setOwner(O, SSL, move owner_ref);
        return true;
    }
    return false;
}

/// Upgrades a plain socket to TLS in-place for an owner that keeps its socket.
/// Does not start the handshake.
pub fn adoptTlsInPlace(
    comptime O: type,
    group: *SocketGroup!,
    owner: *const O!,
    ssl_ctx: *const SslCtx!,
    sni: ([*:0]const u8!)?,
): bool {
    comptime {
        if (!canBeAdopted(O.PLAIN_KIND)) {
            @compileError("SocketKind cannot be adopted");
        }
    }
    const plain = unsafe { owner.plainSocket().get() };
    const plain_h: PlainHandle = if (@TypeOf(plain) == AnySocket)
        (plain.tryInto(false) ?? return false)
    else
        plain;
    const raw_sock = plain_h.get() ?? return false;
    const res = unsafe {
        us_socket_adopt_tls(raw_sock, group, @intFromEnum(O.TLS_KIND), ssl_ctx, sni, 1, 0, 0, EXT_SIZE, EXT_SIZE)
    };
    if (res == null) return false;
    const tls_h = TlsHandle.fromSocket(raw_sock);
    if (@TypeOf(unsafe { owner.tlsSocket().get() }) == AnySocket) {
        unsafe { owner.tlsSocket().set(AnySocketCell.init(AnySocket.fromHandle(true, tls_h))); }
    } else {
        unsafe { owner.tlsSocket().set(TlsCell.init(tls_h)); }
    }
    return true;
}

/// Upgrades a plain socket to TLS and transfers ownership to `new_owner`.
/// Returns the ref that the plain socket previously held on `owner`.
pub fn adoptTlsFor(
    comptime O: type,
    comptime T: type,
    group: *SocketGroup!,
    owner: *const O!,
    move new_owner: OwnerRefPtr<T>,
    ssl_ctx: *const SslCtx!,
    sni: ([*:0]const u8!)?,
    role: TlsRole,
    request_cert: bool,
    reject_unauthorized: bool,
): OwnerRefPtr<O> {
    comptime {
        if (!canBeAdopted(O.KIND)) {
            @compileError("SocketKind cannot be adopted");
        }
    }
    const plain = SocketWithOwner(O, false).of(owner) ?? return OwnerRefPtr<O>{};
    const raw_sock = plain.socket().get() ?? return OwnerRefPtr<O>{};
    const res = unsafe {
        us_socket_adopt_tls(
            raw_sock, group, @intFromEnum(T.KIND), ssl_ctx, sni,
            if (role == .Client) 1 else 0, if (request_cert) 1 else 0, if (reject_unauthorized) 1 else 0,
            EXT_SIZE, EXT_SIZE,
        )
    };
    if (res == null) return OwnerRefPtr<O>{};
    let previous = unsafe { plain.owner().take() };
    if (previous.isNull()) return OwnerRefPtr<O>{};
    const unowned = UnownedSocket{ raw: raw_sock };
    unowned.setOwner(T, true, move new_owner);
    return move previous;
}

/// Comptime vtable handler bridging libusockets events to a ref-counted `SocketOwner` `O`.
pub fn RefPtrHandler(comptime O: type, comptime SSL: bool): type {
    return struct {
        pub const Ext = *SocketOwnerRef(O, SSL)!;
        pub const HAS_ON_OPEN: bool = true;
        pub const HAS_ON_DATA: bool = true;
        pub const HAS_ON_WRITABLE: bool = true;
        pub const HAS_ON_CLOSE: bool = true;
        pub const HAS_ON_TIMEOUT: bool = if (@hasDecl(O, "HAS_ON_TIMEOUT")) O.HAS_ON_TIMEOUT else true;
        pub const HAS_ON_END: bool = if (@hasDecl(O, "HAS_ON_END")) O.HAS_ON_END else true;
        pub const HAS_ON_CONNECT_ERROR: bool = true;
        pub const HAS_ON_CONNECTING_ERROR: bool = true;
        pub const HAS_ON_HANDSHAKE: bool = SSL;

        static fn onOpen(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!) {
            const sw = SocketWithOwner(O, SSL).init(ext, SocketHandle(SSL).fromSocket(s));
            if (owner_ptr := unsafe { ext.borrowRaw() }) {
                unsafe { owner_ptr.dispatchOpen(sw); }
            }
        }

        static fn onData(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!, data: []const u8) {
            let owner_ref = unsafe { ext.cloned() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onData(SocketHandle(SSL).fromSocket(s), data); }
            }
        }

        static fn onWritable(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!) {
            let owner_ref = unsafe { ext.cloned() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onWritable(SocketHandle(SSL).fromSocket(s)); }
            }
        }

        static fn onHandshake(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!, ok: bool, verify_err: VerifyError) {
            let owner_ref = unsafe { ext.cloned() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onHandshake(SocketHandle(SSL).fromSocket(s), if (ok) 1 else 0, verify_err); }
            }
        }

        static fn onTimeout(ext: *SocketOwnerRef(O, SSL)!) {
            let owner_ref = unsafe { ext.cloned() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onTimeout(); }
            }
        }

        static fn onEnd(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!) {
            let owner_ref = unsafe { ext.cloned() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onEnd(SocketHandle(SSL).fromSocket(s)); }
            }
        }

        static fn onClose(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!, code: i32) {
            let mut_ext = ext;
            let owner_ref = unsafe { mut_ext.take() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onClose(SocketHandle(SSL).fromSocket(s), code); }
            }
        }

        static fn onConnectError(ext: *SocketOwnerRef(O, SSL)!, s: *UsSocket!, code: i32) {
            let mut_ext = ext;
            let owner_ref = unsafe { mut_ext.take() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onConnectError(SocketHandle(SSL).fromSocket(s), code); }
            }
        }

        static fn onConnectingError(ext: *SocketOwnerRef(O, SSL)!, cs: *ConnectingSocket!, code: i32) {
            let mut_ext = ext;
            let owner_ref = unsafe { mut_ext.take() };
            if (owner_ptr := owner_ref.get()) {
                unsafe { owner_ptr.onConnectError(SocketHandle(SSL).fromConnecting(cs), code); }
            }
        }
    };
}
