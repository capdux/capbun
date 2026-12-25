// Source: bun-v1.5.0 src/sema/hir/trimmable.rs | Eco: standalone

pub struct IndexRange {
    start: usize,
    end: usize,
    fn len(): usize { return _.end - _.start; }
}

pub enum FixedOwner: u8 { Empty, Owned, Lent, Trimmed }

pub struct RunBuf {
    ptr: ([*]Run)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const Run {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        let empty: [0]Run = undefined; return empty[0..0];
    }
    fn push(*_, item: Run) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(Run, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn last_mut(*_): (*Run)? {
        if (_.len == 0) return null;
        if (p := _.ptr) return unsafe { &p[_.len - 1] };
        return null;
    }
    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

/// Consecutive items that are kept.
pub struct Run {
    start: u32,
    end: u32,
    offset: u32,

    fn indexes(): IndexRange { return IndexRange{ start: _.start as usize, end: _.end as usize }; }

    /// Returns the runs of `true`.
    static fn all_in(is_kept: []const bool): RunBuf {
        let runs = RunBuf{};
        let offset: u32 = 0;
        let idx: usize = 0;
        while (idx < is_kept.len) : (idx += 1) {
            if (!is_kept[idx]) continue;
            const index = idx as u32;
            if (last := runs.last_mut()) {
                if (last.end == index) { last.end += 1; offset += 1; continue; }
            }
            runs.push(Run{ start: index, end: index + 1, offset: offset });
            offset += 1;
        }
        return runs;
    }

    /// Returns how many items are kept in front of the one at `index`, if kept.
    static fn find(runs: []const Run, index: usize): usize? {
        let lo: usize = 0;
        let hi: usize = runs.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if ((runs[mid].end as usize) <= index) lo = mid + 1; else hi = mid;
        }
        if (lo >= runs.len) return null;
        const run = runs[lo];
        const start = run.start as usize;
        if (index < start) return null;
        return (run.offset as usize) + (index - start);
    }
}

pub struct Fixed<T> {
    first: ([*]T)? = null,
    len: usize = 0,
    owner: FixedOwner = .Empty,

    static fn empty(): Fixed<T> { return Fixed<T>{ first: null, len: 0, owner: .Empty }; }
    static fn from_slice(slice: []T, owner: FixedOwner): Fixed<T> {
        if (slice.len == 0) return Fixed<T>{ first: null, len: 0, owner: owner };
        return Fixed<T>{ first: slice.ptr, len: slice.len, owner: owner };
    }
    fn as_slice(): []const T {
        if (_.len > 0) { if (ptr := _.first) return unsafe { ptr[0.._.len] }; }
        let empty_buf: [0]T = undefined; return empty_buf[0..0];
    }
    fn as_slice_mut(*_): []T {
        if (_.len > 0) { if (ptr := _.first) return unsafe { ptr[0.._.len] }; }
        let empty_buf: [0]T = undefined; return empty_buf[0..0];
    }
    fn get(index: usize): (*const T)? {
        if (index >= _.len) return null;
        if (ptr := _.first) return unsafe { &ptr[index] };
        return null;
    }
    fn get_mut(*_, index: usize): (*T)? {
        if (index >= _.len) return null;
        if (ptr := _.first) return unsafe { &ptr[index] };
        return null;
    }
    fn is_empty(): bool { return _.len == 0; }
}

pub struct Trimmed<T> {
    len: usize,
    runs: []const Run,
    kept: []const T,
    whole_ctx: *!? = null,
    whole_fn: *const fn (*!?) []const T,
    fn whole(): []const T { return _.whole_fn(_.whole_ctx); }
}

/// A trimmed list answers like the whole one; reading an omitted item or viewing as a slice re-parses via `whole_fn`.
pub struct Trimmable<T> {
    inner: Fixed<T> = Fixed<T>.empty(),

    static fn empty(): Trimmable<T> { return Trimmable<T>{ inner: Fixed<T>.empty() }; }
    static fn from_fixed(src: Fixed<T>): Trimmable<T> { return Trimmable<T>{ inner: src }; }

