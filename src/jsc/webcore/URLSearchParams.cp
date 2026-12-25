// Source: bun-v1.5.0 src/jsc/webcore/URLSearchParams.rs | Eco: bun-only

//! <https://url.spec.whatwg.org/#interface-urlsearchparams>

import * as webidl from "./webidl.cp";
import * as inspect from "./inspect.cp";

pub type JsScope = *!?;
pub type JsHeap = *!?;
pub type JsGlobal = *!?;
pub type JsLocal = *!?;
pub type JsObject = *!?;
pub type JsArray = *!?;
pub type JsString = *!?;
pub type JsWrapper = *!?;
pub type JsNewTarget = *!?;
pub type WTFStringHandle = *!?;
pub type IterWrapper = *!?;

pub err SearchParamsError {
    OutOfMemory,
    TypeError,
    JsException,
}

pub enum Refusal: u8 {
    None = 0,
    NoPair = 1,
    TooMany = 2,
}

pub @c {
    fn js_URLSearchParams__create(
        new_target: JsNewTarget,
        cx: JsScope,
        payload: *URLSearchParams!,
        out_wrapper: *JsWrapper!,
    ): bool;
    fn js_URLSearchParams__realm(this_obj: JsWrapper, heap: JsHeap): JsHeap;
    fn js_URLSearchParams__as_value(this_obj: JsWrapper): JsLocal;
    fn js_URLSearchParams__as_class_ref(val: JsLocal): (*const URLSearchParams!)?;
    fn js_URLSearchParams__as_wrapper(val: JsLocal): JsWrapper;
    fn js_URLSearchParams__payload(wrapper: JsWrapper): (*URLSearchParams!)?;
    fn js_URLSearchParams__throw_type_error(heap: JsHeap);

    fn js_URLSearchParamsIterator__create(
        target: JsWrapper,
        heap: JsHeap,
        kind: u8,
    ): IterWrapper;
    fn js_URLSearchParamsIterator__target(this_iter: IterWrapper, heap: JsHeap): JsWrapper;
    fn js_URLSearchParamsIterator__clear_target(this_iter: IterWrapper);

    fn js_USP__is_undefined(val: JsLocal): bool;
    fn js_USP__downcast_object(val: JsLocal): JsObject;
    fn js_USP__has_iterator_method(cx: JsScope, obj: JsObject, out_method: *JsLocal!): bool;
    fn js_USP__to_usv_string(cx: JsScope, val: JsLocal, out_ptr: *([*]const u8!)?!, out_len: *usize!, out_16: *bool!): bool;
    fn js_USP__resolve_js_string(heap: JsHeap, s: JsString, out_ptr: *([*]const u8!)?!, out_len: *usize!, out_16: *bool!): bool;
    fn js_USP__create_string(heap: JsHeap, ptr: *const u8!, len: usize, is_16bit: bool): JsString;
    fn js_USP__create_latin1_string(heap: JsHeap, ptr: *const u8!, len: usize): JsString;
    fn js_USP__create_array_from_strings(realm: JsHeap, ptrs: *const JsLocal!, len: usize, out_arr: *JsArray!): bool;
    fn js_USP__create_pair(realm: JsHeap, name: JsLocal, value: JsLocal, out_pair: *JsLocal!): bool;
    fn js_USP__create_iterator_result(heap: JsHeap, has_value: bool, value: JsLocal): JsObject;
    fn js_USP__for_each_step(
        cx: JsScope,
        this_val: JsLocal,
        callback: JsLocal,
        this_arg: JsLocal,
        value: JsLocal,
        name: JsLocal,
    ): bool;
    fn js_USP__to_json_object(heap: JsHeap, out_obj: *JsObject!): bool;
    fn js_USP__object_set_prop(heap: JsHeap, obj: JsObject, key: JsString, val: JsLocal): bool;
    fn js_USP__convert_sequence_next(
        cx: JsScope,
        obj: JsObject,
        method: JsLocal,
        out_done: *bool!,
        out_valid_pair: *bool!,
        out_k_ptr: *([*]const u8!)?!,
        out_k_len: *usize!,
        out_k_16: *bool!,
        out_v_ptr: *([*]const u8!)?!,
        out_v_len: *usize!,
        out_v_16: *bool!,
    ): bool;
    fn js_USP__convert_record_len(cx: JsScope, record: JsObject, out_len: *usize!): bool;
    fn js_USP__convert_record_at(
        cx: JsScope,
        record: JsObject,
        index: usize,
        out_k_ptr: *([*]const u8!)?!,
        out_k_len: *usize!,
        out_k_16: *bool!,
        out_v_ptr: *([*]const u8!)?!,
        out_v_len: *usize!,
        out_v_16: *bool!,
    ): bool;
    fn js_USP__js_string_to_utf8(s: WTFStringHandle, out_ptr: *([*]const u8!)?!, out_len: *usize!): bool;
    fn js_USP__wtf_from_bytes(ptr: *const u8!, len: usize, is_16bit: bool): WTFStringHandle;
}

