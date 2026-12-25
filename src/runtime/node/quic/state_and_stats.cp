// Source: bun-v1.5.0 src/runtime/node/quic/state_and_stats.rs | Eco: bun-only

//! State and stats in one `ArrayBuffer`, like Node's `AliasedStruct` (node/src/aliased_struct.h).

pub type JSGlobalObject = *!?;
pub type JSValue = i64;
pub type JSCArrayBufferPtr = *!?;
pub type ArrayBufferDataPtr = *!?;

pub err QuicStateError {
    JsException,
}

pub @c {
    fn Bun__JSCArrayBuffer__createUndetachable(
        global: JSGlobalObject,
        byte_len: usize,
        out_buf: *JSCArrayBufferPtr!,
        out_ptr: *ArrayBufferDataPtr!,
    ): bool;
    fn Bun__JSCArrayBuffer__toJS(buf: JSCArrayBufferPtr, global: JSGlobalObject): JSValue;
    fn Bun__JSCArrayBuffer__deref(buf: JSCArrayBufferPtr);
    fn Bun__JSValue__put(
        handle: JSValue,
        global: JSGlobalObject,
        key_ptr: [*]const u8!,
        key_len: usize,
        value: JSValue,
    );
    fn Bun__JSValue__jsNumber(n: f64): JSValue;
}

/// Transparent 64-bit counter stored inside the shared `ArrayBuffer`.
@c pub struct QuicStat {
    value: u64 = 0,

    fn get(): u64 {
        return _.value;
    }

    fn set(*_, val: u64) {
        _.value = val;
    }

    fn add(*_, delta: u64) {
        _.value +%= delta;
    }
}

fn putProp(global: JSGlobalObject, handle: JSValue, key: []const u8, value: JSValue) {
    unsafe {
        Bun__JSValue__put(handle, global, key.ptr, key.len, value);
    }
}

/// Shared C-ABI layout containing handle `state` followed by `N` `QuicStat` counters.
pub fn StateAndStats(comptime S: type, comptime N: usize): type {
    return extern struct {
        state: S,
        stats: [N]QuicStat,

        fn getState(): S {
            return _.state;
        }

        fn setState(*_, s: S) {
            _.state = s;
        }

        fn stat(*_, index: usize): *QuicStat {
            return &_.stats[index];
        }

        fn addStat(*_, index: usize, delta: u64) {
            _.stats[index].add(delta);
        }

        static fn statsByteOffset(): usize {
            return @offsetOf(@This(), "stats");
        }
    };
}

/// The `state` and `stats` of a handle: an undetachable `ArrayBuffer` that the JS layer
/// reads and writes in place. Owns a reference released deterministically in `~init()`.
pub fn StateAndStatsBuffer(comptime S: type, comptime N: usize): type {
    if (@sizeOf(S) % 8 != 0 || @alignOf(S) > 8) {
        @compileError("StateAndStats state type must be a multiple of 8 bytes and <= 8-byte aligned");
    }
    const Layout = StateAndStats(S, N);
    return struct {
        contents: (*Layout!)? = null,
        buffer: JSCArrayBufferPtr = null,

        static fn create(global: JSGlobalObject): @This()!QuicStateError {
            let buf: JSCArrayBufferPtr = null;
            let raw_ptr: ArrayBufferDataPtr = null;
            const ok = unsafe {
                Bun__JSCArrayBuffer__createUndetachable(global, @sizeOf(Layout), &buf, &raw_ptr)
            };
            if (!ok || buf == null || raw_ptr == null) {
                if (buf != null) {
                    unsafe { Bun__JSCArrayBuffer__deref(buf); }
                }
                return error.JsException;
            }
            const typed: *Layout! = unsafe { @ptrCast(@alignCast(raw_ptr.?)) };
            return @This(){
                contents: typed,
                buffer: buf,
            };
        }

        fn exposeOn(global: JSGlobalObject, handle: JSValue) {
            const js_buf = unsafe { Bun__JSCArrayBuffer__toJS(_.buffer, global) };
            putProp(global, handle, "state", js_buf);
            putProp(global, handle, "stats", js_buf);
            const zero = unsafe { Bun__JSValue__jsNumber(0.0) };
            putProp(global, handle, "stateByteOffset", zero);
            const offset_f = @as(f64, @floatFromInt(Layout.statsByteOffset()));
            const stats_offset = unsafe { Bun__JSValue__jsNumber(offset_f) };
            putProp(global, handle, "statsByteOffset", stats_offset);
        }

        /// Borrow the backing `StateAndStats` layout (valid while this buffer is alive).
        fn dataPtr(): *Layout! {
            return _.contents.?;
        }

        ~init() {
            if (_.buffer != null) {
                const b = _.buffer;
                _.buffer = null;
                _.contents = null;
                unsafe { Bun__JSCArrayBuffer__deref(b); }
            }
        }
    };
}
