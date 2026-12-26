// Source: bun-v1.5.0 src/io/MaxBuf.rs | Eco: standalone
import bun from "bun";
import std from "std";

const Subprocess = bun.jsc.Subprocess;

/// How far the read that crosses `maxBuffer` may overshoot it: one Node-sized
/// stdio read. Must stay nonzero, Node's `spawnSync` documents `stdout`
/// exceeding `maxBuffer` by up to one read.
pub const OVERREAD_ALLOWANCE: u64 = 64 * 1024;

pub enum MaxBufKind {
    stdout,
    stderr,
}

pub const MaxBufOverflowFn = *const fn (*!, MaxBufKind);

/// The `Subprocess`, and how it is told that the budget is gone.
pub struct MaxBufOwner {
    ptr: *!,
    on_overflow: MaxBufOverflowFn,
}

/// Reader-side reference to a shared `MaxBuf`.
pub struct MaxBufReaderRef {
    ptr: (*MaxBuf)? = null,

    fn onReadBytes(*_, bytes: u64): bool {
        if (buf := _.ptr) {
            return buf.onReadBytesBudget(bytes);
        }
        return false;
    }

    fn clampReadLen(len: usize): usize {
        if (buf := _.ptr) {
            return buf.clampReadLen(len);
        }
        return len;
    }

    fn clone(): MaxBufReaderRef {
        if (buf := _.ptr) {
            buf.retain();
            return MaxBufReaderRef{ ptr: buf };
        }
        return MaxBufReaderRef{ ptr: null };
    }

    ~init() {
        if (buf := _.ptr) {
            _.ptr = null;
            buf.releaseRef();
        }
    }
}

/// The owner's ref. The owner is not called once this is dropped.
pub struct MaxBufOwnerRef {
    ptr: (*MaxBuf)? = null,

    static fn create(bytes: i64, kind: MaxBufKind, owner: MaxBufOwner): MaxBufOwnerRef {
        let maxbuf = unsafe { bun.handleOom(bun.default_allocator.create(MaxBuf)) };
        maxbuf.* = MaxBuf{
            owned_by_subprocess: null,
            owned_by_reader: false,
            remaining_bytes: bytes,
            ref_count: 1,
            kind: kind,
            owner: owner,
        };
        return MaxBufOwnerRef{ ptr: maxbuf };
    }

    fn forReader(): MaxBufReaderRef {
        if (buf := _.ptr) {
            buf.retain();
            return MaxBufReaderRef{ ptr: buf };
        }
        return MaxBufReaderRef{ ptr: null };
    }

    ~init() {
        if (buf := _.ptr) {
            _.ptr = null;
            buf.owner = null;
            buf.releaseRef();
        }
    }
}