/// Owned byte buffer with deterministic `~init()` cleanup.
pub struct ByteBuf {
    ptr: ([*]u8!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): ByteBuf {
        return ByteBuf{};
    }

    fn slice(): []const u8 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return "";
    }

    fn reserve(*_, additional: usize)!SearchParamsError {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        let new_cap = if (_.cap_val == 0) 32 else _.cap_val;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const buf = unsafe { std.heap.c_allocator.alloc(u8, new_cap) catch return error.OutOfMemory };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
    }

    fn appendByte(*_, b: u8)!SearchParamsError {
        if (_.len_val == _.cap_val) _.reserve(1)?;
        unsafe { _.ptr.?[_.len_val] = b; }
        _.len_val += 1;
    }

    fn appendSlice(*_, s: []const u8)!SearchParamsError {
        if (s.len == 0) return;
        _.reserve(s.len)?;
        unsafe { @memcpy(_.ptr.?[_.len_val .. _.len_val + s.len], s); }
        _.len_val += s.len;
    }

    fn deinit(*_) {
        if (p := _.ptr) {
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    ~init() {
        _.deinit();
    }
}

/// Owned list of `webidl.Pair` with deterministic element-wise `~init()` release.
pub struct PairList {
    ptr: ([*]webidl.Pair!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): PairList {
        return PairList{};
    }

    fn len(): usize {
        return _.len_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const webidl.Pair {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }

    fn sliceMut(*_): []webidl.Pair {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]webidl.Pair = undefined;
        return empty[0..0];
    }

    fn reserve(*_, additional: usize)!SearchParamsError {
        const needed = _.len_val + additional;
        if (needed <= _.cap_val) return;
        const max_cap = webidl.MAX_JS_LENGTH / @max(@sizeOf(webidl.Pair), 1);
        if (needed > max_cap) return error.OutOfMemory;
        let new_cap = if (_.cap_val == 0) 4 else _.cap_val;
        while (new_cap < needed) {
            new_cap = @min(new_cap * 2, max_cap);
            if (new_cap < needed && new_cap == max_cap) return error.OutOfMemory;
        }
        const buf = unsafe { std.heap.c_allocator.alloc(webidl.Pair, new_cap) catch return error.OutOfMemory };
        if (old := _.ptr) {
            if (_.len_val > 0) unsafe { @memcpy(buf[0.._.len_val], old[0.._.len_val]); }
            unsafe { std.heap.c_allocator.free(old[0.._.cap_val]); }
        }
        _.ptr = buf.ptr;
        _.cap_val = new_cap;
    }

    fn push(*_, move pair: webidl.Pair)!SearchParamsError {
        if (_.len_val == _.cap_val) _.reserve(1)?;
        unsafe { _.ptr.?[_.len_val] = move pair; }
        _.len_val += 1;
    }

    fn clear(*_) {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.len_val) : (i += 1) {
                unsafe { p[i].deinit(); }
            }
            unsafe { std.heap.c_allocator.free(p[0.._.cap_val]); }
            _.ptr = null;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }

    ~init() {
        _.clear();
    }
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn hexDigit(n: u8): u8 {
    const table = "0123456789ABCDEF";
    return table[n & 0x0f];
}

fn isFormUnescaped(b: u8): bool {
    if ((b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9')) return true;
    return b == '*' || b == '-' || b == '.' || b == '_';
}

fn decodeFormComponent(raw: []const u8): webidl.OwnedString!SearchParamsError {
    let buf = ByteBuf.init();
    buf.reserve(raw.len)?;
    let i: usize = 0;
    while (i < raw.len) {
        const b = raw[i];
        if (b == '+') {
            buf.appendByte(' ')?;
            i += 1;
        } else if (b == '%' && i + 2 < raw.len) {
            const hi = hexVal(raw[i + 1]);
            const lo = hexVal(raw[i + 2]);
            if (hi != null && lo != null) {
                buf.appendByte((hi.? << 4) | lo.?)?;
                i += 3;
            } else {
                buf.appendByte(b)?;
                i += 1;
            }
        } else {
            buf.appendByte(b)?;
            i += 1;
        }
    }
    return webidl.OwnedString.fromBytes(buf.slice(), false);
}

fn encodeFormComponent(out: *ByteBuf, raw: []const u8)!SearchParamsError {
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const b = raw[i];
        if (b == ' ') {
            out.appendByte('+')?;
        } else if (isFormUnescaped(b)) {
            out.appendByte(b)?;
        } else {
            out.appendByte('%')?;
            out.appendByte(hexDigit(b >> 4))?;
            out.appendByte(hexDigit(b & 0x0f))?;
        }
    }
}

/// Parses `application/x-www-form-urlencoded` query string (stripping optional leading `?`).
pub fn parseSearch(search: []const u8): PairList!SearchParamsError {
    let pairs = PairList.init();
    const query = if (search.len > 0 && search[0] == '?') search[1..] else search;
    let start: usize = 0;
    while (start < query.len) {
        let end = start;
        while (end < query.len && query[end] != '&') : (end += 1) {}
        const seg = query[start..end];
        if (seg.len > 0) {
            let eq: usize = 0;
            while (eq < seg.len && seg[eq] != '=') : (eq += 1) {}
            const raw_name = seg[0..eq];
            const raw_val = if (eq < seg.len) seg[eq + 1 ..] else "";
            let name = decodeFormComponent(raw_name)?;
            let val = decodeFormComponent(raw_val)?;
            pairs.push(webidl.Pair.init(move name, move val))?;
        }
        start = if (end < query.len) end + 1 else query.len;
    }
    return pairs;
}

fn eqBytes(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn rawSlice(ptr: ([*]const u8!)?, len: usize): []const u8 {
    if (p := ptr) return unsafe { p[0..len] };
    return "";
}

fn matchesPair(pair: *const webidl.Pair, name: []const u8, value: ([]const u8)?): bool {
    if (!eqBytes(pair.name.slice(), name)) return false;
    if (v := value) {
        return eqBytes(pair.value.slice(), v);
    }
    return true;
}

/// Returns `true`/`false` if matched within budget, or `null` to fall back to sorted comparison.
fn matchInFewSteps(ours: []const webidl.Pair, theirs: []const webidl.Pair): bool? {
    const n = theirs.len;
    let inline_matched: [32]bool = undefined;
    let heap_matched = ByteBuf.init();
    if (n <= 32) {
        let k: usize = 0;
        while (k < n) : (k += 1) inline_matched[k] = false;
    } else {
        heap_matched.reserve(n) catch return null;
        let k: usize = 0;
        while (k < n) : (k += 1) heap_matched.appendByte(0) catch return null;
    }

    let start: usize = 0;
    let steps: usize = 32 * 32 / 2 + 2 * n;
    let i: usize = 0;
    while (i < ours.len) : (i += 1) {
        const target_name = ours[i].name.slice();
        const target_val = ours[i].value.slice();
        let found_rel: usize? = null;
        let j: usize = start;
        while (j < n) : (j += 1) {
            const already = if (n <= 32) inline_matched[j] else (heap_matched.slice()[j] != 0);
            if (!already && matchesPair(&theirs[j], target_name, null)) {
                found_rel = j - start;
                break;
            }
        }
        const rel = found_rel ?? return false;
        if (!eqBytes(target_val, theirs[start + rel].value.slice())) return false;
        if (n <= 32) {
            inline_matched[start + rel] = true;
            while (start < n && inline_matched[start]) : (start += 1) {}
        } else {
            unsafe { heap_matched.ptr.?[start + rel] = 1; }
            while (start < n && heap_matched.slice()[start] != 0) : (start += 1) {}
        }
        if (rel > steps) return null;
        steps -= rel;
    }
    return true;
}

/// Checks whether a UTF-16 byte buffer contains U+FFFD replacement character.
fn hasReplacementChar(s: *const webidl.OwnedString): bool {
    if (s.isLatin1()) return false;
    const bytes = s.slice();
    let i: usize = 0;
    while (i + 1 < bytes.len) : (i += 2) {
        const lo: u16 = bytes[i];
        const hi: u16 = bytes[i + 1];
        const cu: u16 = lo | (hi << 8);
        if (cu == 0xfffd) return true;
    }
    return false;
}

/// Deduplicates repeated keys produced by USV replacement characters, keeping the last value.
fn keepLastValues(pairs: *PairList)!SearchParamsError {
    const s = pairs.sliceMut();
    let unique = PairList.init();
    unique.reserve(s.len)?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const cur_name = s[i].name.slice();
        let existing_idx: usize? = null;
        const u_slice = unique.slice();
        let j: usize = 0;
        while (j < u_slice.len) : (j += 1) {
            if (eqBytes(u_slice[j].name.slice(), cur_name)) {
                existing_idx = j;
                break;
            }
        }
        if (idx := existing_idx) {
            const u_mut = unique.sliceMut();
            u_mut[idx].value.deinit();
            u_mut[idx].value = webidl.OwnedString.fromBytes(s[i].value.slice(), s[i].value.is_16bit);
        } else {
            let nm = webidl.OwnedString.fromBytes(s[i].name.slice(), s[i].name.is_16bit);
            let vl = webidl.OwnedString.fromBytes(s[i].value.slice(), s[i].value.is_16bit);
            unique.push(webidl.Pair.init(move nm, move vl))?;
        }
    }
    pairs.clear();
    pairs.ptr = unique.ptr;
    pairs.len_val = unique.len_val;
    pairs.cap_val = unique.cap_val;
    unique.ptr = null;
    unique.len_val = 0;
    unique.cap_val = 0;
}

fn compareBytesCodeUnitOrder(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a[i] < b[i]) return -1;
        if (a[i] > b[i]) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

/// Stable insertion sort of pairs by name code-unit order.
fn sortPairsByName(items: []webidl.Pair) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        let j: usize = i;
        while (j > 0 && compareBytesCodeUnitOrder(items[j - 1].name.slice(), items[j].name.slice()) > 0) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
            j -= 1;
        }
    }
}

