// Source: bun-v1.5.0 src/runtime/socket/FdPipe.rs | Eco: bun-only

//! The transport of `new net.Socket({ fd, writable: true })` over a pipe, a terminal,
//! or a socket that is only written to.

import builtin from "builtin";

pub type TCPSocketHandle = *!?;
pub type ScriptExecutionContextHandle = *!?;
pub type TransportHandle = *!?;
pub type AbortHandle = *!?;
pub type OwnedFilePollHandle = *!?;
pub type EventLoopHandle = *!?;
pub type SocketTcpHandle = *!?;
pub type RawFd = i32;
pub type ContextId = u32;

pub const CONTEXT_ID_NONE: ContextId = 0;
pub const TASK_TAG_FD_PIPE: u16 = 0x0101;
pub const POLL_KIND_WRITABLE: u8 = 1;
pub const POLL_TAG_FD_PIPE: u8 = 1;

pub err JsError {
    PendingException,
    OutOfMemory,
}

/// Pair returned by `Transport.write`.
pub struct WriteResult {
    written: i32,
    send_error: i32,
}

@c pub struct SysWriteResult {
    ok: bool,
    written: usize,
    is_retry: bool,
    sys_errno: i32,
}

pub @c {
    fn Bun__FdPipe__alloc(): (*FdPipe!)?;
    fn Bun__FdPipe__free(ptr: *FdPipe!);

    fn Bun__FdPipe__socketClone(socket: TCPSocketHandle): TCPSocketHandle;
    fn Bun__FdPipe__socketDrop(socket: TCPSocketHandle);
    fn Bun__FdPipe__socketOnOpen(socket: TCPSocketHandle): bool;
    fn Bun__FdPipe__socketOnWritable(socket: TCPSocketHandle);
    fn Bun__FdPipe__socketOnClose(socket: TCPSocketHandle, handle: SocketTcpHandle, send_error: i32);
    fn Bun__FdPipe__socketAttachTransport(socket: TCPSocketHandle, transport_handle: TransportHandle);
    fn Bun__FdPipe__socketTcpFromTransport(transport_handle: TransportHandle): SocketTcpHandle;

    fn Bun__FdPipe__transportHandleNew(): TransportHandle;
    fn Bun__FdPipe__transportHandleSet(handle: TransportHandle, owner: *FdPipe!);
    fn Bun__FdPipe__transportHandleDrop(handle: TransportHandle);

    fn Bun__FdPipe__abortHandleNew(): AbortHandle;
    fn Bun__FdPipe__abortHandleArm(handle: AbortHandle, owner: *FdPipe!, ctx: ScriptExecutionContextHandle);
    fn Bun__FdPipe__abortHandleDisarmAndDrop(handle: AbortHandle);

    fn Bun__FdPipe__filePollNew(fd: RawFd, poll_tag: u8, owner: *FdPipe!): OwnedFilePollHandle;
    fn Bun__FdPipe__filePollRegister(poll: OwnedFilePollHandle, kind: u8, oneshot: bool): bool;
    fn Bun__FdPipe__filePollDrop(poll: OwnedFilePollHandle);

    fn Bun__FdPipe__sysWrite(fd: RawFd, ptr: ([*]const u8!)?, len: usize): SysWriteResult;
    fn Bun__FdPipe__uvStatusFromErrno(sys_errno: i32): i32;
    fn Bun__FdPipe__closeAllowingEbadf(fd: RawFd);

    fn Bun__FdPipe__enqueueCloseTask(owner: *FdPipe!);
}

/// Writes with `write(2)` at once, in the descriptor's own blocking mode, so what a program
/// wrote before `process.exit()` is out. It keeps no bytes: its socket queues what a full pipe refused.
pub struct FdPipe {
    handle: TransportHandle = null,
    raw_fd: RawFd = -1,
    /// `null` once closed.
    socket: TCPSocketHandle = null,
    is_shutdown: bool = false,
    rejected_send_error: i32 = 0,
    /// `null` once enqueued as the task that closes and frees `self`.
    owner: *!? = null,
    /// In no uSockets group, so the context that opened it closes it through this when it stops.
    abort_handle: AbortHandle = null,
    /// Forced: the kernel keeps a fired poll for as long as the file is open, and `close` leaves stdout open.
    poll: OwnedFilePollHandle = null,

    /// Makes `fd` the transport of `socket` and reports it open.
    static fn open(
        socket: TCPSocketHandle,
        file_fd: RawFd,
        context: ScriptExecutionContextHandle,
    ): void!JsError {
        const raw_ptr = unsafe { Bun__FdPipe__alloc() };
        let pipe_ptr: *FdPipe! = undefined;
        if (p := raw_ptr) {
            pipe_ptr = p;
        } else {
            return error.OutOfMemory;
        }

        const cloned_socket = unsafe { Bun__FdPipe__socketClone(socket) };
        const transport_handle = unsafe { Bun__FdPipe__transportHandleNew() };
        const abort_handle = unsafe { Bun__FdPipe__abortHandleNew() };

        unsafe {
            pipe_ptr.handle = transport_handle;
            pipe_ptr.raw_fd = file_fd;
            pipe_ptr.socket = cloned_socket;
            pipe_ptr.is_shutdown = false;
            pipe_ptr.rejected_send_error = 0;
            pipe_ptr.owner = pipe_ptr as *!?;
            pipe_ptr.abort_handle = abort_handle;
            pipe_ptr.poll = null;

            Bun__FdPipe__abortHandleArm(abort_handle, pipe_ptr, context);
            Bun__FdPipe__transportHandleSet(transport_handle, pipe_ptr);
            Bun__FdPipe__socketAttachTransport(cloned_socket, transport_handle);
        }

        const opened = unsafe { Bun__FdPipe__socketOnOpen(socket) };
        if (!opened) return error.PendingException;
    }