export @root struct MaxBuf {
    pub const Kind = MaxBufKind;
    const Owner = MaxBufOwner;
    const OwnerRef = MaxBufOwnerRef;
    const ReaderRef = MaxBufReaderRef;

    // null after subprocess finalize
    owned_by_subprocess: (*Subprocess)? = null,
    // false after pipereader finalize
    owned_by_reader: bool = false,
    // if this goes negative, onMaxBuffer is called on the subprocess
    remaining_bytes: i64 = 0,
    // 1.5.0 reference-counted ownership state
    ref_count: u32 = 1,
    kind: MaxBufKind = .stdout,
    owner: MaxBufOwner? = null,

    static fn createForSubprocess(owner: *Subprocess, ptr: *((*MaxBuf)?), initial: i64?) {
        if (initial == null) {
            ptr.* = null;
            return;
        }
        let maxbuf = unsafe { bun.handleOom(bun.default_allocator.create(MaxBuf)) };
        maxbuf.* = MaxBuf{
            owned_by_subprocess: owner,
            owned_by_reader: false,
            remaining_bytes: initial.?,
            ref_count: 1,
            kind: .stdout,
            owner: null,
        };
        ptr.* = maxbuf;
    }

    fn retain(*_) {
        _.ref_count += 1;
    }

    fn releaseRef(*_) {
        bun.assert(_.ref_count > 0);
        _.ref_count -= 1;
        if (_.ref_count == 0) {
            unsafe {
                bun.default_allocator.destroy(_);
            }
        }
    }

    fn disowned(*_): bool {
        return _.owned_by_subprocess == null && !_.owned_by_reader && _.owner == null;
    }

    fn destroy(*_) {
        bun.assert(_.disowned());
        unsafe {
            bun.default_allocator.destroy(_);
        }
    }

    static fn removeFromSubprocess(ptr: *((*MaxBuf)?)) {
        if (ptr.* == null) return;
        let buf = ptr.*.?;
        bun.assert(buf.owned_by_subprocess != null);
        buf.owned_by_subprocess = null;
        ptr.* = null;
        if (buf.disowned()) {
            buf.destroy();
        }
    }

    static fn addToPipereader(value: (*MaxBuf)?, ptr: *((*MaxBuf)?)) {
        if (*val := value) {
            bun.assert(ptr.* == null);
            bun.assert(!val.owned_by_reader);
            val.owned_by_reader = true;
            ptr.* = value;
        }
    }

    static fn removeFromPipereader(ptr: *((*MaxBuf)?)) {
        if (ptr.* == null) return;
        let buf = ptr.*.?;
        bun.assert(buf.owned_by_reader);
        buf.owned_by_reader = false;
        ptr.* = null;
        if (buf.disowned()) {
            buf.destroy();
        }
    }

    static fn transferToPipereader(prev: *((*MaxBuf)?), next: *((*MaxBuf)?)) {
        if (prev.* == null) return;
        next.* = prev.*;
        prev.* = null;
    }

    /// Trims `len` to the remaining budget plus `OVERREAD_ALLOWANCE`: unclamped,
    /// a 256 KB scratch read off a socketpair overshoots `maxBuffer` by hundreds
    /// of KB. Never makes it zero (that would read as EOF).
    fn clampReadLen(len: usize): usize {
        const remaining: u64 = if (_.remaining_bytes > 0) @intCast(_.remaining_bytes) else 0;
        const sum: u64 = remaining +| OVERREAD_ALLOWANCE;
        const limit: usize = std.math.cast(usize, sum) ?? std.math.maxInt(usize);
        return @min(len, limit);
    }

    /// `true` if the budget is gone and the owner has just been told, which happens once.
    fn onReadBytesBudget(*_, bytes: u64): bool {
        const delta = std.math.cast(i64, bytes) ?? 0;
        _.remaining_bytes = std.math.sub(i64, _.remaining_bytes, delta) catch -1;
        if (_.remaining_bytes >= 0) {
            return false;
        }
        if (owner := _.owner) {
            _.owner = null;
            owner.on_overflow(owner.ptr, _.kind);
            return true;
        }
        return false;
    }

    fn onReadBytes(*_, bytes: u64) {
        const delta = std.math.cast(i64, bytes) ?? 0;
        _.remaining_bytes = std.math.sub(i64, _.remaining_bytes, delta) catch -1;
        if (_.remaining_bytes < 0) {
            if (owner := _.owner) {
                _.owner = null;
                owner.on_overflow(owner.ptr, _.kind);
                return;
            }
            if (_.owned_by_subprocess != null) {
                let owned_by = _.owned_by_subprocess.?;
                if (owned_by.stderr_maxbuf == _) {
                    MaxBuf.removeFromSubprocess(&owned_by.stderr_maxbuf);
                    owned_by.onMaxBuffer(Kind.stderr);
                } else if (owned_by.stdout_maxbuf == _) {
                    MaxBuf.removeFromSubprocess(&owned_by.stdout_maxbuf);
                    owned_by.onMaxBuffer(Kind.stdout);
                } else {
                    bun.assert(false);
                }
            }
        }
    }
}