pub struct JsPair {
    name: JsLocal = null,
    value: JsLocal = null,
}

/// WHATWG `URLSearchParams` implementation with deterministic `~init()` RAII cleanup.
pub struct URLSearchParams {
    pairs: PairList = PairList.init(),
    /// The URL whose parameters these are serializes them when it is next read.
    has_changed: bool = false,

    static fn init(): URLSearchParams {
        return URLSearchParams{
            pairs: PairList.init(),
            has_changed: false,
        };
    }

    static fn withPairs(move pairs: PairList): URLSearchParams {
        return URLSearchParams{
            pairs: move pairs,
            has_changed: false,
        };
    }

    static fn fromSearch(search: []const u8): URLSearchParams!SearchParamsError {
        let p = parseSearch(search)?;
        return URLSearchParams.withPairs(move p);
    }

    /// Replaces pairs from `search`. Leaves empty if parsing fails.
    fn setSearch(*_, search: []const u8)!SearchParamsError {
        _.has_changed = false;
        const parsed = parseSearch(search) catch |e| {
            _.pairs.clear();
            return e;
        };
        _.pairs.clear();
        _.pairs = parsed;
    }

    fn serialize(): ByteBuf!SearchParamsError {
        let out = ByteBuf.init();
        const s = _.pairs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (i > 0) out.appendByte('&')?;
            encodeFormComponent(&out, s[i].name.slice())?;
            out.appendByte('=')?;
            encodeFormComponent(&out, s[i].value.slice())?;
        }
        return out;
    }

    fn serializeToVec(): ByteBuf!SearchParamsError {
        return _.serialize();
    }

    fn pairAt(index: usize): (*const webidl.Pair)? {
        const s = _.pairs.slice();
        if (index >= s.len) return null;
        return &s[index];
    }

    fn nameAndValueAt(heap: JsHeap, index: usize): JsPair? {
        const p = _.pairAt(index) ?? return null;
        const nm = p.name.slice();
        const vl = p.value.slice();
        const js_n = unsafe { js_USP__create_string(heap, nm.ptr, nm.len, p.name.is_16bit) };
        const js_v = unsafe { js_USP__create_string(heap, vl.ptr, vl.len, p.value.is_16bit) };
        return JsPair{ name: js_n, value: js_v };
    }

    static fn constructor(cx: JsScope, new_target: JsNewTarget, init_val: JsLocal): JsWrapper!SearchParamsError {
        const heap = unsafe { inspect.js_JsScope__heap(cx) };
        let pairs = PairList.init();
        if (!unsafe { js_USP__is_undefined(init_val) }) {
            const obj = unsafe { js_USP__downcast_object(init_val) };
            if (obj == null) {
                let s_ptr: ([*]const u8!)? = null;
                let s_len: usize = 0;
                let s_16 = false;
                if (!unsafe { js_USP__to_usv_string(cx, init_val, &s_ptr, &s_len, &s_16) }) {
                    return error.JsException;
                }
                const bytes = rawSlice(s_ptr, s_len);
                pairs = parseSearch(bytes)?;
            } else {
                let iter_method: JsLocal = null;
                if (!unsafe { js_USP__has_iterator_method(cx, obj, &iter_method) }) {
                    return error.JsException;
                }
                if (iter_method != null) {
                    let refusal = Refusal.None;
                    const limit = webidl.MAX_JS_LENGTH / @max(@sizeOf(webidl.Pair), 1);
                    while (true) {
                        let done = false;
                        let valid_pair = false;
                        let kp: ([*]const u8!)? = null;
                        let kl: usize = 0;
                        let k16 = false;
                        let vp: ([*]const u8!)? = null;
                        let vl: usize = 0;
                        let v16 = false;
                        if (!unsafe {
                            js_USP__convert_sequence_next(
                                cx, obj, iter_method, &done, &valid_pair,
                                &kp, &kl, &k16, &vp, &vl, &v16,
                            )
                        }) {
                            return error.JsException;
                        }
                        if (done) break;
                        if (refusal != .None) continue;
                        if (!valid_pair) {
                            pairs.clear();
                            refusal = .NoPair;
                        } else if (pairs.len() >= limit) {
                            pairs.clear();
                            refusal = .TooMany;
                        } else {
                            const kb = rawSlice(kp, kl);
                            const vb = rawSlice(vp, vl);
                            let ns = webidl.OwnedString.fromBytes(kb, k16);
                            let vs = webidl.OwnedString.fromBytes(vb, v16);
                            pairs.push(webidl.Pair.init(move ns, move vs)) catch {
                                pairs.clear();
                                refusal = .TooMany;
                            };
                        }
                    }
                    if (refusal == .TooMany) return error.OutOfMemory;
                    if (refusal == .NoPair) {
                        unsafe { js_URLSearchParams__throw_type_error(heap); }
                        return error.TypeError;
                    }
                } else {
                    let count: usize = 0;
                    if (!unsafe { js_USP__convert_record_len(cx, obj, &count) }) return error.JsException;
                    let may_repeat = false;
                    let i: usize = 0;
                    while (i < count) : (i += 1) {
                        let kp: ([*]const u8!)? = null;
                        let kl: usize = 0;
                        let k16 = false;
                        let vp: ([*]const u8!)? = null;
                        let vl: usize = 0;
                        let v16 = false;
                        if (!unsafe { js_USP__convert_record_at(cx, obj, i, &kp, &kl, &k16, &vp, &vl, &v16) }) {
                            return error.JsException;
                        }
                        const kb = rawSlice(kp, kl);
                        const vb = rawSlice(vp, vl);
                        let ns = webidl.OwnedString.fromBytes(kb, k16);
                        if (hasReplacementChar(&ns)) may_repeat = true;
                        let vs = webidl.OwnedString.fromBytes(vb, v16);
                        pairs.push(webidl.Pair.init(move ns, move vs))?;
                    }
                    if (may_repeat) {
                        keepLastValues(&pairs)?;
                    }
                }
            }
        }
        let instance = URLSearchParams.withPairs(move pairs);
        let out_wrapper: JsWrapper = null;
        if (!unsafe { js_URLSearchParams__create(new_target, cx, &instance, &out_wrapper) }) {
            return error.JsException;
        }
        return out_wrapper;
    }

    fn append(*_, move name: webidl.OwnedString, move value: webidl.OwnedString)!SearchParamsError {
        _.pairs.push(webidl.Pair.init(move name, move value))?;
        _.has_changed = true;
    }

    fn delete(*_, heap: JsHeap, name_js: JsString, value_js: JsString?)!SearchParamsError {
        let np: ([*]const u8!)? = null;
        let nl: usize = 0;
        let n16 = false;
        if (!unsafe { js_USP__resolve_js_string(heap, name_js, &np, &nl, &n16) }) return error.JsException;
        const name_bytes = rawSlice(np, nl);

        let val_opt: ([]const u8)? = null;
        if (vj := value_js) {
            let vp: ([*]const u8!)? = null;
            let vl: usize = 0;
            let v16 = false;
            if (!unsafe { js_USP__resolve_js_string(heap, vj, &vp, &vl, &v16) }) return error.JsException;
            val_opt = rawSlice(vp, vl);
        }

        let s = _.pairs.sliceMut();
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < s.len) : (read_idx += 1) {
            if (matchesPair(&s[read_idx], name_bytes, val_opt)) {
                s[read_idx].deinit();
            } else {
                if (write_idx != read_idx) s[write_idx] = s[read_idx];
                write_idx += 1;
            }
        }
        _.pairs.len_val = write_idx;
        _.has_changed = true;
    }

    fn get(heap: JsHeap, name_js: JsString): JsString?!SearchParamsError {
        let np: ([*]const u8!)? = null;
        let nl: usize = 0;
        let n16 = false;
        if (!unsafe { js_USP__resolve_js_string(heap, name_js, &np, &nl, &n16) }) return error.JsException;
        const name_bytes = rawSlice(np, nl);

        const s = _.pairs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (matchesPair(&s[i], name_bytes, null)) {
                const v = s[i].value.slice();
                return unsafe { js_USP__create_string(heap, v.ptr, v.len, s[i].value.is_16bit) };
            }
        }
        return null;
    }

    fn getAll(this_obj: JsWrapper, heap: JsHeap, name_js: JsString): JsArray!SearchParamsError {
        let np: ([*]const u8!)? = null;
        let nl: usize = 0;
        let n16 = false;
        if (!unsafe { js_USP__resolve_js_string(heap, name_js, &np, &nl, &n16) }) return error.JsException;
        const name_bytes = rawSlice(np, nl);

        let matched = webidl.WebIdlVec<JsLocal>.init();
        const s = _.pairs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (matchesPair(&s[i], name_bytes, null)) {
                const v = s[i].value.slice();
                const js_v = unsafe { js_USP__create_string(heap, v.ptr, v.len, s[i].value.is_16bit) };
                if (!matched.tryPush(js_v)) return error.OutOfMemory;
            }
        }
        const realm = unsafe { js_URLSearchParams__realm(this_obj, heap) };
        const arr_s = matched.slice();
        let out_arr: JsArray = null;
        if (!unsafe { js_USP__create_array_from_strings(realm, arr_s.ptr, arr_s.len, &out_arr) }) {
            return error.JsException;
        }
        return out_arr;
    }

    fn has(heap: JsHeap, name_js: JsString, value_js: JsString?): bool!SearchParamsError {
        let np: ([*]const u8!)? = null;
        let nl: usize = 0;
        let n16 = false;
        if (!unsafe { js_USP__resolve_js_string(heap, name_js, &np, &nl, &n16) }) return error.JsException;
        const name_bytes = rawSlice(np, nl);

        let val_opt: ([]const u8)? = null;
        if (vj := value_js) {
            let vp: ([*]const u8!)? = null;
            let vl: usize = 0;
            let v16 = false;
            if (!unsafe { js_USP__resolve_js_string(heap, vj, &vp, &vl, &v16) }) return error.JsException;
            val_opt = rawSlice(vp, vl);
        }

        const s = _.pairs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (matchesPair(&s[i], name_bytes, val_opt)) return true;
        }
        return false;
    }

    fn set(*_, move name: webidl.OwnedString, move value: webidl.OwnedString)!SearchParamsError {
        let s = _.pairs.sliceMut();
        let first_idx: usize? = null;
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (matchesPair(&s[i], name.slice(), null)) {
                first_idx = i;
                break;
            }
        }
        if (first := first_idx) {
            s[first].value.deinit();
            s[first].value = move value;

            let write_idx: usize = first + 1;
            let read_idx: usize = first + 1;
            while (read_idx < s.len) : (read_idx += 1) {
                if (matchesPair(&s[read_idx], name.slice(), null)) {
                    s[read_idx].deinit();
                } else {
                    if (write_idx != read_idx) s[write_idx] = s[read_idx];
                    write_idx += 1;
                }
            }
            _.pairs.len_val = write_idx;
            _.has_changed = true;
        } else {
            return _.append(move name, move value);
        }
    }

    fn sort(*_) {
        sortPairsByName(_.pairs.sliceMut());
        _.has_changed = true;
    }

    fn entries(this_obj: JsWrapper, heap: JsHeap): IterWrapper {
        return URLSearchParamsIterator.create(this_obj, heap, .Entries);
    }

    fn keys(this_obj: JsWrapper, heap: JsHeap): IterWrapper {
        return URLSearchParamsIterator.create(this_obj, heap, .Keys);
    }

    fn values(this_obj: JsWrapper, heap: JsHeap): IterWrapper {
        return URLSearchParamsIterator.create(this_obj, heap, .Values);
    }

    fn forEach(this_obj: JsWrapper, cx: JsScope, callback: JsLocal, this_arg: JsLocal)!SearchParamsError {
        const heap = unsafe { inspect.js_JsScope__heap(cx) };
        const this_val = unsafe { js_URLSearchParams__as_value(this_obj) };
        let idx: usize = 0;
        while (true) : (idx += 1) {
            const pair_opt = _.nameAndValueAt(heap, idx);
            if (pair_opt == null) break;
            const pair = pair_opt.?;
            if (!unsafe { js_USP__for_each_step(cx, this_val, callback, this_arg, pair.value, pair.name) }) {
                return error.JsException;
            }
        }
    }

    fn toJsString(heap: JsHeap): JsString!SearchParamsError {
        const buf = _.serialize()?;
        const s = buf.slice();
        return unsafe { js_USP__create_latin1_string(heap, s.ptr, s.len) };
    }

    fn toJson(heap: JsHeap): JsObject!SearchParamsError {
        let obj: JsObject = null;
        if (!unsafe { js_USP__to_json_object(heap, &obj) }) return error.JsException;
        const s = _.pairs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            const nm = s[i].name.slice();
            const vl = s[i].value.slice();
            const k = unsafe { js_USP__create_string(heap, nm.ptr, nm.len, s[i].name.is_16bit) };
            const v = unsafe { js_USP__create_string(heap, vl.ptr, vl.len, s[i].value.is_16bit) };
            if (!unsafe { js_USP__object_set_prop(heap, obj, k, v) }) return error.JsException;
        }
        return obj;
    }

    fn getSize(): u32 {
        return @intCast(_.pairs.len());
    }

    /// Each name has the same values in the same order.
    fn hasSamePairsAs(other_val: JsLocal): bool {
        const other_ptr = unsafe { js_URLSearchParams__as_class_ref(other_val) } ?? return false;
        const ours_all = _.pairs.slice();
        const theirs_all = unsafe { other_ptr.pairs.slice() };
        if (ours_all.len != theirs_all.len) return false;

        let in_step: usize = 0;
        while (in_step < ours_all.len) : (in_step += 1) {
            if (!matchesPair(&ours_all[in_step], theirs_all[in_step].name.slice(), theirs_all[in_step].value.slice())) {
                break;
            }
        }
        const ours = ours_all[in_step..];
        const theirs = theirs_all[in_step..];
        if (fast := matchInFewSteps(ours, theirs)) return fast;

        let ours_copy = PairList.init();
        let theirs_copy = PairList.init();
        ours_copy.reserve(ours.len) catch return false;
        theirs_copy.reserve(theirs.len) catch return false;
        let i: usize = 0;
        while (i < ours.len) : (i += 1) {
            let n1 = webidl.OwnedString.fromBytes(ours[i].name.slice(), ours[i].name.is_16bit);
            let v1 = webidl.OwnedString.fromBytes(ours[i].value.slice(), ours[i].value.is_16bit);
            ours_copy.push(webidl.Pair.init(move n1, move v1)) catch return false;
            let n2 = webidl.OwnedString.fromBytes(theirs[i].name.slice(), theirs[i].name.is_16bit);
            let v2 = webidl.OwnedString.fromBytes(theirs[i].value.slice(), theirs[i].value.is_16bit);
            theirs_copy.push(webidl.Pair.init(move n2, move v2)) catch return false;
        }
        sortPairsByName(ours_copy.sliceMut());
        sortPairsByName(theirs_copy.sliceMut());
        const os = ours_copy.slice();
        const ts = theirs_copy.slice();
        let k: usize = 0;
        while (k < os.len) : (k += 1) {
            if (!matchesPair(&os[k], ts[k].name.slice(), ts[k].value.slice())) return false;
        }
        return true;
    }

    fn memoryCost(): usize {
        let total: usize = 0;
        const s = _.pairs.slice();
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            total += s[i].name.slice().len + s[i].value.slice().len;
        }
        return total;
    }

    /// As in Node's `lib/internal/url.js`.
    static fn inspectCustom(this_val: JsLocal, cx: JsScope, depth: JsLocal, options: JsLocal): JsLocal!SearchParamsError {
        const wrapper = unsafe { js_URLSearchParams__as_wrapper(this_val) };
        if (wrapper == null) return this_val;
        const heap = unsafe { inspect.js_JsScope__heap(cx) };
        const global = unsafe { inspect.js_JsScope__global(cx) };

        let levels: f64 = 0.0;
        if (!unsafe { inspect.js_JsLocal__to_number(depth, global, &levels) }) return error.JsException;
        const options_obj = unsafe { inspect.js_JsLocal__downcast_object(options) };
        if (levels < 0.0) {
            const label = "[Object]";
            const text = unsafe { js_USP__create_latin1_string(heap, label.ptr, label.len) };
            if (options_obj != null) {
                let stylize_val: JsLocal = null;
                const key = "stylize";
                if (!unsafe { inspect.js_JSObject__get_named(options_obj, cx, key.ptr, key.len, &stylize_val) }) {
                    return error.JsException;
                }
                const stylize = unsafe { inspect.js_JsLocal__as_callable(stylize_val) };
                if (stylize != null) {
                    const style_str = "special";
                    const style = unsafe { js_USP__create_latin1_string(heap, style_str.ptr, style_str.len) };
                    const args: [2]JsLocal = [text, style];
                    let styled: JsLocal = null;
                    if (!unsafe { inspect.js_JsLocal__call(stylize, cx, options, &args[0], 2, &styled) }) {
                        return error.JsException;
                    }
                    return styled;
                }
            }
            return text;
        }

        let inspect_fn: JsLocal = null;
        if (!unsafe { inspect.js_JsScope__util_inspect_function(cx, &inspect_fn) }) return error.JsException;
        const params_ptr = unsafe { js_URLSearchParams__payload(wrapper) } ?? return this_val;

        let break_length: f64 = 128.0;
        if (options_obj != null) {
            let bl_val: JsLocal = null;
            const bl_key = "breakLength";
            if (!unsafe { inspect.js_JSObject__get_named(options_obj, cx, bl_key.ptr, bl_key.len, &bl_val) }) {
                return error.JsException;
            }
            let bl_num: f64 = 0.0;
            if (unsafe { inspect.js_JsLocal__to_number(bl_val, global, &bl_num) }) {
                break_length = bl_num;
            }
        }

        let lines = webidl.WebIdlVec<webidl.OwnedString>.init();
        let total_len: usize = 0;
        let idx: usize = 0;
        while (true) : (idx += 1) {
            const p = unsafe { params_ptr.pairAt(idx) } ?? break;
            const nm = p.name.slice();
            const vl = p.value.slice();
            const js_n = unsafe { js_USP__create_string(heap, nm.ptr, nm.len, p.name.is_16bit) };
            const js_v = unsafe { js_USP__create_string(heap, vl.ptr, vl.len, p.value.is_16bit) };

            const args_n: [2]JsLocal = [js_n, options];
            let res_n: JsLocal = null;
            if (!unsafe { inspect.js_JsLocal__call(inspect_fn, cx, inspect.js_JsLocal__undefined(), &args_n[0], 2, &res_n) }) {
                return error.JsException;
            }
            let wtf_n: WTFStringHandle = null;
            if (!unsafe { inspect.js_JsLocal__to_wtf_string(res_n, cx, &wtf_n) }) return error.JsException;
            defer unsafe { inspect.Bun__WTFString__deref(wtf_n); }

            const args_v: [2]JsLocal = [js_v, options];
            let res_v: JsLocal = null;
            if (!unsafe { inspect.js_JsLocal__call(inspect_fn, cx, inspect.js_JsLocal__undefined(), &args_v[0], 2, &res_v) }) {
                return error.JsException;
            }
            let wtf_v: WTFStringHandle = null;
            if (!unsafe { inspect.js_JsLocal__to_wtf_string(res_v, cx, &wtf_v) }) return error.JsException;
            defer unsafe { inspect.Bun__WTFString__deref(wtf_v); }

            let np: ([*]const u8!)? = null;
            let nl: usize = 0;
            * = unsafe { js_USP__js_string_to_utf8(wtf_n, &np, &nl) };
            let vp: ([*]const u8!)? = null;
            let vl2: usize = 0;
            * = unsafe { js_USP__js_string_to_utf8(wtf_v, &vp, &vl2) };

            let line_buf = ByteBuf.init();
            if (p1 := np) line_buf.appendSlice(unsafe { p1[0..nl] })?;
            line_buf.appendSlice(" => ")?;
            if (p2 := vp) line_buf.appendSlice(unsafe { p2[0..vl2] })?;

            total_len += lengthWithoutColors(line_buf.slice());
            let owned_line = webidl.OwnedString.fromBytes(line_buf.slice(), false);
            if (!lines.tryPush(move owned_line)) return error.OutOfMemory;
        }
        if (lines.len() > 1) {
            total_len += (lines.len() - 1) * 2;
        }

        let out = ByteBuf.init();
        out.appendSlice("URLSearchParams")?;
        const ls = lines.slice();
        if (ls.len == 0) {
            out.appendSlice(" {}")?;
        } else {
            const multiline = @as(f64, @floatFromInt(total_len)) > break_length;
            out.appendSlice(if (multiline) " {\n  " else " { ")?;
            let i: usize = 0;
            while (i < ls.len) : (i += 1) {
                if (i > 0) out.appendSlice(if (multiline) ",\n  " else ", ")?;
                out.appendSlice(ls[i].slice())?;
            }
            out.appendSlice(" }")?;
        }

        // Release owned strings inside `lines`.
        const lmut = lines.sliceMut();
        let di: usize = 0;
        while (di < lmut.len) : (di += 1) {
            lmut[di].deinit();
        }

        const final_s = out.slice();
        return unsafe { js_USP__create_latin1_string(heap, final_s.ptr, final_s.len) };
    }

    ~init() {
        _.pairs.clear();
    }
}

