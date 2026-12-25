// Source: bun-v1.5.0 src/sys/iovec.rs
//! The buffers of vectored I/O. They borrow their bytes for the system and give CP no view of them, so they may overlap.
import std from "std";
import bun from "bun";

/// Maximum byte count per chunk for Windows vectored I/O splitting.
pub const MAX_COUNT: usize = 0x7fff_ffff;

/// Platform-compatible `iovec` layout matching POSIX `struct iovec` and Windows buffer descriptor.
@c pub struct Raw {
    iov_base: *!?,
    iov_len: usize,
}

fn makeRaw(base: [*]u8!, len: usize): Raw {
    return Raw{
        iov_base: unsafe { @ptrCast(base) },
        iov_len: len,
    };
}

/// A single bounded `(base, len)` chunk yielded when splitting a buffer on Windows.
pub struct Chunk {
    base: [*]u8!,
    len: usize,
}

/// Splits `raw` into chunks of at most `MAX_COUNT` bytes. An empty buffer yields one chunk.
pub struct RawChunkIter {
    raw: Raw,
    start: usize = 0,
    yielded_empty: bool = false,

    static fn init(raw: Raw): RawChunkIter {
        return RawChunkIter{ raw: raw };
    }

    fn next(*_): Chunk? {
        const limit = @max(_.raw.iov_len, 1);
        if (_.start >= limit) {
            return null;
        }
        if (_.raw.iov_len == 0) {
            if (_.yielded_empty) return null;
            _.yielded_empty = true;
            const base: [*]u8! = unsafe { @ptrCast(_.raw.iov_base.?) };
            return Chunk{ base: base, len: 0 };
        }
        const offset = _.start;
        const remaining = _.raw.iov_len - offset;
        const count = @min(MAX_COUNT, remaining);
        _.start = offset + count;
        const base: [*]u8! = unsafe { @as([*]u8!, @ptrCast(_.raw.iov_base.?)) + offset };
        return Chunk{ base: base, len: count };
    }
}

/// Flattening chunk iterator over a slice of `IoVec` or `IoVecMut` entries.
pub struct SliceChunkIter {
    raws: []const Raw,
    index: usize = 0,
    current: RawChunkIter? = null,

    static fn init(raws: []const Raw): SliceChunkIter {
        return SliceChunkIter{ raws: raws };
    }

    fn next(*_): Chunk? {
        while (true) {
            if (_.current != null) {
                if (chunk := _.current.?.next()) {
                    return chunk;
                }
                _.current = null;
            }
            if (_.index >= _.raws.len) {
                return null;
            }
            _.current = RawChunkIter.init(_.raws[_.index]);
            _.index += 1;
        }
    }
}

/// Bytes that the system reads. Transparent over `Raw` and trivially copyable.
@c pub struct IoVec {
    raw: Raw,

    static fn init(bytes: []const u8): IoVec {
        const ptr: [*]u8! = unsafe { @constCast(bytes.ptr) };
        return IoVec{ raw: makeRaw(ptr, bytes.len) };
    }

    fn size(): usize {
        return _.raw.iov_len;
    }

    /// Returns a pointer to the underlying `Raw` array for POSIX vectored syscalls.
    static fn asRaw(vecs: []const IoVec): *const Raw! {
        return unsafe { @ptrCast(vecs.ptr) };
    }

    /// Iterates over chunks of at most `MAX_COUNT` bytes for Windows I/O.
    static fn chunks(vecs: []const IoVec): SliceChunkIter {
        const ptr: [*]const Raw! = unsafe { @ptrCast(vecs.ptr) };
        return SliceChunkIter.init(unsafe { ptr[0..vecs.len] });
    }
}

/// Bytes that the system writes. Transparent over `Raw`.
@c pub struct IoVecMut {
    raw: Raw,

    static fn init(bytes: []u8): IoVecMut {
        return IoVecMut{ raw: makeRaw(bytes.ptr, bytes.len) };
    }

    /// SAFETY: during the borrow lifetime, the `len` bytes at `base` may be written,
    /// and no other reference to them is used.
    static fn fromRaw(base: [*]u8!, len: usize): IoVecMut {
        return IoVecMut{ raw: makeRaw(base, len) };
    }

    /// SAFETY: the bytes referenced by `vecs` must be initialized.
    static fn assumeInit(vecs: []const IoVecMut): []const IoVec {
        // SAFETY: both `IoVec` and `IoVecMut` are transparent C-layout wrappers over `Raw`.
        const ptr: [*]const IoVec! = unsafe { @ptrCast(vecs.ptr) };
        return unsafe { ptr[0..vecs.len] };
    }

    fn size(): usize {
        return _.raw.iov_len;
    }

    /// Returns a pointer to the underlying `Raw` array for POSIX vectored syscalls.
    static fn asRaw(vecs: []const IoVecMut): *const Raw! {
        return unsafe { @ptrCast(vecs.ptr) };
    }

    /// Iterates over chunks of at most `MAX_COUNT` bytes for Windows I/O.
    static fn chunks(vecs: []const IoVecMut): SliceChunkIter {
        const ptr: [*]const Raw! = unsafe { @ptrCast(vecs.ptr) };
        return SliceChunkIter.init(unsafe { ptr[0..vecs.len] });
    }
}
