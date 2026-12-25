// Source: bun-v1.5.0 src/ptr/cell_ext.rs
import bun from "bun";

/// Single-threaded cell with take / put-back / read helpers (`Cell<T>` + `CellExt<T>`).
/// - `withTaken(*_, ...)`: swaps in `default_val`, passes exclusive `*T!` to `f`, writes back.
/// - `read(*_, ...)`: borrows taken value read-only (`*const T!`) and ends with `putBack`.
/// - `putBack(*_, value)`: overwrites after `take()` without drop glue on the temporary default.
pub struct Cell<T> {
    inner: T,

    static fn init(value: T): Cell<T> {
        return Cell<T>{ inner: value };
    }

    fn get(): T { return _.inner; }
    fn set(*_, value: T) { _.inner = value; }

    fn replace(*_, value: T): T {
        const prev = _.inner;
        _.inner = value;
        return prev;
    }

    fn take(*_, default_val: T): T {
        return _.replace(default_val);
    }

    /// `set` after a `take()`, without drop glue on what was stored meanwhile.
    fn putBack(*_, value: T) {
        _.inner = value;
    }

    fn asPtr(*_): *T! {
        return unsafe { &_.inner };
    }

    /// Holds `default_val` while `f` mutates the taken value, then writes it back.
    fn withTaken(*_, default_val: T, comptime R: type, f: *const fn (*T!) R): R {
        let taken = _.take(default_val);
        const result = f(unsafe { &taken });
        _.set(taken);
        return result;
    }

    /// As `withTaken`, but borrows read-only and ends with `putBack`.
    fn read(*_, default_val: T, comptime R: type, f: *const fn (*const T!) R): R {
        const taken = _.take(default_val);
        const result = f(unsafe { &taken });
        _.putBack(taken);
        return result;
    }
}

/// Optional-value cell (`Cell<Option<T>>` + `OptionCellExt`).
/// Checks presence with a single load instead of copying a large `T` out and back.
pub struct OptionCell<T> {
    inner: T? = null,

    static fn init(value: T?): OptionCell<T> {
        return OptionCell<T>{ inner: value };
    }

    static fn none(): OptionCell<T> {
        return OptionCell<T>{ inner: null };
    }

    /// One load, where `withTaken` copies a large `T` out and back.
    fn isSome(): bool { return _.inner != null; }
    fn isNone(): bool { return !_.isSome(); }
    fn set(*_, value: T?) { _.inner = value; }

    fn take(*_): T? {
        const prev = _.inner;
        _.inner = null;
        return prev;
    }

    fn putBack(*_, value: T?) {
        _.inner = value;
    }
}

/// Cell holding an optional ref-counted pointer (`Cell<Option<RefPtr<T>>>` + `RefPtrCellExt<T>`).
/// `T` must provide an intrusive `ref(*_)` method.
pub struct RefPtrCell<T> {
    ptr: (*T!)? = null,

    static fn init(raw_ptr: (*T!)?): RefPtrCell<T> {
        return RefPtrCell<T>{ ptr: raw_ptr };
    }

    static fn none(): RefPtrCell<T> {
        return RefPtrCell<T>{ ptr: null };
    }

    fn isSome(): bool { return _.ptr != null; }
    fn isNone(): bool { return _.ptr == null; }
    fn set(*_, raw_ptr: (*T!)?) { _.ptr = raw_ptr; }

    fn take(*_): (*T!)? {
        const prev = _.ptr;
        _.ptr = null;
        return prev;
    }

    fn putBack(*_, raw_ptr: (*T!)?) {
        _.ptr = raw_ptr;
    }

    /// Increment ref-count and return a cloned handle without removing the stored pointer.
    fn cloned(): (*T!)? {
        if (p := _.ptr) {
            // SAFETY: the cell holds a live ref to `*p`.
            unsafe { p.ref(); }
            return p;
        }
        return null;
    }
}

/// Owned growable buffer cell that reads and mutates in place without the
/// copies and drop glue of `withTaken` (`Cell<Vec<T>>` + `VecCellExt<T>`).
pub struct VecCell<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): VecCell<T> {
        return VecCell<T>{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn capacity(): usize { return _.cap_val; }

    fn slice(): []const T {
        if (_.len_val == 0) {
            let empty_buf: [0]T = undefined;
            return empty_buf[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    /// Cold reservation path (mirrors `reserve_vec`).
    fn reserve(*_, additional: usize) {
        const needed = _.len_val + additional;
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

    /// Write `values` directly into spare capacity, reserving only when needed.
    fn extendFromSlice(*_, values: []const T) {
        if (values.len == 0) return;
        const spare = _.cap_val - _.len_val;
        if (values.len > spare) {
            _.reserve(values.len);
        }
        const next_len = _.len_val + values.len;
        // SAFETY: capacity >= next_len and `values` covers the newly written slots.
        unsafe { @memcpy(_.ptr[_.len_val..next_len], values); }
        _.len_val = next_len;
    }

    /// Clear all elements while retaining allocated capacity.
    fn clear(*_) {
        _.len_val = 0;
    }

    /// Deterministic RAII destructor releasing backing storage.
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}
