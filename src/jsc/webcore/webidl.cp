// Source: bun-v1.5.0 src/jsc/webcore/webidl.rs | Eco: bun-only

//! Shared WebIDL sequence/record/pair-list helpers (<https://webidl.spec.whatwg.org>).

pub type JsGlobalObject = *!?;
pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JSObject = *!?;
pub type Callable = *!?;
pub type Identifier = *!?;

pub const MAX_JS_LENGTH: usize = 0x7FFF_FFFF;

pub enum StringType: u8 {
    Dom = 0,
    Usv = 1,
    Byte = 2,
}

pub enum IterationKind: u8 {
    Keys = 0,
    Values = 1,
    Entries = 2,
}

/// Owned UTF-8/UTF-16 string handle with deterministic `~init()` release.
pub struct OwnedString {
    ptr: ([*]u8)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    is_16bit: bool = false,

    static fn init(): OwnedString { return OwnedString{}; }

    static fn fromBytes(bytes: []const u8, is_16bit: bool): OwnedString {
        if (bytes.len == 0) return OwnedString{ is_16bit: is_16bit };
        const buf = unsafe { std.heap.c_allocator.alloc(u8, bytes.len) catch @panic("OOM") };
        unsafe { @memcpy(buf, bytes); }
        return OwnedString{ ptr: buf.ptr, len_val: bytes.len, cap_val: bytes.len, is_16bit: is_16bit };
    }

    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }

    fn isLatin1(): bool { return !_.is_16bit; }

    fn deinit(*_) {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

/// Owned `(name, value)` WebIDL pair with deterministic `~init()` release.
pub struct Pair {
    name: OwnedString = OwnedString.init(),
    value: OwnedString = OwnedString.init(),

    static fn init(move name: OwnedString, move value: OwnedString): Pair {
        return Pair{ name: move name, value: move value };
    }

    fn deinit(*_) {
        _.name.deinit();
        _.value.deinit();
    }

    ~init() { _.deinit(); }
}

/// Generic RAII vector mirroring `WTF::Vector<T>` growth (`tryMakeRoom` / `tryPush` / `removeAll`).
pub struct WebIdlVec<T> {
    ptr: ([*]T)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): WebIdlVec<T> { return WebIdlVec<T>{}; }
    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn isEmpty(): bool { return _.len_val == 0; }

    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }

    /// Grows capacity following `WTF::Vector<T>` policy (starts at 4..16, then 1.5x up to `i32::MAX / @sizeOf(T)`).
    fn tryMakeRoom(*_): bool {
        if (_.len_val < _.cap_val) return true;
        const elem_sz = @max(@sizeOf(T), 1);
        const max_cap = MAX_JS_LENGTH / elem_sz;
        let new_cap: usize = 0;
        if (_.len_val < 16) {
            new_cap = @min(@max(_.len_val * 2, 4), 16);
        } else {
            new_cap = @min(_.len_val + _.len_val / 2, max_cap);
        }
        if (new_cap <= _.len_val) return false;
        const buf = unsafe { std.heap.c_allocator.alloc(T, new_cap) catch return false };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
        return true;
    }

    /// Fails where `WTF::Vector<T>` would exceed maximum length or OOM.
    fn tryPush(*_, item: T): bool {
        const elem_sz = @max(@sizeOf(T), 1);
        if (_.len_val >= MAX_JS_LENGTH / elem_sz) return false;
        if (!_.tryMakeRoom()) return false;
        if (p := _.ptr) {
            let mp = p;
            unsafe { mp[_.len_val] = item; }
            _.len_val += 1;
            return true;
        }
        return false;
    }

    fn removeAt(*_, idx: usize): T {
        let s = _.sliceMut();
        const removed = s[idx];
        let i = idx;
        while (i + 1 < _.len_val) : (i += 1) {
            s[i] = s[i + 1];
        }
        _.len_val -= 1;
        return removed;
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            if (_.cap_val > 0) unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
        }
        _.ptr = null;
        _.len_val = 0;
        _.cap_val = 0;
    }

    ~init() { _.deinit(); }
}

/// Bounds iteration on an unbounded JS sequence so it cannot allocate past `i32::MAX`.
pub struct Room {
    remaining: usize,

    static fn forElementsOf(elem_size: usize): Room {
        return Room{ remaining: MAX_JS_LENGTH / @max(elem_size, 1) };
    }

    fn take(*_): bool {
        if (_.remaining == 0) return false;
        _.remaining -= 1;
        return true;
    }
}

/// Compares two `OwnedString` values lexicographically by UTF-16 code units.
pub fn cmpCodeUnits(a: OwnedString, b: OwnedString): i32 {
    const sa = a.slice();
    const sb = b.slice();
    const la = if (a.is_16bit) sa.len / 2 else sa.len;
    const lb = if (b.is_16bit) sb.len / 2 else sb.len;
    const n = @min(la, lb);
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const ca: u16 = if (a.is_16bit)
            @as(u16, sa[i * 2]) | (@as(u16, sa[i * 2 + 1]) << 8)
        else
            sa[i];
        const cb: u16 = if (b.is_16bit)
            @as(u16, sb[i * 2]) | (@as(u16, sb[i * 2 + 1]) << 8)
        else
            sb[i];
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (la < lb) return -1;
    if (la > lb) return 1;
    return 0;
}

