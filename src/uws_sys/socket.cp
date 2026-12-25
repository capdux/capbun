// Source: bun-v1.5.0 src/uws_sys/socket.rs | Eco: decouple
// High-level socket wrapper over us_socket_t / ConnectingSocket in CP language

import bun from "bun";
import { ConnectingSocket } from "./ConnectingSocket.cp";
import { SocketGroup } from "./SocketGroup.cp";
import { SocketKind } from "./SocketKind.cp";
import { us_socket_t, QueuedInput, UsIoVec, WriteCheckResult } from "./us_socket_t.cp";

pub type AnyPtr = *!;

const MAX_I32: usize = 2147483647;

@c {
    fn Bun__NodeHTTPServerSocket__write(s: *us_socket_t, ssl: bool, data: [*]const u8!, len: usize);
    fn Bun__NodeHTTPServerSocket__shutdown(s: *us_socket_t, ssl: bool);
    fn Bun__NodeHTTPServerSocket__close(s: *us_socket_t, ssl: bool, code: i32);
    fn Bun__NodeHTTPServerSocket__setReadsPaused(s: *us_socket_t, ssl: bool, paused: bool);
    fn Bun__NodeHTTPServerSocket__hasUnsentBytes(s: *us_socket_t, ssl: bool): bool;
}

pub struct HostZFreeGuard {
    owned: bun.MutableString,
    should_free: bool,

    ~init() {
        if (_.should_free) {
            _.owned.deinit();
        }
    }
}

export enum InternalSocket {
    connected(*us_socket_t),
    uwsHttp(*us_socket_t),
    connecting(*ConnectingSocket),
    detached,
    upgradedDuplex(*bun.uws.UpgradedDuplex),
    pipe(*bun.uws.WindowsNamedPipe),

    pub fn pauseResume(pause: bool): bool {
        switch (_) {
            .detached => return true,
            .connected(socket) => {
                if (!socket.isEstablished()) return false;
                if (pause) socket.pause() else socket.resumeSocket();
                return true;
            },
            .uwsHttp(socket) => {
                Bun__NodeHTTPServerSocket__setReadsPaused(socket, socket.isTLS(), pause);
                return true;
            },
            .connecting => return false,
            .upgradedDuplex => return false,
            .pipe(p) => {
                if (bun.Environment.isWindows) {
                    if (pause) return p.pauseStream() else return p.resumeStream();
                }
                return false;
            },
        }
    }

    pub fn isDetached(): bool {
        return switch (_) {
            .detached => true,
            else => false,
        };
    }

    pub fn isNamedPipe(): bool {
        return switch (_) {
            .pipe => true,
            else => false,
        };
    }

    pub fn detach(*_) {
        _.* = InternalSocket.detached;
    }

    pub fn setNoDelay(enabled: bool): bool {
        switch (_) {
            .pipe, .upgradedDuplex, .connecting, .detached => return false,
            .connected(socket) => {
                socket.setNodelay(enabled);
                return true;
            },
            .uwsHttp(socket) => {
                socket.setNodelay(enabled);
                return true;
            },
        }
    }

    pub fn setKeepAlive(enabled: bool, delay: u32): bool {
        switch (_) {
            .pipe, .upgradedDuplex, .connecting, .detached => return false,
            .connected(socket) => return socket.setKeepalive(enabled, delay) == 0,
            .uwsHttp(socket) => return socket.setKeepalive(enabled, delay) == 0,
        }
    }

    pub fn close(code: us_socket_t.CloseCode) {
        switch (_) {
            .detached => {},
            .connected(socket) => socket.close(code),
            .uwsHttp(socket) => Bun__NodeHTTPServerSocket__close(socket, socket.isTLS(), @intFromEnum(code)),
            .connecting(socket) => socket.close(),
            .upgradedDuplex(socket) => socket.close(),
            .pipe(p) => {
                if (bun.Environment.isWindows) p.close();
            },
        }
    }

    pub fn isClosed(): bool {
        return switch (_) {
            .connected(socket) => socket.isClosed(),
            .uwsHttp(socket) => socket.isClosed(),
            .connecting(socket) => socket.isClosed(),
            .detached => true,
            .upgradedDuplex(socket) => socket.isClosed(),
            .pipe(p) => {
                if (bun.Environment.isWindows) return p.isClosed() else return true;
            },
        };
    }

