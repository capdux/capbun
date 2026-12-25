// Source: bun-v1.5.0 src/runtime/server/node_http_headers.rs | Eco: bun-only

//! `req.headers` and `req.rawHeaders` of a `node:http` server.

pub type JsHeap = *!?;
pub type JsLocal = *!?;
pub type JSObject = *!?;
pub type JSFinalObject = *!?;
pub type JSArray = *!?;
pub type JSString = *!?;
pub type HeaderShape = *!?;
pub type IdentifierHandle = *!?;
pub type RememberedSlot = *!?;
pub type WTFStringHandle = *!?;

pub const MAX_REMEMBERED_LENGTH: usize = 256;
pub const HTTP_HEADER_NAME_COUNT: usize = 128;
pub const HEADER_SENTINEL_NONE: u16 = 0xFFFF;
pub const SLOT_NONE: u8 = 0xFF;

pub err NodeHttpHeadersError {
    PendingException,
    OutOfMemory,
}

pub struct Field {
    name: []const u8 = "",
    value: []const u8 = "",
}

pub struct FieldIter {
    rest: []const u8,

    fn next(*_): Field? {
        if (_.rest.len < 8) {
            return null;
        }
        const name_len = usize(readU32Ne(_.rest[0..4]));
        const value_len = usize(readU32Ne(_.rest[4..8]));
        const after_hdr = _.rest[8..];
        if (name_len + value_len > after_hdr.len) {
            return null;
        }
        const name = after_hdr[0..name_len];
        const value = after_hdr[name_len..(name_len + value_len)];
        _.rest = after_hdr[(name_len + value_len)..];
        return Field{ name: name, value: value };
    }
}

/// Small-buffer-optimized byte vector (256 inline bytes, heap spillover) with deterministic RAII cleanup.
struct SmallByteBuf {
    inline_buf: [256]u8 = [0; 256],
    heap_ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 256,

    static fn empty(): SmallByteBuf {
        return SmallByteBuf{
            inline_buf: [0; 256],
            heap_ptr: null,
            len: 0,
            cap: 256,
        };
    }

