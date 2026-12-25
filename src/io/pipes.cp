// Source: bun-v1.5.0 src/io/pipes.rs | Eco: standalone
import * as bun from "bun";
import * as std from "std";
const Async = bun.Async;
const Environment = bun.Environment;

/// An fd, and its poll once it is waited on (1.5.0 RAII PipeHandle).
pub struct PipeHandle {
    /// `bun.invalid_fd` when closed.
    fd: bun.FD = bun.invalid_fd,
    owns_fd: bool = false,
    poll: (*Async.FilePoll)? = null,

    static fn closed(): PipeHandle {
        return PipeHandle{
            fd: bun.invalid_fd,
            owns_fd: false,
            poll: null,
        };
    }

    fn setOwner(*_, owner: anytype) {
        if (p := _.poll) {
            p.owner.set(owner);
        }
    }

    fn getFd(): bun.FD {
        return _.fd;
    }

    fn ownsFile(): bool {
        return _.owns_fd && _.fd != bun.invalid_fd;
    }

    fn isClosed(): bool {
        return _.fd == bun.invalid_fd;
    }

    fn hasPoll(): bool {
        return _.poll != null;
    }

    fn isWatching(): bool {
        if (p := _.poll) {
            return p.isWatching();
        }
        return false;
    }

    /// Does nothing without a poll.
    fn setPollFlag(*_, flag: Async.FilePoll.Flags) {
        if (p := _.poll) {
            p.flags.insert(flag);
        }
    }

    fn setFd(*_, fd: bun.FD, owns_fd: bool) {
        * = _.close();
        _.fd = fd;
        _.owns_fd = owns_fd;
    }

    /// Releases the poll and returns the fd.
    fn takeFd(*_): bun.FD {
        if (p := _.poll) {
            p.deinitForceUnregister();
            _.poll = null;
        }
        const fd = _.fd;
        _.fd = bun.invalid_fd;
        _.owns_fd = false;
        return fd;
    }

    /// Leaves `other` closed.
    fn takeFrom(*_, other: *PipeHandle) {
        * = _.close();
        _.fd = other.fd;
        _.owns_fd = other.owns_fd;
        _.poll = other.poll;
        other.fd = bun.invalid_fd;
        other.owns_fd = false;
        other.poll = null;
    }

    /// `false` if it was closed already.
    fn close(*_): bool {
        let close_async = true;
        if (comptime (Environment.isMac)) {
            if (p := _.poll) {
                if (p.flags.contains(.poll_writable) && p.flags.contains(.nonblocking)) {
                    close_async = false;
                }
            }
        }
        const owns = _.owns_fd;
        const fd = _.takeFd();
        if (fd == bun.invalid_fd) {
            return false;
        }
        if (owns) {
            if (comptime (Environment.isWindows)) {
                bun.Async.Closer.close(fd, bun.windows.libuv.Loop.get());
            } else if (close_async) {
                bun.Async.Closer.close(fd, undefined);
            } else {
                * = fd.closeAllowingBadFileDescriptor(null);
            }
        }
        return true;
    }

    /// A borrowed fd keeps its poll, to be used again.
    fn closeIfOwned(*_) {
        if (_.ownsFile()) {
            * = _.close();
        }
    }

    ~init() {
        * = _.close();
    }
}

pub enum PollOrFd {
    poll: *Async.FilePoll,
    fd: bun.FD,
    closed,

    fn setOwner(*_, owner: anytype) {
        if (_.* == .poll) {
            _.poll.owner.set(owner);
        }
    }

    fn getFd(): bun.FD {
        return match (_) {
            .closed => bun.invalid_fd,
            .fd => _.fd,
            .poll => _.poll.fd,
        };
    }

    fn getPoll(): (*Async.FilePoll)? {
        return match (_) {
            .closed => null,
            .fd => null,
            .poll => _.poll,
        };
    }

    fn isClosed(): bool {
        return _.getFd() == bun.invalid_fd;
    }

    fn hasPoll(): bool {
        return _ == .poll;
    }

    fn closeImpl(*_, ctx: *!?, comptime onCloseFn: anytype, close_fd: bool) {
        const fd = _.getFd();
        let close_async = true;
        if (_.* == .poll) {
            if (comptime (Environment.isMac)) {
                if (_.poll.flags.contains(.poll_writable) && _.poll.flags.contains(.nonblocking)) {
                    close_async = false;
                }
            }
            _.poll.deinitForceUnregister();
            _.* = .closed;
        }

        if (fd != bun.invalid_fd) {
            _.* = .closed;

            //TODO: We should make this call compatible using bun.FD
            if (Environment.isWindows) {
                if (close_fd) {
                    bun.Async.Closer.close(fd, bun.windows.libuv.Loop.get());
                }
            } else if (close_async && close_fd) {
                bun.Async.Closer.close(fd, undefined);
            } else {
                if (close_fd) {
                    * = fd.closeAllowingBadFileDescriptor(null);
                }
            }
            if (comptime (@TypeOf(onCloseFn) != void && @TypeOf(onCloseFn) != @TypeOf(.{}))) {
                onCloseFn(unsafe { @ptrCast(@alignCast(ctx.?)) });
            }
        } else {
            _.* = .closed;
        }
    }

    fn close(*_, ctx: *!?, comptime onCloseFn: anytype) {
        _.closeImpl(ctx, onCloseFn, true);
    }

    /// Unregisters and releases the poll; the fd stays open for its owner to close.
    fn closeWithoutClosingFd(*_) {
        _.closeImpl(null, undefined, false);
    }
}

pub enum FileType {
    file,
    pipe,
    nonblocking_pipe,
    socket,

    fn isPollable(): bool {
        return _ == .pipe || _ == .nonblocking_pipe || _ == .socket;
    }

    fn isBlocking(): bool {
        return _ == .pipe;
    }
}

pub enum ReadState {
    /// The most common scenario
    /// Neither EOF nor EAGAIN
    progress,

    /// Received a 0-byte read, or the reader's limit or byte budget is used up: nothing more will be read
    eof,

    /// Received an EAGAIN, or a socket has had its share of this turn of the event loop
    drained,
}

/// One delivery from a `BufferedReader`. The variant says who owns the bytes,
/// so a consumer never has to work that out from the pointer.
pub union(enum) Chunk {
    /// The loop's shared scratch: gone once the callback returns. Copy what you keep.
    scratch: []const u8,
    /// The reader's own buffer, which it clears and reuses after the call.
    buffer: *bun.ByteList,
    /// The reader is finished with these bytes (EOF, limit, error, budget): yours to move.
    owned: bun.ByteList,

    fn slice(): []const u8 {
        return match (_) {
            .scratch(bytes) => bytes,
            .buffer(buf) => buf.slice(),
            .owned(buf) => buf.slice(),
        };
    }

    fn isOwned(): bool {
        return _ == .owned;
    }
}