    pub fn get(): (*us_socket_t)? {
        return switch (_) {
            .connected(socket) => socket,
            else => null,
        };
    }

    pub fn eq(other: InternalSocket): bool {
        return switch (_) {
            .connected(a) => switch (other) {
                .connected(b) => a == b,
                else => false,
            },
            .uwsHttp(a) => switch (other) {
                .uwsHttp(b) => a == b,
                else => false,
            },
            .connecting(a) => switch (other) {
                .connecting(b) => a == b,
                else => false,
            },
            .detached => switch (other) {
                .detached => true,
                else => false,
            },
            .upgradedDuplex(a) => switch (other) {
                .upgradedDuplex(b) => a == b,
                else => false,
            },
            .pipe(a) => switch (other) {
                .pipe(b) => if (bun.Environment.isWindows) a == b else false,
                else => false,
            },
        };
    }
}

fn NativeSocketHandleType(@comptime ssl: bool): type {
    if (ssl) {
        return bun.BoringSSL.c.SSL;
    } else {
        return void;
    }
}

export class SocketHandler<const is_ssl: bool> {
    pub const Self = @This();
    socket: InternalSocket,

    pub const detached: SocketHandler(is_ssl) = .{ .socket = .detached };

    pub fn getNativeHandle(): (*NativeSocketHandleType(is_ssl))? {
        unsafe {
            return switch (_.socket) {
                .connected(socket) => @ptrCast(socket.getNativeHandle()),
                .uwsHttp(socket) => @ptrCast(socket.getNativeHandle()),
                .connecting(socket) => @ptrCast(socket.getNativeHandle()),
                .detached => null,
                .upgradedDuplex(socket) => if (is_ssl) @ptrCast(socket.ssl()) else null,
                .pipe(socket) => if (is_ssl && bun.Environment.isWindows) @ptrCast(socket.ssl()) else null,
            };
        }
    }

    pub fn setNoDelay(enabled: bool): bool {
        return _.socket.setNoDelay(enabled);
    }

    pub fn setKeepAlive(enabled: bool, delay: u32): bool {
        return _.socket.setKeepAlive(enabled, delay);
    }