/// Stable insertion/merge sort of `pairs` by `name` code units.
pub fn sortPairsByName(pairs: []Pair) {
    if (pairs.len <= 1) return;
    let i: usize = 1;
    while (i < pairs.len) : (i += 1) {
        const key = pairs[i];
        let j = i;
        while (j > 0 && cmpCodeUnits(pairs[j - 1].name, key.name) > 0) : (j -= 1) {
            pairs[j] = pairs[j - 1];
        }
        pairs[j] = key;
    }
}

/// Hooks connecting WebIDL conversion & iteration to JSC runtime bindings.
pub struct WebIdlHooks {
    throw_type_error: *const fn (JsGlobalObject, [*]const u8, usize),
    throw_invalid_arg_type: *const fn (JsGlobalObject, [*]const u8, usize),
    is_symbol: *const fn (JsLocal): bool,
    is_callable: *const fn (JsLocal): bool,
    call_in_loop: *const fn (JsGlobalObject, Callable, JsLocal, JsLocal, JsLocal, JSObject): bool,
    create_object_with_room: *const fn (JsHeap, usize): JSObject,
    put_to_string_tag: *const fn (JSObject, JsHeap, [*]const u8, usize),
    create_array: *const fn (JsHeap, usize): JSObject,
    array_push: *const fn (JSObject, JsHeap, JsLocal): bool,
    put_by_identifier: *const fn (JSObject, JsHeap, Identifier, JsLocal): bool,
}

/// Narrows `s` according to WebIDL `StringType` (`Dom` passthrough, `Usv` well-formed, `Byte` Latin-1 only).
pub fn narrowString(kind: StringType, move s: OwnedString): OwnedString? {
    if (kind == .Byte && !s.isLatin1()) return null;
    return move s;
}

/// Implements WebIDL `forEach(callback, thisArg)` over a `[name, value]` producer.
pub fn forEach(
    global: JsGlobalObject,
    heap: JsHeap,
    list: JSObject,
    callback: JsLocal,
    this_arg: JsLocal,
    ctx: *!?,
    next_fn: *const fn (*!?, JsHeap, *JsLocal, *JsLocal): bool,
    hooks: WebIdlHooks,
): bool {
    if (!unsafe { hooks.is_callable(callback) }) {
        const msg = "Cannot call callback on a non-function";
        unsafe { hooks.throw_invalid_arg_type(global, msg.ptr, msg.len); }
        return false;
    }
    let name: JsLocal = null;
    let value: JsLocal = null;
    while (unsafe { next_fn(ctx, heap, &name, &value) }) {
        if (!unsafe { hooks.call_in_loop(global, callback, this_arg, value, name, list) }) {
            return false;
        }
    }
    return true;
}

/// Entry describing a single grouped property key during `groupByName`.
pub struct NameGroup {
    ident: Identifier = null,
    addr: usize = 0,
    first: usize = 0,
    last: usize = 0,
    count: usize = 0,
}

pub struct GroupedValue {
    val: JsLocal = null,
    next_idx: usize = 0,
}

/// Groups `(ident, addr, value)` entries into a JS object with `@@toStringTag` where duplicate keys become arrays.
pub fn groupByName(
    heap: JsHeap,
    to_string_tag: []const u8,
    idents: []const Identifier,
    addrs: []const usize,
    vals: []const JsLocal,
    hooks: WebIdlHooks,
): *!? {
    const n = @min(idents.len, @min(addrs.len, vals.len));
    let groups = WebIdlVec<NameGroup>.init();
    let values = WebIdlVec<GroupedValue>.init();

    let i: usize = 0;
    while (i < n) : (i += 1) {
        if (!values.tryPush(GroupedValue{ val: vals[i], next_idx: 0 })) return null;
        const addr = addrs[i];
        let found: usize? = null;
        const gs = groups.slice();
        let g: usize = 0;
        while (g < gs.len) : (g += 1) {
            if (gs[g].addr == addr) {
                found = g;
                break;
            }
        }
        if (gi := found) {
            let gm = groups.sliceMut();
            let vm = values.sliceMut();
            vm[gm[gi].last].next_idx = i;
            gm[gi].last = i;
            gm[gi].count += 1;
        } else {
            if (!groups.tryPush(NameGroup{ ident: idents[i], addr: addr, first: i, last: i, count: 1 })) return null;
        }
    }

    const obj = unsafe { hooks.create_object_with_room(heap, groups.len() + 1) };
    unsafe { hooks.put_to_string_tag(obj, heap, to_string_tag.ptr, to_string_tag.len); }
    const vs = values.slice();
    for (grp of groups.slice()) {
        let js_val: JsLocal = null;
        if (grp.count == 1) {
            js_val = vs[grp.first].val;
        } else {
            const arr = unsafe { hooks.create_array(heap, grp.count) };
            let idx = grp.first;
            let k: usize = 0;
            while (k < grp.count) : (k += 1) {
                if (!unsafe { hooks.array_push(arr, heap, vs[idx].val) }) return null;
                idx = vs[idx].next_idx;
            }
            js_val = arr;
        }
        if (!unsafe { hooks.put_by_identifier(obj, heap, grp.ident, js_val) }) return null;
    }
    return obj;
}