    fn ensureCapacity(*_, extra: usize): bool {
        const needed = _.len + extra;
        if (needed <= _.cap) return true;
        let new_cap = _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        if (hp := _.heap_ptr) {
            const next = unsafe { Bun__NodeHttpHeaders__reallocBytes(hp, _.cap, new_cap) };
            if (next == null) return false;
            _.heap_ptr = next;
            _.cap = new_cap;
            return true;
        }
        const next = unsafe { Bun__NodeHttpHeaders__allocBytes(new_cap) };
        if (next == null) return false;
        let dst = next.?;
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            unsafe { dst[i] = _.inline_buf[i]; }
        }
        _.heap_ptr = dst;
        _.cap = new_cap;
        return true;
    }

    fn pushByte(*_, b: u8) {
        if (!_.ensureCapacity(1)) return;
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            unsafe { hp[_.len] = b; }
        } else {
            _.inline_buf[_.len] = b;
        }
        _.len += 1;
    }

    fn extendSlice(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.ensureCapacity(bytes.len)) return;
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                unsafe { hp[_.len + i] = bytes[i]; }
            }
        } else {
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                _.inline_buf[_.len + i] = bytes[i];
            }
        }
        _.len += bytes.len;
    }

    fn makeAsciiLowercase(*_) {
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const c = unsafe { hp[i] };
                if (c >= 'A' && c <= 'Z') {
                    unsafe { hp[i] = c + 32; }
                }
            }
        } else {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const c = _.inline_buf[i];
                if (c >= 'A' && c <= 'Z') {
                    _.inline_buf[i] = c + 32;
                }
            }
        }
    }

    fn dataPtr(): [*]const u8! {
        if (hp := _.heap_ptr) {
            return hp;
        }
        return unsafe { &_.inline_buf[0] };
    }

    ~init() {
        if (hp := _.heap_ptr) {
            unsafe { Bun__NodeHttpHeaders__freeBytes(hp, _.cap); }
            _.heap_ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

/// Small-buffer-optimized list of optional `HTTPHeaderName` ids (`HEADER_SENTINEL_NONE` for None).
struct KnownNameList {
    inline_buf: [32]u16 = [HEADER_SENTINEL_NONE; 32],
    heap_ptr: ([*]u16!)? = null,
    len: usize = 0,
    cap: usize = 32,

    static fn empty(): KnownNameList {
        return KnownNameList{
            inline_buf: [HEADER_SENTINEL_NONE; 32],
            heap_ptr: null,
            len: 0,
            cap: 32,
        };
    }

    fn push(*_, id: u16) {
        if (_.len == _.cap) {
            const new_cap = _.cap * 2;
            if (hp := _.heap_ptr) {
                const next = unsafe { Bun__NodeHttpHeaders__reallocU16(hp, _.cap, new_cap) };
                if (next == null) return;
                _.heap_ptr = next;
                _.cap = new_cap;
            } else {
                const next = unsafe { Bun__NodeHttpHeaders__allocU16(new_cap) };
                if (next == null) return;
                let dst = next.?;
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = _.inline_buf[i]; }
                }
                _.heap_ptr = dst;
                _.cap = new_cap;
            }
        }
        if (_.heap_ptr != null) {
            let hp = _.heap_ptr.?;
            unsafe { hp[_.len] = id; }
        } else {
            _.inline_buf[_.len] = id;
        }
        _.len += 1;
    }

    fn get(index: usize): u16 {
        if (hp := _.heap_ptr) {
            return unsafe { hp[index] };
        }
        return _.inline_buf[index];
    }

    ~init() {
        if (hp := _.heap_ptr) {
            unsafe { Bun__NodeHttpHeaders__freeU16(hp, _.cap); }
            _.heap_ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

struct SeenNames {
    masks: [4]u64 = [0; 4],

    static fn initEmpty(): SeenNames {
        return SeenNames{ masks: [0; 4] };
    }

    fn isSet(bit: usize): bool {
        const word = bit / 64;
        if (word >= 4) return false;
        const shift = @as(u6, @intCast(bit & 63));
        return (_.masks[word] & (u64(1) << shift)) != 0;
    }

    fn set(*_, bit: usize) {
        const word = bit / 64;
        if (word >= 4) return;
        const shift = @as(u6, @intCast(bit & 63));
        _.masks[word] |= (u64(1) << shift);
    }
}

struct IdentifierGuard {
    handle: IdentifierHandle = null,

    ~init() {
        if (_.handle != null) {
            unsafe { Bun__Identifier__drop(_.handle); }
            _.handle = null;
        }
    }
}

/// For each field the lengths of its name and of its value, the name and the value.
pub struct CapturedHeaders {
    ptr: ([*]u8!)? = null,
    len: usize = 0,
    cap: usize = 0,

    static fn empty(): CapturedHeaders {
        return CapturedHeaders{ ptr: null, len: 0, cap: 0 };
    }

    static fn withCapacity(capacity: usize): CapturedHeaders {
        if (capacity == 0) {
            return CapturedHeaders.empty();
        }
        const p = unsafe { Bun__NodeHttpHeaders__allocBytes(capacity) };
        if (p == null) {
            return CapturedHeaders.empty();
        }
        return CapturedHeaders{ ptr: p, len: 0, cap: capacity };
    }

    fn ensureCapacity(*_, extra: usize): bool {
        const needed = _.len + extra;
        if (needed <= _.cap) return true;
        let new_cap: usize = if (_.cap == 0) 64 else _.cap * 2;
        while (new_cap < needed) {
            new_cap *= 2;
        }
        const next = if (p := _.ptr)
            unsafe { Bun__NodeHttpHeaders__reallocBytes(p, _.cap, new_cap) }
        else
            unsafe { Bun__NodeHttpHeaders__allocBytes(new_cap) };
        if (next == null) return false;
        _.ptr = next;
        _.cap = new_cap;
        return true;
    }

    fn appendBytes(*_, bytes: []const u8) {
        if (bytes.len == 0) return;
        if (!_.ensureCapacity(bytes.len)) return;
        if (_.ptr != null) {
            let p = _.ptr.?;
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                unsafe { p[_.len + i] = bytes[i]; }
            }
            _.len += bytes.len;
        }
    }

    fn push(*_, name: []const u8, value: []const u8) {
        let hdr: [8]u8 = [0; 8];
        writeU32Ne(hdr[0..4], u32(name.len));
        writeU32Ne(hdr[4..8], u32(value.len));
        _.appendBytes(hdr[0..]);
        _.appendBytes(name);
        _.appendBytes(value);
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn asBytes(): []const u8 {
        if (p := _.ptr) {
            if (_.len > 0) {
                return unsafe { p[0.._.len] };
            }
        }
        return "";
    }

    fn fields(): FieldIter {
        return FieldIter{ rest: _.asBytes() };
    }

    fn fieldCount(): usize {
        let count: usize = 0;
        let it = _.fields();
        while (f := it.next()) {
            * = f;
            count += 1;
        }
        return count;
    }

    fn joinedNames(): SmallByteBuf {
        let names = SmallByteBuf.empty();
        let it = _.fields();
        while (f := it.next()) {
            names.extendSlice(f.name);
            // No name contains it.
            names.pushByte(':');
        }
        return names;
    }

    /// Who repeats a header does so in every request, so it is found out before anything is allocated.
    fn findNamesUnlessRepeated(out_names: *KnownNameList): bool {
        let seen = SeenNames.initEmpty();
        let first_others: [8][]const u8 = [""; 8];
        let first_others_len: usize = 0;
        const set_cookie_id = unsafe { Bun__HTTPHeaderName__setCookieId() };

        let it = _.fields();
        while (f := it.next()) {
            const known = unsafe { Bun__HTTPHeaderName__fromBytes(f.name.ptr, f.name.len) };
            if (known != HEADER_SENTINEL_NONE) {
                if (known == set_cookie_id) {
                    return false;
                }
                if (seen.isSet(usize(known))) {
                    return false;
                }
                seen.set(usize(known));
            } else {
                let i: usize = 0;
                while (i < first_others_len) : (i += 1) {
                    if (eqIgnoreAsciiCase(first_others[i], f.name)) {
                        return false;
                    }
                }
                if (first_others_len < 8) {
                    first_others[first_others_len] = f.name;
                    first_others_len += 1;
                }
            }
            out_names.push(known);
        }
        return true;
    }

    /// One property for each field. `null` where `IncomingMessage` makes something else of `rawHeaders`.
    fn toObject(heap: JsHeap): JSObject!NodeHttpHeadersError {
        let names = _.joinedNames();
        const shape = unsafe { Bun__JsHeap__shapeForRequestHeaders(heap, names.dataPtr(), names.len) };
        if (shape != null) {
            const object = unsafe { Bun__HeaderShape__createBlankObject(shape, heap) };
            let slot: usize = 0;
            let it = _.fields();
            while (f := it.next()) {
                const known = unsafe { Bun__HTTPHeaderName__fromBytes(f.name.ptr, f.name.len) };
                const val = if (known != HEADER_SENTINEL_NONE)
                    valueOfKnown(heap, known, f.value)
                else
                    unsafe { Bun__JsHeap__createLatin1String(heap, f.value.ptr, f.value.len) };
                unsafe { Bun__JSFinalObject__setInlineSlot(object, heap, slot, val); }
                slot += 1;
            }
            return unsafe { Bun__JSFinalObject__asSeenUpcast(object) };
        }

        let known_names = KnownNameList.empty();
        if (!_.findNamesUnlessRepeated(*known_names)) {
            const empty_obj: JSObject = null;
            return empty_obj;
        }

        const prototype = unsafe { Bun__JsHeap__objectPrototype(heap) };
        // Requests with different numbers of headers share the structures for their first ones.
        let room = ((known_names.len + 7) / 8) * 8;
        const max_inline = usize(unsafe { Bun__JSObject__maxInlineCapacity() });
        if (room > max_inline) {
            room = max_inline;
        }
        const object = unsafe { Bun__JsHeap__createObjectWithRoomFor(heap, room) };
        const obj_upcast = unsafe { Bun__JSFinalObject__upcast(object) };

        let idx: usize = 0;
        let it = _.fields();
        while (f := it.next()) {
            const known = known_names.get(idx);
            idx += 1;

            let ident = IdentifierGuard{};
            let val: JSString = null;
            if (known != HEADER_SENTINEL_NONE) {
                const js_name = unsafe { Bun__HTTPHeaderName__toJsString(known, heap) };
                ident.handle = unsafe { Bun__JSString__toIdentifier(js_name) };
                val = valueOfKnown(heap, known, f.value);
            } else {
                ident.handle = lowercaseIdentifier(heap, f.name);
                if (unsafe { Bun__Identifier__isIndex(ident.handle) }
                    || unsafe { Bun__JSObject__hasByIdentifier(obj_upcast, heap, ident.handle) })
                {
                    const empty_obj: JSObject = null;
                    return empty_obj;
                }
                val = unsafe { Bun__JsHeap__createLatin1String(heap, f.value.ptr, f.value.len) };
            }

            if (unsafe { Bun__JSObject__hasDirectByIdentifier(prototype, heap, ident.handle) }) {
                const empty_obj: JSObject = null;
                return empty_obj;
            }
            if (!unsafe { Bun__JSObject__putByIdentifier(obj_upcast, heap, ident.handle, val) }) {
                return error.PendingException;
            }
        }

        unsafe { Bun__JsHeap__rememberShapeForRequestHeaders(heap, names.dataPtr(), names.len, object); }
        return unsafe { Bun__JSFinalObject__asSeenUpcast(object) };
    }

    /// `[name, value, ..]`. It shares the strings that `headers` has.
    fn toArray(heap: JsHeap, headers_val: JsLocal): JSArray!NodeHttpHeadersError {
        let headers_obj = unsafe { Bun__JsLocal__downcastFinalObject(headers_val) };
        if (headers_obj != null && unsafe { Bun__JSFinalObject__hasNoInlineSlots(headers_obj) }) {
            const empty_final: JSFinalObject = null;
            headers_obj = empty_final;
        }

        const count = u32(_.fieldCount()) * 2;
        const array = unsafe { Bun__JsHeap__createArrayOfHolesForStrings(heap, count) };
        if (array == null) {
            return error.PendingException;
        }

        let index: u32 = 0;
        let it = _.fields();
        while (f := it.next()) {
            const known = unsafe { Bun__HTTPHeaderName__fromBytes(f.name.ptr, f.name.len) };
            const lowercase = if (known != HEADER_SENTINEL_NONE)
                unsafe { Bun__HTTPHeaderName__toJsString(known, heap) }
            else
                null;

            let existing_val: JSString = null;
            if (headers_obj != null) {
                let ident = IdentifierGuard{
                    handle: if (lowercase != null)
                        unsafe { Bun__JSString__toIdentifier(lowercase) }
                    else
                        lowercaseIdentifier(heap, f.name),
                };
                existing_val = unsafe {
                    Bun__JSFinalObject__getMatchingString(
                        headers_obj,
                        heap,
                        ident.handle,
                        f.value.ptr,
                        f.value.len,
                    )
                };
            }

            const value_str = if (existing_val != null)
                existing_val
            else if (known != HEADER_SENTINEL_NONE)
                valueOfKnown(heap, known, f.value)
            else
                unsafe { Bun__JsHeap__createLatin1String(heap, f.value.ptr, f.value.len) };

            let name_str: JSString = null;
            if (known != HEADER_SENTINEL_NONE && lowercase != null
                && unsafe { Bun__HTTPHeaderName__equalsLowercase(known, f.name.ptr, f.name.len) })
            {
                name_str = lowercase;
            } else {
                name_str = unsafe { Bun__JsHeap__createLatin1String(heap, f.name.ptr, f.name.len) };
            }

            if (!unsafe { Bun__JSArray__putElementString(array, heap, index, name_str) }) {
                return error.PendingException;
            }
            if (!unsafe { Bun__JSArray__putElementString(array, heap, index + 1, value_str) }) {
                return error.PendingException;
            }
            index += 2;
        }

        return unsafe { Bun__JSArray__asSeen(array) };
    }

    ~init() {
        if (p := _.ptr) {
            unsafe { Bun__NodeHttpHeaders__freeBytes(p, _.cap); }
            _.ptr = null;
            _.len = 0;
            _.cap = 0;
        }
    }
}

pub @c {
    fn Bun__NodeHttpHeaders__allocBytes(cap: usize): ([*]u8!)?;
    fn Bun__NodeHttpHeaders__reallocBytes(ptr: ([*]u8!)?, old_cap: usize, new_cap: usize): ([*]u8!)?;
    fn Bun__NodeHttpHeaders__freeBytes(ptr: ([*]u8!)?, cap: usize);
    fn Bun__NodeHttpHeaders__allocU16(cap: usize): ([*]u16!)?;
    fn Bun__NodeHttpHeaders__reallocU16(ptr: ([*]u16!)?, old_cap: usize, new_cap: usize): ([*]u16!)?;
    fn Bun__NodeHttpHeaders__freeU16(ptr: ([*]u16!)?, cap: usize);

    fn Bun__HTTPHeaderName__fromBytes(ptr: [*]const u8!, len: usize): u16;
    fn Bun__HTTPHeaderName__setCookieId(): u16;
    fn Bun__HTTPHeaderName__toJsString(id: u16, heap: JsHeap): JSString;
    fn Bun__HTTPHeaderName__equalsLowercase(id: u16, ptr: [*]const u8!, len: usize): bool;
    fn Bun__HTTPHeaderName__rememberedSlot(id: u16): RememberedSlot;

    fn Bun__JsHeap__shapeForRequestHeaders(heap: JsHeap, names_ptr: [*]const u8!, names_len: usize): HeaderShape;
    fn Bun__JsHeap__rememberShapeForRequestHeaders(
        heap: JsHeap,
        names_ptr: [*]const u8!,
        names_len: usize,
        obj: JSFinalObject,
    );
    fn Bun__HeaderShape__createBlankObject(shape: HeaderShape, heap: JsHeap): JSFinalObject;
    fn Bun__JsHeap__objectPrototype(heap: JsHeap): JSObject;
    fn Bun__JsHeap__createObjectWithRoomFor(heap: JsHeap, room: usize): JSFinalObject;
    fn Bun__JsHeap__createLatin1String(heap: JsHeap, ptr: [*]const u8!, len: usize): JSString;
    fn Bun__JsHeap__adoptWTFString(heap: JsHeap, s: WTFStringHandle): JSString;
    fn Bun__JsHeap__createArrayOfHolesForStrings(heap: JsHeap, len: u32): JSArray;

    fn Bun__JSObject__maxInlineCapacity(): u32;
    fn Bun__JSFinalObject__setInlineSlot(obj: JSFinalObject, heap: JsHeap, slot: usize, val: JSString);
    fn Bun__JSFinalObject__upcast(obj: JSFinalObject): JSObject;
    fn Bun__JSFinalObject__asSeenUpcast(obj: JSFinalObject): JSObject;
    fn Bun__JsLocal__downcastFinalObject(val: JsLocal): JSFinalObject;
    fn Bun__JSFinalObject__hasNoInlineSlots(obj: JSFinalObject): bool;
    fn Bun__JSFinalObject__getMatchingString(
        obj: JSFinalObject,
        heap: JsHeap,
        ident: IdentifierHandle,
        val_ptr: [*]const u8!,
        val_len: usize,
    ): JSString;

    fn Bun__JSString__toIdentifier(s: JSString): IdentifierHandle;
    fn Bun__Identifier__newLatin1(heap: JsHeap, ptr: [*]const u8!, len: usize): IdentifierHandle;
    fn Bun__Identifier__isIndex(ident: IdentifierHandle): bool;
    fn Bun__Identifier__drop(ident: IdentifierHandle);

    fn Bun__JSObject__hasByIdentifier(obj: JSObject, heap: JsHeap, ident: IdentifierHandle): bool;
    fn Bun__JSObject__hasDirectByIdentifier(obj: JSObject, heap: JsHeap, ident: IdentifierHandle): bool;
    fn Bun__JSObject__putByIdentifier(obj: JSObject, heap: JsHeap, ident: IdentifierHandle, val: JSString): bool;

    fn Bun__JSArray__putElementString(array: JSArray, heap: JsHeap, index: u32, val: JSString): bool;
    fn Bun__JSArray__asSeen(array: JSArray): JSArray;

    fn Bun__RememberedSlot__getOrReplaceLatin1(slot: RememberedSlot, ptr: [*]const u8!, len: usize): WTFStringHandle;
}

fn readU32Ne(bytes: []const u8): u32 {
    return u32(bytes[0])
        | (u32(bytes[1]) << 8)
        | (u32(bytes[2]) << 16)
        | (u32(bytes[3]) << 24);
}

fn writeU32Ne(out: []u8, val: u32) {
    out[0] = u8(val & 0xFF);
    out[1] = u8((val >> 8) & 0xFF);
    out[2] = u8((val >> 16) & 0xFF);
    out[3] = u8((val >> 24) & 0xFF);
}

fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

fn lowercaseIdentifier(heap: JsHeap, name: []const u8): IdentifierHandle {
    let lower = SmallByteBuf.empty();
    lower.extendSlice(name);
    lower.makeAsciiLowercase();
    return unsafe { Bun__Identifier__newLatin1(heap, lower.dataPtr(), lower.len) };
}

fn valueOfKnown(heap: JsHeap, name: u16, value: []const u8): JSString {
    if (value.len > MAX_REMEMBERED_LENGTH) {
        return unsafe { Bun__JsHeap__createLatin1String(heap, value.ptr, value.len) };
    }
    const slot = unsafe { Bun__HTTPHeaderName__rememberedSlot(name) };
    if (slot == null) {
        return unsafe { Bun__JsHeap__createLatin1String(heap, value.ptr, value.len) };
    }
    const wtf_str = unsafe { Bun__RememberedSlot__getOrReplaceLatin1(slot, value.ptr, value.len) };
    return unsafe { Bun__JsHeap__adoptWTFString(heap, wtf_str) };
}