    pub fn setTos(tos: i32): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.setTos(tos),
            .uwsHttp(socket) => socket.setTos(tos),
            .connecting, .detached, .upgradedDuplex, .pipe => -9,
        };
    }

    pub fn getTos(): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.getTos(),
            .uwsHttp(socket) => socket.getTos(),
            .connecting, .detached, .upgradedDuplex, .pipe => -9,
        };
    }

    pub fn sniResolve(ssl_ctx: *!?, failed: bool) {
        switch (_.socket) {
            .connected(socket) => socket.sniResolve(ssl_ctx, failed),
            .uwsHttp(socket) => socket.sniResolve(ssl_ctx, failed),
            .connecting, .detached, .upgradedDuplex, .pipe => {},
        }
    }

    pub fn pauseStream(): bool {
        switch (_.socket) {
            .uwsHttp(socket) => {
                Bun__NodeHTTPServerSocket__setReadsPaused(socket, is_ssl, true);
                return true;
            },
            else => return _.socket.pauseResume(true),
        }
    }

    pub fn resumeStream(): bool {
        switch (_.socket) {
            .uwsHttp(socket) => {
                Bun__NodeHTTPServerSocket__setReadsPaused(socket, is_ssl, false);
                return true;
            },
            else => return _.socket.pauseResume(false),
        }
    }

    pub fn detach(*_) {
        _.socket.detach();
    }

    pub fn isDetached(): bool {
        return _.socket.isDetached();
    }

    pub fn isNamedPipe(): bool {
        return _.socket.isNamedPipe();
    }

    pub fn getVerifyError(): bun.uws.us_bun_verify_error_t {
        switch (_.socket) {
            .connected(socket) => return socket.getVerifyError(),
            .uwsHttp(socket) => return socket.getVerifyError(),
            .upgradedDuplex(socket) => return socket.sslError(),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return pipe.sslError();
                return std.mem.zeroes(bun.uws.us_bun_verify_error_t);
            },
            .connecting, .detached => return std.mem.zeroes(bun.uws.us_bun_verify_error_t),
        }
    }

    pub fn isEstablished(): bool {
        switch (_.socket) {
            .connected(socket) => return socket.isEstablished(),
            .uwsHttp(socket) => return socket.isEstablished(),
            .upgradedDuplex(socket) => return socket.isEstablished(),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return pipe.isEstablished();
                return false;
            },
            .connecting, .detached => return false,
        }
    }

    pub fn sslSpillPending(): bool {
        switch (_.socket) {
            .uwsHttp(socket) => return Bun__NodeHTTPServerSocket__hasUnsentBytes(socket, is_ssl),
            .connected(socket) => return socket.sslSpillPending() > 0,
            .connecting, .detached, .upgradedDuplex, .pipe => return false,
        }
    }

    pub fn sslSpillLen(): u32 {
        return switch (_.socket) {
            .connected(socket) => socket.sslSpillPending(),
            .uwsHttp(socket) => socket.sslSpillPending(),
            .connecting, .detached, .upgradedDuplex, .pipe => 0,
        };
    }

    pub fn rejectSend(err_code: i32) {
        switch (_.socket) {
            .connected(socket) => socket.rejectSend(err_code),
            .uwsHttp(socket) => socket.rejectSend(err_code),
            .connecting, .detached, .upgradedDuplex, .pipe => {},
        }
    }

    pub fn rejectedSendError(): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.rejectedSendError(),
            .uwsHttp(socket) => socket.rejectedSendError(),
            .connecting, .detached, .upgradedDuplex, .pipe => 0,
        };
    }

    pub fn closeWouldDropOutput(): bool {
        return switch (_.socket) {
            .connected(socket) => socket.closeWouldDropOutput(),
            .uwsHttp, .connecting, .detached, .upgradedDuplex, .pipe => false,
        };
    }

    pub fn queuedInput(): QueuedInput {
        return switch (_.socket) {
            .connected(socket) => socket.queuedInput(),
            .uwsHttp(socket) => socket.queuedInput(),
            .connecting, .detached, .upgradedDuplex, .pipe => QueuedInput.None,
        };
    }

    pub fn timeout(seconds: u32) {
        switch (_.socket) {
            .upgradedDuplex(socket) => socket.setTimeout(seconds),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) pipe.setTimeout(seconds);
            },
            .connected(socket) => socket.setTimeout(seconds),
            .uwsHttp => {},
            .connecting(socket) => socket.timeout(seconds),
            .detached => {},
        }
    }

    pub fn setTimeout(seconds: u32) {
        switch (_.socket) {
            .connected(socket) => {
                if (seconds > 240) {
                    socket.setTimeout(0);
                    socket.setLongTimeout(seconds / 60);
                } else {
                    socket.setTimeout(seconds);
                    socket.setLongTimeout(0);
                }
            },
            .uwsHttp => {},
            .connecting(socket) => {
                if (seconds > 240) {
                    socket.timeout(0);
                    socket.longTimeout(seconds / 60);
                } else {
                    socket.timeout(seconds);
                    socket.longTimeout(0);
                }
            },
            .detached => {},
            .upgradedDuplex(socket) => socket.setTimeout(seconds),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) pipe.setTimeout(seconds);
            },
        }
    }

    pub fn setTimeoutMinutes(minutes: u32) {
        switch (_.socket) {
            .connected(socket) => {
                socket.setTimeout(0);
                socket.setLongTimeout(minutes);
            },
            .uwsHttp => {},
            .connecting(socket) => {
                socket.timeout(0);
                socket.longTimeout(minutes);
            },
            .detached => {},
            .upgradedDuplex(socket) => socket.setTimeout(minutes * 60),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) pipe.setTimeout(minutes * 60);
            },
        }
    }

    pub fn startTLS(is_client: bool) {
        let sock = _.socket.get();
        if (sock != null) sock.?.open(is_client, null);
    }

    pub fn releaseHeldFlight() {
        switch (_.socket) {
            .connected(socket) => socket.releaseHeldFlight(),
            else => {},
        }
    }

    pub fn setOwnerHoldsTail() {
        switch (_.socket) {
            .connected(socket) => socket.setOwnerHoldsTail(),
            else => {},
        }
    }

    pub fn setFirstFlightBeforeFin() {
        switch (_.socket) {
            .connected(socket) => socket.setFirstFlightBeforeFin(),
            else => {},
        }
    }

    pub fn ssl(): (*bun.BoringSSL.c.SSL)? {
        if (is_ssl) {
            let handle = _.getNativeHandle();
            if (handle != null) {
                return unsafe { @ptrCast(handle.?) };
            }
        }
        return null;
    }

    pub fn fd(): bun.FD {
        return switch (_.socket) {
            .connected(sock) => sock.getFd(),
            .uwsHttp(sock) => sock.getFd(),
            else => bun.invalid_fd,
        };
    }

    pub fn markNeedsMoreForSendfile() {
        let sock = _.socket.get();
        if (sock != null) sock.?.sendFileNeedsMore();
    }

    pub fn ext(@comptime ContextType: type): (*ContextType)? {
        return switch (_.socket) {
            .connected(sock) => sock.ext(ContextType),
            .connecting(sock) => sock.ext(ContextType),
            .uwsHttp, .detached, .upgradedDuplex, .pipe => null,
        };
    }

    pub fn group(): (*SocketGroup)? {
        return switch (_.socket) {
            .connected(socket) => socket.group(),
            .connecting(socket) => socket.group(),
            .uwsHttp, .detached, .upgradedDuplex, .pipe => null,
        };
    }

    pub fn flush() {
        switch (_.socket) {
            .upgradedDuplex(socket) => socket.flush(),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) pipe.flush();
            },
            .connected(socket) => socket.flush(),
            .uwsHttp(socket) => socket.flush(),
            .connecting, .detached => {},
        }
    }

    pub fn write(data: string): i32 {
        switch (_.socket) {
            .uwsHttp(socket) => {
                let taken: usize = if (data.len > MAX_I32) MAX_I32 else data.len;
                unsafe { Bun__NodeHTTPServerSocket__write(socket, is_ssl, data.ptr, taken); }
                return @as(i32, @intCast(taken));
            },
            .upgradedDuplex(socket) => return socket.encodeAndWrite(data),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return pipe.encodeAndWrite(data) else return 0;
            },
            .connected(socket) => return socket.write(data),
            .connecting, .detached => return 0,
        }
    }

    pub fn writeCheckError(data: string): WriteCheckResult {
        switch (_.socket) {
            .uwsHttp(socket) => {
                let taken: usize = if (data.len > MAX_I32) MAX_I32 else data.len;
                unsafe { Bun__NodeHTTPServerSocket__write(socket, is_ssl, data.ptr, taken); }
                return WriteCheckResult{ written: @as(i32, @intCast(taken)), fatal: 0 };
            },
            .connected(socket) => return socket.writeCheckError(data),
            .upgradedDuplex(socket) => return WriteCheckResult{ written: socket.encodeAndWrite(data), fatal: 0 },
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return WriteCheckResult{ written: pipe.encodeAndWrite(data), fatal: 0 };
                return WriteCheckResult{ written: 0, fatal: 0 };
            },
            .connecting, .detached => return WriteCheckResult{ written: 0, fatal: 0 },
        }
    }

    pub fn writeFd(data: string, file_descriptor: bun.FD): i32 {
        return switch (_.socket) {
            .upgradedDuplex, .pipe, .uwsHttp => _.write(data),
            .connected(socket) => socket.writeFd(data, file_descriptor),
            .connecting, .detached => 0,
        };
    }

    pub fn rawWritev(iov: []const UsIoVec): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.rawWritev(iov),
            .uwsHttp(socket) => socket.rawWritev(iov),
            .connecting, .detached, .upgradedDuplex, .pipe => 0,
        };
    }

    pub fn rawWrite(data: string): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.rawWrite(data),
            .uwsHttp(socket) => socket.rawWrite(data),
            .connecting, .detached => 0,
            .upgradedDuplex(socket) => socket.rawWrite(data),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return pipe.rawWrite(data) else return 0;
            },
        };
    }

    pub fn readNow() {
        switch (_.socket) {
            .connected(socket) => socket.readNow(),
            else => {},
        }
    }

    pub fn closeNow() {
        switch (_.socket) {
            .connected(socket) => socket.closeNow(),
            else => _.close(us_socket_t.CloseCode.fast_shutdown),
        }
    }

    pub fn closeFinThenReset() {
        switch (_.socket) {
            .connected(socket) => socket.closeFinThenReset(),
            else => _.close(us_socket_t.CloseCode.failure),
        }
    }

    pub fn closeLingering() {
        switch (_.socket) {
            .connected(socket) => socket.closeLingering(),
            else => _.close(us_socket_t.CloseCode.normal),
        }
    }

    pub fn shutdown() {
        switch (_.socket) {
            .uwsHttp(socket) => Bun__NodeHTTPServerSocket__shutdown(socket, is_ssl),
            .connected(socket) => socket.shutdown(),
            .connecting(socket) => socket.shutdown(),
            .detached => {},
            .upgradedDuplex(socket) => socket.shutdown(),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) pipe.shutdown();
            },
        }
    }

    pub fn shutdownRead() {
        switch (_.socket) {
            .connected(socket) => socket.shutdownRead(),
            .uwsHttp(socket) => socket.shutdownRead(),
            .connecting(socket) => socket.shutdownRead(),
            .upgradedDuplex(socket) => socket.shutdownRead(),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) pipe.shutdownRead();
            },
            .detached => {},
        }
    }

    pub fn isShutdown(): bool {
        return switch (_.socket) {
            .connected(socket) => socket.isShutdown(),
            .uwsHttp(socket) => socket.isShutdown(),
            .connecting(socket) => socket.isShutdown(),
            .upgradedDuplex(socket) => socket.isShutdown(),
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return pipe.isShutdown() else return false;
            },
            .detached => true,
        };
    }

    pub fn isClosedOrHasError(): bool {
        if (_.isClosed() || _.isShutdown()) {
            return true;
        }
        return _.getError() != 0;
    }

    pub fn getError(): i32 {
        switch (_.socket) {
            .connected(socket) => return socket.getError(),
            .uwsHttp(socket) => return socket.getError(),
            .connecting(socket) => return socket.getError(),
            .detached => return 0,
            .upgradedDuplex(socket) => return socket.sslError().error_no,
            .pipe(pipe) => {
                if (bun.Environment.isWindows) return pipe.sslError().error_no else return 0;
            },
        }
    }

    pub fn dnsError(): i32 {
        switch (_.socket) {
            .connecting(socket) => return socket.getDnsError(),
            else => return 0,
        }
    }

    pub fn isClosed(): bool {
        return _.socket.isClosed();
    }

    pub fn close(code: us_socket_t.CloseCode) {
        switch (_.socket) {
            .uwsHttp(socket) => Bun__NodeHTTPServerSocket__close(socket, is_ssl, @intFromEnum(code)),
            else => _.socket.close(code),
        }
    }

    pub fn localPort(): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.localPort(),
            .uwsHttp(socket) => socket.localPort(),
            .pipe, .upgradedDuplex, .connecting, .detached => 0,
        };
    }

    pub fn remotePort(): i32 {
        return switch (_.socket) {
            .connected(socket) => socket.remotePort(),
            .uwsHttp(socket) => socket.remotePort(),
            .pipe, .upgradedDuplex, .connecting, .detached => 0,
        };
    }

    pub fn remoteAddress(buf: *u8[]): string? {
        return switch (_.socket) {
            .connected(sock) => sock.remoteAddress(buf) catch null,
            .uwsHttp(sock) => sock.remoteAddress(buf) catch null,
            .pipe, .upgradedDuplex, .connecting, .detached => null,
        };
    }

    pub fn localAddress(buf: *u8[]): string? {
        return switch (_.socket) {
            .connected(sock) => sock.localAddress(buf) catch null,
            .uwsHttp(sock) => sock.localAddress(buf) catch null,
            .pipe, .upgradedDuplex, .connecting, .detached => null,
        };
    }

    pub static fn fromDuplex(duplex: *bun.uws.UpgradedDuplex): Self {
        return Self { socket = InternalSocket.upgradedDuplex(duplex) };
    }

    pub static fn fromNamedPipe(pipe: *bun.uws.WindowsNamedPipe): Self {
        return Self { socket = InternalSocket.pipe(pipe) };
    }

    pub static fn fromFd(
        g: *SocketGroup,
        k: SocketKind,
        handle: bun.FD,
        @comptime This: type,
        this_ptr: *This,
        @comptime socket_field_name: ([]const u8)?,
        is_ipc: bool,
    ): Self? {
        const ThisPtr = ?@TypeOf(this_ptr);
        const raw_opt = g.fromFd(k, null, @sizeOf(ThisPtr), handle, is_ipc);
        if (raw_opt == null) return null;
        const raw = raw_opt.?;
        const socket_ = Self { socket = InternalSocket.connected(raw) };

        raw.ext(ThisPtr).* = this_ptr;
        if (socket_field_name != null) {
            @field(this_ptr, socket_field_name.?) = socket_;
        }
        return socket_;
    }

    static fn OptPtr(comptime T: type): type {
        const x: (*T)? = null;
        return @TypeOf(x);
    }

    pub static fn connectGroup(
        g: *SocketGroup,
        kind: SocketKind,
        ssl_ctx: (*bun.uws.SslCtx)?,
        raw_host: []const u8,
        port: auto,
        owner: auto,
        allow_half_open: bool,
    ): !Self {
        const Owner = @typeInfo(@TypeOf(owner)).pointer.child;
        const OwnerPtr = OptPtr(Owner);
        const opts: c_int = if (allow_half_open) bun.uws.LIBUS_SOCKET_ALLOW_HALF_OPEN else 0;
        const host = if (raw_host.len > 1 && raw_host[0] == '[' && raw_host[raw_host.len - 1] == ']')
            raw_host[1 .. raw_host.len - 1]
        else
            raw_host;
        let stack: [256]u8 = undefined;
        let host_guard = HostZFreeGuard{
            owned: bun.MutableString.initEmpty(bun.default_allocator),
            should_free: false,
        };
        let hostZ: [:0]const u8 = "";
        if (host.len < stack.len) {
            @memcpy(stack[0..host.len], host);
            stack[host.len] = 0;
            hostZ = stack[0..host.len :0];
        } else {
            bun.handleOom(host_guard.owned.append(host));
            bun.handleOom(host_guard.owned.appendChar(0));
            host_guard.should_free = true;
            hostZ = host_guard.owned.list.items[0..host.len :0];
        }

        switch (g.connect(kind, ssl_ctx, hostZ, @intCast(port), opts, @sizeOf(OwnerPtr))) {
            .failed => {
                if (bun.Environment.isLinux) {
                    if (bun.sys.getErrno(@as(i32, -1)) == .NOSPC) return error.ENOSPC;
                }
                return error.FailedToOpenSocket;
            },
            .socket => |s| {
                s.ext(OwnerPtr).* = owner;
                return Self { socket = InternalSocket.connected(s) };
            },
            .connecting => |cs| {
                cs.ext(OwnerPtr).* = owner;
                return Self { socket = InternalSocket.connecting(cs) };
            },
        }
    }

    pub static fn connectUnixGroup(
        g: *SocketGroup,
        kind: SocketKind,
        ssl_ctx: (*bun.uws.SslCtx)?,
        path: []const u8,
        owner: auto,
        allow_half_open: bool,
    ): !Self {
        const Owner = @typeInfo(@TypeOf(owner)).pointer.child;
        const OwnerPtr = OptPtr(Owner);
        const opts: c_int = if (allow_half_open) bun.uws.LIBUS_SOCKET_ALLOW_HALF_OPEN else 0;
        const s_opt = g.connectUnix(kind, ssl_ctx, path, opts, @sizeOf(OwnerPtr));
        if (s_opt == null) {
            if (bun.Environment.isLinux) {
                if (bun.sys.getErrno(@as(i32, -1)) == .NOSPC) return error.ENOSPC;
            }
            return error.FailedToOpenSocket;
        }
        const s = s_opt.?;
        s.ext(OwnerPtr).* = owner;
        return Self { socket = InternalSocket.connected(s) };
    }

    pub static fn adoptGroup(
        tcp: *us_socket_t,
        g: *SocketGroup,
        kind: SocketKind,
        @comptime Owner: type,
        @comptime field: []const u8,
        owner: *Owner,
    ): bool {
        const new_s_opt = tcp.adopt(g, kind, @sizeOf(AnyPtr), @sizeOf(AnyPtr));
        if (new_s_opt == null) return false;
        const new_s = new_s_opt.?;
        new_s.ext(AnyPtr).* = owner;
        @field(owner, field) = Self { socket = InternalSocket.connected(new_s) };
        return true;
    }

    pub static fn from(socket: *us_socket_t): Self {
        return Self { socket = InternalSocket.connected(socket) };
    }

    pub static fn fromUwsHttp(socket: *us_socket_t): Self {
        return Self { socket = InternalSocket.uwsHttp(socket) };
    }

    pub static fn fromConnecting(connecting: *ConnectingSocket): Self {
        return Self { socket = InternalSocket.connecting(connecting) };
    }

    pub static fn fromAny(socket: InternalSocket): Self {
        return Self { socket = socket };
    }
}

