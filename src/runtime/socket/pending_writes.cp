// Source: bun-v1.5.0 src/runtime/socket/pending_writes.rs | Eco: decouple

//! Bytes a write accepted and the socket hasn't taken yet.
//! A partial send advances a cursor instead of moving the rest.

import builtin from "builtin";

pub const ERRNO_ECONNRESET: i32 = 104;
pub const ERRNO_ECONNABORTED: i32 = 103;

pub err AllocError {
    OutOfMemory,
}

pub @c {
    fn Bun__PendingWrites__alloc(size: usize): ([*]u8!)?;
    fn Bun__PendingWrites__realloc(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__PendingWrites__free(ptr: ([*]u8!)?, cap: usize);
}

/// Cursor-backed owned byte queue with deterministic RAII deallocation.
/// Partial sends advance `cursor` in O(1); emptying frees the backing buffer.
pub struct StreamBuffer {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,
    cursor: usize = 0,

    fn size(): usize {
        if (_.cursor >= _.len) return 0;
        return _.len - _.cursor;
    }

    fn slice(): []const u8 {
        const unread = _.size();
        if (unread == 0) return "";
        if (p := _.ptr) {
            return unsafe { p[_.cursor.._.len] };
        }
        return "";
    }

    fn memoryCost(): usize {
        return _.cap;
    }

    fn tryWrite(*_, bytes: []const u8): void!AllocError {
        if (bytes.len == 0) return;
        const needed = _.len + bytes.len;
        if (needed > _.cap) {
            let new_cap: usize = if (_.cap == 0) 256 else _.cap * 2;
            while (new_cap < needed) {
                new_cap = new_cap * 2;
            }
            const next_ptr = if (_.ptr == null)
                unsafe { Bun__PendingWrites__alloc(new_cap) }
            else
                unsafe { Bun__PendingWrites__realloc(_.ptr, _.cap, new_cap) };
            if (next_ptr == null) return error.OutOfMemory;
            _.ptr = next_ptr;
            _.cap = new_cap;
        }
        if (p := _.ptr) {
            unsafe {
                const dst = p[_.len..needed];
                @memcpy(dst, bytes);
            }
            _.len = needed;
        }
    }

    fn wrote(*_, n: usize) {
        if (_.cursor + n >= _.len) {
            _.reset();
        } else {
            _.cursor += n;
        }
    }

    fn reset(*_) {
        if (p := _.ptr) {
            const c = _.cap;
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
            _.cursor = 0;
            unsafe { Bun__PendingWrites__free(p, c); }
        } else {
            _.len = 0;
            _.cap = 0;
            _.cursor = 0;
        }
    }

    ~init() {
        _.reset();
    }
}

/// How the queued bytes end, which their owner hears once.
pub union(enum) Completion {
    none: void,
    /// `$write` answered "queued", so `node:net` waits for one `writeComplete` call.
    owed: void,
    /// The bytes are lost. The error waits for the close, behind what the peer sent.
    failed: i32,
    /// A send that the owner didn't make met the peer's reset ahead of the poll.
    reset: void,

    static fn empty(): Completion {
        return Completion{ none: undefined };
    }

    fn isNone(): bool {
        return switch (_) {
            .none => true,
            else => false,
        };
    }

    fn isOwed(): bool {
        return switch (_) {
            .owed => true,
            else => false,
        };
    }

    fn isLost(): bool {
        return switch (_) {
            .failed => true,
            .reset => true,
            else => false,
        };
    }
}

/// Bytes a write accepted and the socket hasn't taken yet.
pub struct PendingWrites {
    bytes: StreamBuffer = StreamBuffer{},
    completion: Completion = Completion{ none: undefined },

    /// The number of unsent bytes.
    fn len(): usize {
        return _.bytes.size();
    }

    /// The unsent bytes.
    fn slice(): []const u8 {
        return _.bytes.slice();
    }

    /// The size of the allocation, which includes the bytes already sent.
    fn capacity(): usize {
        return _.bytes.memoryCost();
    }

    fn appendSlice(*_, data: []const u8): void!AllocError {
        _.bytes.tryWrite(data)?;
    }

    /// Drops the first `n` bytes, which the socket took. An emptied queue frees its allocation.
    fn consume(*_, n: usize) {
        if (n >= _.len()) {
            _.bytes.reset();
        } else {
            _.bytes.wrote(n);
        }
    }

    /// Frees the bytes.
    fn clear(*_) {
        _.bytes.reset();
    }

    fn getCompletion(): Completion {
        return _.completion;
    }

    /// The owner handed over bytes and hasn't heard how they ended.
    /// The TLS layer's own records (a handshake flight, an alert) aren't the owner's.
    fn isPending(): bool {
        return _.len() > 0 || _.completion.isOwed();
    }

    /// `$write` answers "queued".
    fn oweCompletion(*_) {
        if (_.completion.isNone()) {
            _.completion = Completion{ owed: undefined };
        }
    }

    fn isLost(): bool {
        return _.completion.isLost();
    }

    /// Frees the bytes, which no send can deliver any more. The first failure is the one reported.
    fn fail(*_, errno: i32) {
        _.clear();
        if (!_.isLost()) {
            _.completion = Completion{ failed: errno };
        }
    }

    /// `fail()` for a send that the TLS layer made by itself, of records it held.
    fn failHeldRecords(*_, errno: i32) {
        _.clear();
        if (!_.isLost()) {
            if (errno == ERRNO_ECONNRESET) {
                _.completion = Completion{ reset: undefined };
            } else if (builtin.os.tag == .windows && errno == ERRNO_ECONNABORTED) {
                _.completion = Completion{ reset: undefined };
            } else {
                _.completion = Completion{ failed: errno };
            }
        }
    }

    /// `fail()` for another try at the queued bytes.
    /// Windows reports a socket that was reset as writable first.
    fn failRetry(*_, errno: i32) {
        if (builtin.os.tag == .windows) {
            _.failHeldRecords(errno);
        } else {
            _.fail(errno);
        }
    }

    /// Frees the bytes and hands the completion to the caller, who delivers it.
    fn take(*_): Completion {
        _.clear();
        return _.takeCompletion();
    }

    /// `take()` that leaves the bytes to a send that is reading them.
    fn takeCompletion(*_): Completion {
        const out = _.completion;
        _.completion = Completion{ none: undefined };
        return out;
    }

    ~init() {
        _.bytes.~init();
    }
}
