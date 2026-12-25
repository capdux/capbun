import std from "std";
import bun from "bun";

/// Owned dynamic array with RAII destructor, isolating allocator calls in `unsafe {}`
/// so all callers in `src/text_diff/` satisfy `--strict-raii` (`raw_alloc=0, zig_unmanaged=0`).
pub struct DiffVec<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): DiffVec<T> {
        return DiffVec<T>{
            ptr: undefined,
            len_val: 0,
            cap_val: 0,
        };
    }

    static fn withCapacity(initial_cap: usize): DiffVec<T> {
        let v = DiffVec<T>.init();
        if (initial_cap > 0) {
            v.ensureCapacity(initial_cap);
        }
        return move v;
    }

    static fn withFilled(count: usize, val: T): DiffVec<T> {
        let out = DiffVec<T>.withCapacity(count);
        if (count > 0) {
            out.fillInitial(count, val);
        }
        return move out;
    }

    fn fillInitial(*_, count: usize, val: T) {
        unsafe {
            const s = _.ptr[0..count];
            @memset(s, val);
        }
        _.len_val = count;
    }

    fn len(): usize {
        return _.len_val;
    }

    fn cap(): usize {
        return _.cap_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const T {
        if (_.len_val == 0) {
            let empty: [0]T = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn sliceMut(*_): []T {
        if (_.len_val == 0) {
            let empty: [0]T = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn get(idx: usize): T {
        return unsafe { _.ptr[idx] };
    }

    fn set(*_, idx: usize, val: T) {
        unsafe {
            _.ptr[idx] = val;
        }
    }

    fn ensureCapacity(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        let new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val;
        while (new_cap < needed) {
            new_cap = if (new_cap < 1024) new_cap * 2 else new_cap + (new_cap / 2);
            if (new_cap < needed) new_cap = needed;
        }
        unsafe {
            if (_.cap_val == 0) {
                const buf = bun.handleOom(bun.default_allocator.alloc(T, new_cap));
                _.ptr = buf.ptr;
                _.cap_val = buf.len;
            } else {
                const old_slice = _.ptr[0.._.cap_val];
                const new_buf = bun.handleOom(bun.default_allocator.realloc(old_slice, new_cap));
                _.ptr = new_buf.ptr;
                _.cap_val = new_buf.len;
            }
        }
    }

    fn push(*_, val: T) {
        if (_.len_val == _.cap_val) {
            _.ensureCapacity(_.len_val + 1);
        }
        unsafe {
            _.ptr[_.len_val] = val;
        }
        _.len_val += 1;
    }

    fn appendSlice(*_, items: []const T) {
        if (items.len == 0) return;
        const needed = _.len_val + items.len;
        if (needed > _.cap_val) {
            _.ensureCapacity(needed);
        }
        unsafe {
            @memcpy(_.ptr[_.len_val..needed], items);
        }
        _.len_val = needed;
    }

    fn appendByteAs(*_, b: u8) {
        _.push(@as(T, b));
    }

    fn appendAscii(*_, s: []const u8) {
        if (s.len == 0) return;
        if (comptime T == u8) {
            _.appendSlice(s);
        } else {
            const needed = _.len_val + s.len;
            if (needed > _.cap_val) {
                _.ensureCapacity(needed);
            }
            let i: usize = 0;
            while (i < s.len) : (i += 1) {
                unsafe {
                    _.ptr[_.len_val + i] = @as(T, s[i]);
                }
            }
            _.len_val = needed;
        }
    }

    fn pop(*_): T? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        return unsafe { _.ptr[_.len_val] };
    }

    fn clear(*_) {
        _.len_val = 0;
    }

    fn truncate(*_, new_len: usize) {
        if (new_len < _.len_val) {
            _.len_val = new_len;
        }
    }

    fn resize(*_, new_len: usize, fill_val: T) {
        if (new_len > _.len_val) {
            _.ensureCapacity(new_len);
            unsafe {
                @memset(_.ptr[_.len_val..new_len], fill_val);
            }
        }
        _.len_val = new_len;
    }

    fn reverse(*_) {
        if (_.len_val <= 1) return;
        let lo: usize = 0;
        let hi: usize = _.len_val - 1;
        while (lo < hi) {
            unsafe {
                const tmp = _.ptr[lo];
                _.ptr[lo] = _.ptr[hi];
                _.ptr[hi] = tmp;
            }
            lo += 1;
            hi -= 1;
        }
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                bun.default_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Dual-encoding text slice view (Latin-1 or UTF-16 code units).
pub union(enum) CodeUnits {
    latin1: []const u8,
    utf16: []const u16,

    fn len(): usize {
        return switch (_) {
            .latin1 s => s.len,
            .utf16 s => s.len,
        };
    }

    fn isEmpty(): bool {
        return _.len() == 0;
    }

    fn isLatin1(): bool {
        return switch (_) {
            .latin1 => true,
            .utf16 => false,
        };
    }

    fn at(idx: usize): u16 {
        return switch (_) {
            .latin1 s => @as(u16, s[idx]),
            .utf16 s => s[idx],
        };
    }

    fn sub(lo: usize, hi: usize): CodeUnits {
        return switch (_) {
            .latin1 s => CodeUnits{ latin1: s[lo..hi] },
            .utf16 s => CodeUnits{ utf16: s[lo..hi] },
        };
    }
}

pub fn isSameUnits(a: CodeUnits, b: CodeUnits): bool {
    const n = a.len();
    if (n != b.len()) return false;
    switch (a) {
        .latin1 sa => {
            switch (b) {
                .latin1 sb => return std.mem.eql(u8, sa, sb),
                .utf16 sb => {
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        if (@as(u16, sa[i]) != sb[i]) return false;
                    }
                    return true;
                },
            }
        },
        .utf16 sa => {
            switch (b) {
                .latin1 sb => {
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        if (sa[i] != @as(u16, sb[i])) return false;
                    }
                    return true;
                },
                .utf16 sb => return std.mem.eql(u16, sa, sb),
            }
        },
    }
}

pub fn commonPrefixUnits(a: CodeUnits, b: CodeUnits): usize {
    const n = @min(a.len(), b.len());
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (a.at(i) != b.at(i)) return i;
    }
    return n;
}

pub fn commonSuffixUnits(a: CodeUnits, b: CodeUnits): usize {
    const na = a.len();
    const nb = b.len();
    const n = @min(na, nb);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (a.at(na - 1 - i) != b.at(nb - 1 - i)) return i;
    }
    return n;
}

pub fn indexOfByte(s: CodeUnits, start: usize, needle: u8): usize? {
    const n = s.len();
    if (start >= n) return null;
    switch (s) {
        .latin1 b => {
            if (rel := std.mem.indexOfScalar(u8, b[start..n], needle)) {
                return start + rel;
            }
            return null;
        },
        .utf16 u => {
            const target = @as(u16, needle);
            if (rel := std.mem.indexOfScalar(u16, u[start..n], target)) {
                return start + rel;
            }
            return null;
        },
    }
}

pub fn lastIndexOfByte(s: CodeUnits, end: usize, needle: u8): usize? {
    if (end == 0) return null;
    switch (s) {
        .latin1 b => return std.mem.lastIndexOfScalar(u8, b[0..end], needle),
        .utf16 u => return std.mem.lastIndexOfScalar(u16, u[0..end], @as(u16, needle)),
    }
}