pub type SocketTCP = SocketHandler<false>;
pub type SocketTLS = SocketHandler<true>;

export enum AnySocket {
    SocketTCP(SocketTCP),
    SocketTLS(SocketTLS),

    pub fn setTimeout(seconds: u32) {
        switch (_) {
            .SocketTCP(s) => s.setTimeout(seconds),
            .SocketTLS(s) => s.setTimeout(seconds),
        }
    }

    pub fn shutdown() {
        switch (_) {
            .SocketTCP(sock) => sock.shutdown(),
            .SocketTLS(sock) => sock.shutdown(),
        }
    }

    pub fn shutdownRead() {
        switch (_) {
            .SocketTCP(sock) => sock.shutdownRead(),
            .SocketTLS(sock) => sock.shutdownRead(),
        }
    }

    pub fn isShutdown(): bool {
        return switch (_) {
            .SocketTCP(s) => s.isShutdown(),
            .SocketTLS(s) => s.isShutdown(),
        };
    }

    pub fn isClosed(): bool {
        return switch (_) {
            .SocketTCP(s) => s.isClosed(),
            .SocketTLS(s) => s.isClosed(),
        };
    }

    pub fn isEstablished(): bool {
        return switch (_) {
            .SocketTCP(s) => s.isEstablished(),
            .SocketTLS(s) => s.isEstablished(),
        };
    }

