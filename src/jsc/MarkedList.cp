// Source: bun-v1.5.0 src/jsc/MarkedList.rs | Eco: bun-only

//! Stack-allocated GC-traced `Bun::MarkedList` with deterministic `~init()` destruction.

pub type JSValue = i64;
pub type VM = *!?;
pub type RawMarkedListPtr = *!?;

pub const JSVALUE_ZERO: JSValue = 0;
/// Room for a `Bun::MarkedList` on the stack (`[usize; 21]`).
pub const MARKED_LIST_STORAGE_WORDS: usize = 21;

pub err MarkedListError {
    AllocError,
}

@c pub struct FfiJSValueSlice {
    ptr: ([*]const JSValue)? = null,
    len: usize = 0,
}

pub @c {
    fn Bun__MarkedList__construct(local: RawMarkedListPtr, vm: VM);
    fn Bun__MarkedList__destroy(list: RawMarkedListPtr);
    fn Bun__MarkedList__push(list: RawMarkedListPtr, value: JSValue);
    fn Bun__MarkedList__tryPush(list: RawMarkedListPtr, value: JSValue): bool;
    fn Bun__MarkedList__pushEmpty(list: RawMarkedListPtr, count: usize);
    fn Bun__MarkedList__size(list: RawMarkedListPtr): usize;
    fn Bun__MarkedList__data(list: RawMarkedListPtr): ([*]JSValue)?;
    fn Bun__MarkedList__truncate(list: RawMarkedListPtr, length: usize);
}

/// Non-owning handle to a live stack-pinned `Bun::MarkedList`.
pub struct MarkedList {
    raw: RawMarkedListPtr = null,

    fn asSlice(): []const JSValue {
        const size = unsafe { Bun__MarkedList__size(_.raw) };
        if (size == 0) return [];
        const data_opt = unsafe { Bun__MarkedList__data(_.raw) };
        if (data := data_opt) {
            return unsafe { data[0..size] };
        }
        return [];
    }

    fn push(value: JSValue) {
        unsafe { Bun__MarkedList__push(_.raw, value); }
    }

    /// Leaves an empty slot for `set`.
    fn pushEmpty() {
        unsafe { Bun__MarkedList__push(_.raw, JSVALUE_ZERO); }
    }

    fn pushEmptySlots(count: usize) {
        unsafe { Bun__MarkedList__pushEmpty(_.raw, count); }
    }

    fn len(): usize {
        return unsafe { Bun__MarkedList__size(_.raw) };
    }

    fn get(index: usize): JSValue? {
        const items = _.asSlice();
        if (index >= items.len) return null;
        const value = items[index];
        if (value == JSVALUE_ZERO) return null;
        return value;
    }

    fn set(index: usize, value: JSValue) {
        const size = _.len();
        std.debug.assert(index < size);
        const data_opt = unsafe { Bun__MarkedList__data(_.raw) };
        if (data_opt != null) {
            let data = data_opt.?;
            unsafe { data[index] = value; }
        }
    }

    fn truncate(length: usize) {
        unsafe { Bun__MarkedList__truncate(_.raw, length); }
    }

    fn position(address: usize): usize? {
        const items = _.asSlice();
        let i: usize = 0;
        while (i < items.len) : (i += 1) {
            const encoded: usize = @bitCast(items[i]);
            if (encoded == address) return i;
        }
        return null;
    }

    fn rawHandle(): RawMarkedListPtr {
        return _.raw;
    }
}

/// A `MarkedList` view without empty slots (corresponding to `MarkedValues<'l, 'a>`).
pub struct MarkedValues {
    list: MarkedList = MarkedList{},

    fn push(value: JSValue) {
        _.list.push(value);
    }

    fn tryPush(value: JSValue): void!MarkedListError {
        const ok = unsafe { Bun__MarkedList__tryPush(_.list.raw, value) };
        if (!ok) return error.AllocError;
    }

    fn len(): usize {
        return _.list.len();
    }

    fn get(index: usize): JSValue? {
        return _.list.get(index);
    }

    fn truncate(length: usize) {
        _.list.truncate(length);
    }

    /// Appends `padding` empty slots, passes `&items[start..]` to `callback`,
    /// and truncates the list back to `start`.
    fn take(
        start: usize,
        padding: usize,
        ctx: *!?,
        callback: *const fn (*!?, FfiJSValueSlice),
    ) {
        let i: usize = 0;
        while (i < padding) : (i += 1) {
            _.list.pushEmpty();
        }
        const all = _.list.asSlice();
        const tail = if (start <= all.len) all[start..] else all[all.len..];
        const ffi_slice = FfiJSValueSlice{
            ptr: if (tail.len == 0) null else tail.ptr,
            len: tail.len,
        };
        unsafe { callback(ctx, ffi_slice); }
        _.truncate(start);
    }
}

/// Stack-pinned RAII storage for `Bun::MarkedList`.
/// Must be initialized in-place via `initInPlace(*_, vm)` so its stack address never moves
/// while scanned by the garbage collector; `~init()` deterministically destroys it.
pub struct MarkedListScope {
    storage: [MARKED_LIST_STORAGE_WORDS]usize = undefined,
    initialized: bool = false,

    fn initInPlace(*_, vm: VM): MarkedList {
        const raw: RawMarkedListPtr = unsafe { @ptrCast(&_.storage) };
        unsafe { Bun__MarkedList__construct(raw, vm); }
        _.initialized = true;
        return MarkedList{ raw: raw };
    }

    fn initValuesInPlace(*_, vm: VM): MarkedValues {
        const list = _.initInPlace(vm);
        return MarkedValues{ list: list };
    }

    ~init() {
        if (_.initialized) {
            const raw: RawMarkedListPtr = unsafe { @ptrCast(&_.storage) };
            unsafe { Bun__MarkedList__destroy(raw); }
            _.initialized = false;
        }
    }
}