    fn trimmed(): (*const Trimmed<T>)? {
        if (_.inner.owner != .Trimmed) return null;
        if (ptr := _.inner.first) return unsafe { @as(*const Trimmed<T>, @ptrCast(ptr)) };
        return null;
    }
    fn len(): usize {
        if (t := _.trimmed()) return t.len;
        return _.inner.len;
    }
    fn is_empty(): bool { return _.len() == 0; }
    fn get(index: usize): (*const T)? {
        if (v := _.inner.get(index)) return v;
        if (_.inner.owner == .Trimmed) return _.get_if_trimmed(index);
        return null;
    }
    fn item(index: usize): (*const T)? { return _.get(index); }

    fn get_if_trimmed(index: usize): (*const T)? {
        const trimmed_ref = _.trimmed() ?? return null;
        if (index >= trimmed_ref.len) return null;
        if (at := Run.find(trimmed_ref.runs, index)) {
            const kp = trimmed_ref.kept.ptr;
            return unsafe { &kp[at] };
        }
        const fp = trimmed_ref.whole_fn(trimmed_ref.whole_ctx).ptr;
        return unsafe { &fp[index] };
    }
    fn index_trimmed(index: usize): *const T {
        if (v := _.get_if_trimmed(index)) return v;
        @panic("Trimmable index out of bounds");
    }
    fn index_at(index: usize): *const T {
        if (v := _.inner.get(index)) return v;
        return _.index_trimmed(index);
    }
    fn index_mut(*_, index: usize): *T {
        if (v := _.inner.get_mut(index)) return v;
        @panic("Trimmable mutable index out of bounds");
    }
    fn whole(): []const T {
        if (tr := _.trimmed()) return tr.whole_fn(tr.whole_ctx);
        return _.inner.as_slice();
    }
    fn as_slice(): []const T {
        if (_.inner.owner == .Trimmed) return _.whole();
        return _.inner.as_slice();
    }
    fn as_slice_mut(*_): []T {
        std.debug.assert(_.trimmed() == null);
        return _.inner.as_slice_mut();
    }
    fn slice_range(range: IndexRange): []const T { return _.as_slice()[range.start..range.end]; }

    /// The addresses that it takes up in its file's `ListBlock`.
    fn room_in_block(): IndexRange? {
        if (_.inner.owner != .Lent || _.inner.is_empty()) return null;
        const ptr = _.inner.first ?? return null;
        const start = unsafe { @intFromPtr(ptr) };
        return IndexRange{ start: start, end: start + _.inner.len * @sizeOf(T) };
    }

    /// Stops reading `room_in_block`, if it has any. `whole_fn` returns the items the list has now.
    fn trim(*_, runs: []const Run, whole_ctx: *!?, whole_fn: *const fn (*!?) []const T) {
        if (_.room_in_block() == null) return;
        let total: usize = 0;
        for (run of runs) total += run.indexes().len();
        const src = _.inner.as_slice();
        unsafe {
            let kept = std.heap.c_allocator.alloc(T, total) catch @panic("OOM");
            let write_pos: usize = 0;
            for (run of runs) {
                const r = run.indexes();
                const n = r.len();
                @memcpy(kept[write_pos..write_pos + n], src[r.start..r.end]);
                write_pos += n;
            }
            const val = Trimmed<T>{ len: _.inner.len, runs: runs, kept: kept, whole_ctx: whole_ctx, whole_fn: whole_fn };
            comptime {
                if (@alignOf(T) > @alignOf(@TypeOf(val))) @compileError("alignOf(T) must not exceed alignOf(Trimmed<T>)");
            }
            const ptr = std.heap.c_allocator.create(@TypeOf(val)) catch @panic("OOM");
            ptr.* = val;
            _.inner = Fixed<T>{ first: @as([*]T, @ptrCast(ptr)), len: 0, owner: .Trimmed };
        }
    }

    ~init() {
        if (_.inner.owner == .Trimmed) {
            if (t := _.trimmed()) {
                unsafe {
                    if (t.kept.len > 0) std.heap.c_allocator.free(t.kept);
                    std.heap.c_allocator.destroy(@constCast(t));
                }
            }
            _.inner = Fixed<T>.empty();
        }
    }
}