    pub fn close() {
        switch (_) {
            .SocketTCP(s) => s.close(us_socket_t.CloseCode.normal),
            .SocketTLS(s) => s.close(us_socket_t.CloseCode.normal),
        }
    }

    pub fn closeNow() {
        switch (_) {
            .SocketTCP(s) => s.closeNow(),
            .SocketTLS(s) => s.closeNow(),
        }
    }

    pub fn releaseHeldFlight() {
        switch (_) {
            .SocketTCP(s) => s.releaseHeldFlight(),
            .SocketTLS(s) => s.releaseHeldFlight(),
        }
    }

    pub fn terminate() {
        switch (_) {
            .SocketTCP(s) => s.close(us_socket_t.CloseCode.failure),
            .SocketTLS(s) => s.close(us_socket_t.CloseCode.failure),
        }
    }

    pub fn fastShutdown() {
        switch (_) {
            .SocketTCP(s) => s.close(us_socket_t.CloseCode.fast_shutdown),
            .SocketTLS(s) => s.close(us_socket_t.CloseCode.fast_shutdown),
        }
    }

    pub fn write(data: string): i32 {
        return switch (_) {
            .SocketTCP(sock) => sock.write(data),
            .SocketTLS(sock) => sock.write(data),
        };
    }

    pub fn getNativeHandle(): *!? {
        return switch (_.socket()) {
            .connected(sock) => sock.getNativeHandle(),
            .uwsHttp(sock) => sock.getNativeHandle(),
            else => null,
        };
    }

    pub fn localPort(): i32 {
        return switch (_) {
            .SocketTCP(sock) => sock.localPort(),
            .SocketTLS(sock) => sock.localPort(),
        };
    }

    pub fn isSSL(): bool {
        return switch (_) {
            .SocketTCP => false,
            .SocketTLS => true,
        };
    }

    pub fn asTls(): SocketTLS? {
        return switch (_) {
            .SocketTCP => null,
            .SocketTLS(s) => s,
        };
    }

    pub fn socket(): InternalSocket {
        return switch (_) {
            .SocketTCP(s) => s.socket,
            .SocketTLS(s) => s.socket,
        };
    }

    pub fn ext(@comptime ContextType: type): (*ContextType)? {
        return switch (_) {
            .SocketTCP(s) => s.ext(ContextType),
            .SocketTLS(s) => s.ext(ContextType),
        };
    }

    pub fn group(): *SocketGroup {
        return switch (_) {
            .SocketTCP(sock) => sock.group().?,
            .SocketTLS(sock) => sock.group().?,
        };
    }
}

pub const NewSocketHandler = SocketHandler;