    /// AbortHandle owner callback: `pipe_ptr` is live because it is armed and not yet dropped.
    static fn onAbort(pipe_ptr: *FdPipe!) {
        let p = pipe_ptr;
        unsafe { p.close(); }
    }

    /// Returns true if `onPoll` will report that the descriptor takes bytes again.
    fn waitUntilWritable(*_): bool {
        if (builtin.os.tag != .linux) {
            return false;
        }
        if (_.poll == null) {
            const self_ptr: *FdPipe! = unsafe { _ };
            _.poll = unsafe { Bun__FdPipe__filePollNew(_.raw_fd, POLL_TAG_FD_PIPE, self_ptr) };
        }
        if (_.poll == null) return false;
        return unsafe { Bun__FdPipe__filePollRegister(_.poll, POLL_KIND_WRITABLE, true) };
    }

    /// Invoked when the OS poll reports the descriptor is writable again.
    fn onPoll(*_) {
        if (builtin.os.tag == .windows) return;
        if (_.socket != null) {
            const sock = unsafe { Bun__FdPipe__socketClone(_.socket) };
            unsafe {
                Bun__FdPipe__socketOnWritable(sock);
                Bun__FdPipe__socketDrop(sock);
            }
        }
    }

    fn enqueue(*_) {
        if (_.owner != null) {
            const owner_raw = _.owner;
            _.owner = null;
            const owner_ptr: *FdPipe! = unsafe { owner_raw as *FdPipe! };
            unsafe { Bun__FdPipe__enqueueCloseTask(owner_ptr); }
        }
    }

    /// Close the pipe and release the heap allocation owned by the event-loop task.
    static fn closeAndFree(pipe_ptr: *FdPipe!) {
        let p = pipe_ptr;
        unsafe {
            p.close();
            p.~init();
            Bun__FdPipe__free(p);
        }
    }

    // --- Transport interface ---

    fn isClosed(): bool {
        return _.socket == null;
    }

    fn isShutdown(): bool {
        return _.is_shutdown;
    }

    fn write(*_, data: []const u8): WriteResult {
        let written: usize = 0;
        let send_error: i32 = 0;
        while (written < data.len) {
            const rem = data[written..data.len];
            const res = unsafe { Bun__FdPipe__sysWrite(_.raw_fd, rem.ptr, rem.len) };
            if (res.ok) {
                written += res.written;
            } else if (res.is_retry && _.waitUntilWritable()) {
                break;
            } else {
                const status = unsafe { Bun__FdPipe__uvStatusFromErrno(res.sys_errno) };
                send_error = -status;
                break;
            }
        }
        return WriteResult{
            written: i32(written),
            send_error: send_error,
        };
    }

    fn rawWrite(*_, data: []const u8): i32 {
        const res = _.write(data);
        return res.written;
    }

    fn shutdown(*_) {
        _.is_shutdown = true;
    }

    fn close(*_) {
        if (_.socket == null) return;
        const sock = _.socket;
        _.socket = null;

        if (builtin.os.tag != .windows && _.poll != null) {
            unsafe { Bun__FdPipe__filePollDrop(_.poll); }
            _.poll = null;
        }
        // Leaves stdin, stdout and stderr open. The program may have closed the descriptor itself.
        unsafe { Bun__FdPipe__closeAllowingEbadf(_.raw_fd); }
        _.enqueue();
        const tcp_handle = unsafe { Bun__FdPipe__socketTcpFromTransport(_.handle) };
        unsafe {
            Bun__FdPipe__socketOnClose(sock, tcp_handle, _.rejected_send_error);
            Bun__FdPipe__socketDrop(sock);
        }
    }

    fn pauseStream(): bool {
        return true;
    }

    fn resumeStream(): bool {
        return true;
    }

    fn fd(): RawFd {
        return _.raw_fd;
    }

    fn rejectSend(*_, err_code: i32) {
        _.rejected_send_error = err_code;
        _.is_shutdown = true;
        _.enqueue();
    }

    fn rejectedSendError(): i32 {
        return _.rejected_send_error;
    }

    // --- Taskable interface ---

    static fn releaseUnrun(pipe_ptr: *FdPipe!) {
        FdPipe.closeAndFree(pipe_ptr);
    }

    static fn taskContext(pipe_ptr: *FdPipe!): ContextId {
        * = pipe_ptr;
        return CONTEXT_ID_NONE;
    }

    ~init() {
        if (_.abort_handle != null) {
            unsafe { Bun__FdPipe__abortHandleDisarmAndDrop(_.abort_handle); }
            _.abort_handle = null;
        }
        if (_.poll != null) {
            unsafe { Bun__FdPipe__filePollDrop(_.poll); }
            _.poll = null;
        }
        if (_.socket != null) {
            unsafe { Bun__FdPipe__socketDrop(_.socket); }
            _.socket = null;
        }
        if (_.handle != null) {
            unsafe { Bun__FdPipe__transportHandleDrop(_.handle); }
            _.handle = null;
        }
    }
}
