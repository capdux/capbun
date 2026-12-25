// Source: bun-v1.5.0 src/jsc/bindgen/reg_exp.rs | Eco: bun-only

//! JSC `RegExp` (compiled pattern cell) and `RegExpObject` bindings.

pub type JSValue = i64;
pub type JSGlobalObject = *!?;
pub type JsHeap = *!?;
pub type JSString = *!?;
pub type RegExpObject = *!?;
pub type WTFString = *!?;

pub err RegExpError {
    PendingException,
}

/// RegExp compilation flag bits matching `crate::regular_expression::Flags`.
pub enum RegExpFlag: u8 {
    HasIndices = 1 << 0,
    Global = 1 << 1,
    IgnoreCase = 1 << 2,
    Multiline = 1 << 3,
    DotAll = 1 << 4,
    Unicode = 1 << 5,
    UnicodeSets = 1 << 6,
    Sticky = 1 << 7,
}

/// Latin-1 or UTF-16 encoded input slice passed to `JSC::RegExp`.
@c pub struct EncodedSlice {
    ptr: *const void!,
    len: usize,
    is_utf16: bool,
}

/// Start and end offsets (in code units) of a single capture group. Negative start means unmatched.
@c pub struct CapturePair {
    start: i32,
    end: i32,
}

pub @c {
    fn JSC__JsHeap__globalObject(heap: JsHeap): JSGlobalObject;
    fn JSC__JSGlobalObject__hasPendingException(global: JSGlobalObject): bool;
    fn JSC__JSValue__isEmpty(value: JSValue): bool;

    fn JSC__RegExp__create(global: JSGlobalObject, pattern: *const WTFString!, flags: u8): JSValue;
    fn JSC__RegExp__test(
        reg_exp: JSValue,
        global: JSGlobalObject,
        input: *const EncodedSlice!,
    ): bool;
    fn JSC__RegExp__exec(
        reg_exp: JSValue,
        global: JSGlobalObject,
        input: *const EncodedSlice!,
        count: *u32!,
    ): (*const CapturePair!)?;

    fn JSC__RegExpObject__pattern(object: RegExpObject): WTFString;
    fn JSC__RegExpObject__flags(object: RegExpObject, flags: *[16]u8!): usize;
    fn JSC__RegExpObject__copy(object: RegExpObject, heap: JsHeap): RegExpObject;
    fn JSC__RegExpObject__tryCreate(
        heap: JsHeap,
        pattern: JSString,
        flags: JSString,
    ): RegExpObject;

    fn Bun__Captures__alloc(count: usize): (*CapturePair!)?;
    fn Bun__Captures__free(ptr: (*CapturePair!)?, cap: usize);
}

/// Inline small-vector (8 inline pairs) of capture group offsets, with deterministic RAII `~init()`.
pub struct Captures {
    inline_buf: [8]CapturePair = undefined,
    heap_ptr: ([*]CapturePair!)? = null,
    heap_cap: usize = 0,
    count: usize = 0,

    static fn init(): Captures {
        return Captures{
            inline_buf: undefined,
            heap_ptr: null,
            heap_cap: 0,
            count: 0,
        };
    }

    fn len(): usize {
        return _.count;
    }

    fn isEmpty(): bool {
        return _.count == 0;
    }

    fn slice(): []const CapturePair {
        if (p := _.heap_ptr) {
            return unsafe { p[0.._.count] };
        }
        return _.inline_buf[0.._.count];
    }

    fn clear(*_) {
        _.count = 0;
    }

    fn ensureCapacity(*_, needed: usize) {
        const cur_cap = if (_.heap_ptr != null) _.heap_cap else 8;
        if (needed <= cur_cap) return;
        let new_cap = cur_cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const raw = unsafe { Bun__Captures__alloc(new_cap) };
        if (raw == null) @panic("Out of memory growing Captures");
        let dst: [*]CapturePair! = unsafe { @ptrCast(raw.?) };
        let i: usize = 0;
        if (old := _.heap_ptr) {
            while (i < _.count) : (i += 1) {
                unsafe { dst[i] = old[i]; }
            }
            unsafe { Bun__Captures__free(@ptrCast(old), _.heap_cap); }
        } else {
            while (i < _.count) : (i += 1) {
                unsafe { dst[i] = _.inline_buf[i]; }
            }
        }
        _.heap_ptr = dst;
        _.heap_cap = new_cap;
    }