/// Computes visual string length ignoring ANSI CSI escape sequences (`\x1b[...<alpha>`).
pub fn lengthWithoutColors(text: []const u8): usize {
    let length: usize = 0;
    let pos: usize = 0;
    while (pos < text.len) {
        if (text[pos] == 0x1b) {
            if (pos + 1 < text.len && text[pos + 1] == '[') {
                pos += 2;
                while (pos < text.len) {
                    const c = text[pos];
                    pos += 1;
                    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) break;
                }
            } else {
                length += 1;
                pos += 1;
            }
        } else {
            length += 1;
            pos += 1;
        }
    }
    return length;
}

/// Iterator over a `URLSearchParams` instance (`keys`, `values`, `entries`).
pub struct URLSearchParamsIterator {
    kind: webidl.IterationKind = .Entries,
    index: usize = 0,

    static fn create(target: JsWrapper, heap: JsHeap, kind: webidl.IterationKind): IterWrapper {
        return unsafe { js_URLSearchParamsIterator__create(target, heap, @intFromEnum(kind)) };
    }

    fn next(*_, this_iter: IterWrapper, heap: JsHeap): JsObject!SearchParamsError {
        const target = unsafe { js_URLSearchParamsIterator__target(this_iter, heap) };
        if (target == null) {
            return unsafe { js_USP__create_iterator_result(heap, false, null) };
        }
        const params = unsafe { js_URLSearchParams__payload(target) } ?? {
            return unsafe { js_USP__create_iterator_result(heap, false, null) };
        };
        const idx = _.index;
        _.index += 1;

        let has_value = false;
        let value: JsLocal = null;
        if (_.kind == .Keys) {
            if (p := unsafe { params.pairAt(idx) }) {
                const nm = p.name.slice();
                value = unsafe { js_USP__create_string(heap, nm.ptr, nm.len, p.name.is_16bit) };
                has_value = true;
            }
        } else if (_.kind == .Values) {
            if (p := unsafe { params.pairAt(idx) }) {
                const vl = p.value.slice();
                value = unsafe { js_USP__create_string(heap, vl.ptr, vl.len, p.value.is_16bit) };
                has_value = true;
            }
        } else {
            if (pair := unsafe { params.nameAndValueAt(heap, idx) }) {
                const realm = unsafe { js_URLSearchParams__realm(target, heap) };
                if (!unsafe { js_USP__create_pair(realm, pair.name, pair.value, &value) }) {
                    return error.JsException;
                }
                has_value = true;
            }
        }

        if (!has_value) {
            unsafe { js_URLSearchParamsIterator__clear_target(this_iter); }
        }
        return unsafe { js_USP__create_iterator_result(heap, has_value, value) };
    }
}