    fn extendFromRaw(*_, groups: [*]const CapturePair!, add_count: usize) {
        if (add_count == 0) return;
        const needed = _.count + add_count;
        _.ensureCapacity(needed);
        let i: usize = 0;
        if (_.heap_ptr != null) {
            let p = _.heap_ptr.?;
            while (i < add_count) : (i += 1) {
                unsafe { p[_.count + i] = groups[i]; }
            }
        } else {
            while (i < add_count) : (i += 1) {
                _.inline_buf[_.count + i] = unsafe { groups[i] };
            }
        }
        _.count = needed;
    }

    ~init() {
        if (p := _.heap_ptr) {
            unsafe { Bun__Captures__free(@ptrCast(p), _.heap_cap); }
            _.heap_ptr = null;
            _.heap_cap = 0;
        }
        _.count = 0;
    }
}

/// A `JSC::RegExp`, the compiled pattern behind a `RegExp` object, held by a host call.
pub struct JsRegExp {
    raw: JSValue,

    /// `null` if `pattern` is not valid.
    static fn create(heap: JsHeap, pattern: *const WTFString!, flags: []const RegExpFlag): JsRegExp? {
        let mask: u8 = 0;
        for (flag of flags) {
            mask |= @intFromEnum(flag);
        }
        const global = unsafe { JSC__JsHeap__globalObject(heap) };
        const reg_exp = unsafe { JSC__RegExp__create(global, pattern, mask) };
        if (unsafe { JSC__JSValue__isEmpty(reg_exp) }) return null;
        return JsRegExp{ raw: reg_exp };
    }

    /// Whether it matches, with code that records no groups. `input` is Latin-1 or UTF-16.
    fn testMatch(heap: JsHeap, input: EncodedSlice): bool ! RegExpError {
        const global = unsafe { JSC__JsHeap__globalObject(heap) };
        const matched = unsafe { JSC__RegExp__test(_.raw, global, &input) };
        if (unsafe { JSC__JSGlobalObject__hasPendingException(global) }) {
            return error.PendingException;
        }
        return matched;
    }

    /// Whether it matches. If so, its groups are appended to `captures`.
    fn exec(
        heap: JsHeap,
        input: EncodedSlice,
        captures: (*Captures)?,
    ): bool ! RegExpError {
        const global = unsafe { JSC__JsHeap__globalObject(heap) };
        let count: u32 = 0;
        const groups = unsafe { JSC__RegExp__exec(_.raw, global, &input, &count) };
        if (unsafe { JSC__JSGlobalObject__hasPendingException(global) }) {
            return error.PendingException;
        }
        if (groups == null) return false;
        if (cap := captures) {
            const raw_ptr: [*]const CapturePair! = unsafe { @ptrCast(groups.?) };
            cap.extendFromRaw(raw_ptr, count as usize);
        }
        return true;
    }
}

/// Handle to a `JSC::RegExpObject`.
pub struct JsRegExpObject {
    raw: RegExpObject,

    /// `null` if either `pat` or `flg` is not valid.
    static fn tryCreate(heap: JsHeap, pat: JSString, flg: JSString): JsRegExpObject? {
        const obj = unsafe { JSC__RegExpObject__tryCreate(heap, pat, flg) };
        if (obj == null) return null;
        return JsRegExpObject{ raw: obj };
    }

    /// Pattern as it was written.
    fn pattern(): WTFString {
        return unsafe { JSC__RegExpObject__pattern(_.raw) };
    }

    /// Writes flag letters into `letters` and returns the populated slice.
    fn flags(letters: *[16]u8): []const u8 {
        const count = unsafe { JSC__RegExpObject__flags(_.raw, unsafe { &letters.* }) };
        return letters[0..count];
    }

    /// Returns a new `RegExpObject` with the same pattern and flags.
    fn copy(heap: JsHeap): JsRegExpObject {
        return JsRegExpObject{
            raw: unsafe { JSC__RegExpObject__copy(_.raw, heap) },
        };
    }
}
