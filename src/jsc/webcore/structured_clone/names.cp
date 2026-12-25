// Source: bun-v1.5.0 src/jsc/webcore/structured_clone/names.rs | Eco: bun-only

//! Property name table and inline/pooled storage for structured clone serialization.

pub type JSValue = i64;
pub type JsHeap = *!?;
pub type JsScope = *!?;
pub type JSObject = *!?;
pub type JSFinalObject = *!?;
pub type JSCompiledObject = *!?;
pub type OrdinaryElements = *!?;
pub type MarkedList = *!?;
pub type WTFString = *!?;
pub type WTFStringImpl = *!?;
pub type PropertyNameArray = *!?;

pub err NamesError {
    Thrown,
    TerminationTaken,
    OutOfMemory,
}

pub enum TextEncoding: u8 {
    Latin1 = 0,
    Utf16 = 1,
}

pub enum SparseIndices: u8 {
    Enumerable = 0,
    All = 1,
}

pub enum OtherProperties: u8 {
    Skip = 0,
    Include = 1,
}

/// Byte slice with its character encoding.
pub struct Text {
    bytes: []const u8,
    encoding: TextEncoding,

    static fn init(bytes: []const u8, encoding: TextEncoding): Text {
        return Text{ bytes: bytes, encoding: encoding };
    }
}

/// Short Latin-1 name packed as a little-endian `u128` together with its length.
pub struct ShortLatin1 {
    packed_val: u128,
    length: usize,
}

/// Half-open `[start, end)` range of entry indices in `Names`.
pub struct RangeU32 {
    start: u32,
    end: u32,
}

/// Descriptor for an own property returned by JSC slot/field enumeration.
@c pub struct OwnProperty {
    name: WTFStringImpl,
    slot: i32,
}

pub @c {
    fn Bun__WTFStringImpl__byteSlice(impl_ptr: WTFStringImpl, out_len: *usize!): (*const u8!)?;
    fn Bun__WTFStringImpl__is8Bit(impl_ptr: WTFStringImpl): bool;
    fn Bun__WTFStringImpl__hash(impl_ptr: WTFStringImpl): u32;
    fn Bun__WTFString__fromImpl(impl_ptr: WTFStringImpl): WTFString;
    fn Bun__WTFString__byteSlice(s: WTFString, out_len: *usize!): (*const u8!)?;
    fn Bun__WTFString__release(s: WTFString);

    fn JSC__PropertyNameArray__len(arr: PropertyNameArray): usize;
    fn JSC__PropertyNameArray__at(arr: PropertyNameArray, index: usize): WTFStringImpl;
    fn JSC__PropertyNameArray__release(arr: PropertyNameArray);

    fn JSC__JSFinalObject__withEnumerableSlots(
        object: JSFinalObject,
        heap: JsHeap,
        ctx: *!?,
        cb: *const fn (*!?, [*]const OwnProperty!, usize),
        out_err: *u8!,
    ): bool;
    fn JSC__JSCompiledObject__withEnumerableFields(
        object: JSCompiledObject,
        heap: JsHeap,
        values: MarkedList,
        other: u8,
        ctx: *!?,
        cb: *const fn (*!?, [*]const OwnProperty!, usize),
        out_found: *bool!,
        out_err: *u8!,
    ): bool;
    fn JSC__JSObject__ownEnumerableNames(
        object: JSObject,
        cx: JsScope,
        out_err: *u8!,
    ): PropertyNameArray;
    fn JSC__JSObject__getOwnByImpl(
        object: JSObject,
        cx: JsScope,
        atom: WTFStringImpl,
        out_has: *bool!,
        out_err: *u8!,
    ): JSValue;
    fn JSC__JSObject__getOwnText(
        object: JSObject,
        cx: JsScope,
        bytes_ptr: [*]const u8!,
        bytes_len: usize,
        encoding: u8,
        out_has: *bool!,
        out_err: *u8!,
    ): JSValue;

    fn JSC__JSFinalObject__asOrdinaryElements(object: JSFinalObject): OrdinaryElements;
    fn JSC__OrdinaryElements__endOfDenseElements(object: OrdinaryElements): u32;
    fn JSC__OrdinaryElements__directElementIsEmpty(object: OrdinaryElements, index: u32): bool;
    fn JSC__OrdinaryElements__appendSparseIndices(
        object: OrdinaryElements,
        which: u8,
        ctx: *!?,
        push_cb: *const fn (*!?, u32),
        out_err: *u8!,
    ): bool;

    fn Bun__NamesBuf__alloc(size: usize, align_val: usize): *!?;
    fn Bun__NamesBuf__free(ptr: *!?, size: usize, align_val: usize);
}

fn mapErrCode(code: u8): NamesError {
    if (code == 2) return error.TerminationTaken;
    if (code == 3) return error.OutOfMemory;
    return error.Thrown;
}

/// Packs up to 16 bytes into a little-endian `u128` (zero-padded).
pub fn packBytes(bytes: []const u8): u128 {
    let buf: [16]u8 = [0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0];
    let i: usize = 0;
    const n = if (bytes.len < 16) bytes.len else 16;
    while (i < n) : (i += 1) {
        buf[i] = bytes[i];
    }
    return std.mem.readInt(u128, &buf, .little);
}

fn implBytes(impl_ptr: WTFStringImpl): []const u8 {
    let len: usize = 0;
    const ptr = unsafe { Bun__WTFStringImpl__byteSlice(impl_ptr, &len) };
    if (ptr == null || len == 0) return "";
    const raw: [*]const u8! = unsafe { @ptrCast(ptr.?) };
    return unsafe { raw[0..len] };
}

fn stringBytes(s: WTFString): []const u8 {
    let len: usize = 0;
    const ptr = unsafe { Bun__WTFString__byteSlice(s, &len) };
    if (ptr == null || len == 0) return "";
    const raw: [*]const u8! = unsafe { @ptrCast(ptr.?) };
    return unsafe { raw[0..len] };
}

fn encodingOf(impl_ptr: WTFStringImpl): TextEncoding {
    if (unsafe { Bun__WTFStringImpl__is8Bit(impl_ptr) }) return .Latin1;
    return .Utf16;
}

/// A single property name entry stored inline (<= 16 bytes), in `characters`, or in `long`.
pub struct Name {
    /// The characters and zeros. If they do not fit, where they start in `characters`, or the index in `long`.
    place: [16]u8,
    /// `0xFF` (`u8::MAX`) if it is in `long`.
    byte_length: u8,
    encoding: TextEncoding,
    hash: u32,
    /// As `OwnProperty::slot`.
    slot: i32,
    /// For whoever reads the list. Starts as `0xFFFF_FFFF`.
    note: u32,

    /// What `pack` makes of it, and its length.
    fn shortLatin1(): ShortLatin1? {
        if (_.encoding == .Latin1 && _.byte_length <= 16) {
            const p = _.place;
            return ShortLatin1{
                packed_val: std.mem.readInt(u128, &p, .little),
                length: _.byte_length as usize,
            };
        }
        return null;
    }

    fn isLong(): bool {
        return _.byte_length == 255;
    }
}

/// The lengths of the lists in `Names`.
pub struct Mark {
    entries: u32,
    indices: u32,
    characters: u32,
    long: u32,
    found: u32,

    fn eql(other: Mark): bool {
        return _.entries == other.entries
            && _.indices == other.indices
            && _.characters == other.characters
            && _.long == other.long
            && _.found == other.found;
    }
}

/// Rewinding to `MARK_END` removes nothing.
pub const MARK_END = Mark{
    entries: 0xFFFF_FFFF,
    indices: 0xFFFF_FFFF,
    characters: 0xFFFF_FFFF,
    long: 0xFFFF_FFFF,
    found: 0xFFFF_FFFF,
};

/// Simple growable RAII buffer backed by `Bun__NamesBuf__alloc/free`, deterministically freed in `~init()`.
fn DynBuf(comptime T: type): type {
    return struct {
        ptr: ([*]T!)? = null,
        len: usize = 0,
        cap: usize = 0,

        static fn init(): @This() {
            return @This(){ ptr: null, len: 0, cap: 0 };
        }

        fn slice(): []const T {
            if (p := _.ptr) return unsafe { p[0.._.len] };
            let empty: [0]T = undefined;
            return empty[0..0];
        }

        fn sliceMut(*_): []T {
            if (p := _.ptr) return unsafe { p[0.._.len] };
            let empty: [0]T = undefined;
            return empty[0..0];
        }

        fn reserve(*_, additional: usize) {
            const needed = _.len + additional;
            if (needed <= _.cap) return;
            let new_cap: usize = if (_.cap == 0) 16 else _.cap * 2;
            while (new_cap < needed) {
                new_cap *= 2;
            }
            const raw = unsafe { Bun__NamesBuf__alloc(new_cap * @sizeOf(T), @alignOf(T)) };
            if (raw == null) @panic("Out of memory in Names DynBuf");
            const dst: [*]T! = unsafe { @ptrCast(@alignCast(raw.?)) };
            if (old := _.ptr) {
                let i: usize = 0;
                while (i < _.len) : (i += 1) {
                    unsafe { dst[i] = old[i]; }
                }
                unsafe { Bun__NamesBuf__free(@ptrCast(old), _.cap * @sizeOf(T), @alignOf(T)); }
            }
            _.ptr = dst;
            _.cap = new_cap;
        }

        fn push(*_, item: T) {
            _.reserve(1);
            unsafe { _.ptr.?[_.len] = item; }
            _.len += 1;
        }

        fn extendSlice(*_, items: []const T) {
            if (items.len == 0) return;
            _.reserve(items.len);
            let i: usize = 0;
            while (i < items.len) : (i += 1) {
                unsafe { _.ptr.?[_.len + i] = items[i]; }
            }
            _.len += items.len;
        }

        fn truncate(*_, new_len: usize) {
            if (new_len < _.len) {
                _.len = new_len;
            }
        }

        ~init() {
            if (p := _.ptr) {
                unsafe { Bun__NamesBuf__free(@ptrCast(p), _.cap * @sizeOf(T), @alignOf(T)); }
                _.ptr = null;
                _.cap = 0;
            }
            _.len = 0;
        }
    };
}

/// Property names table with inline short-name packing, character pool, and RAII cleanup.
pub struct Names {
    entries: DynBuf(Name),
    indices: DynBuf(u32),
    characters: DynBuf(u8),
    long: DynBuf(WTFString),
    found: DynBuf(PropertyNameArray),

    static const MAX_COPIED: usize = 128;

    static fn init(): Names {
        return Names{
            entries: DynBuf(Name).init(),
            indices: DynBuf(u32).init(),
            characters: DynBuf(u8).init(),
            long: DynBuf(WTFString).init(),
            found: DynBuf(PropertyNameArray).init(),
        };
    }

    /// The atom of a name that has not been copied.
    fn longAtom(name: *const Name): WTFString? {
        if (!name.isLong()) return null;
        const idx = std.mem.readInt(u128, &name.place, .little) as usize;
        return _.long.slice()[idx];
    }

    fn text(name: *const Name): Text {
        const place = std.mem.readInt(u128, &name.place, .little) as usize;
        const length = name.byte_length;
        if (length <= 16) {
            return Text.init(name.place[0..(length as usize)], name.encoding);
        }
        if (length == 255) {
            const s = _.long.slice()[place];
            return Text.init(stringBytes(s), name.encoding);
        }
        const chars = _.characters.slice();
        return Text.init(chars[place..(place + (length as usize))], name.encoding);
    }

    fn mark(): Mark {
        return Mark{
            entries: _.entries.len as u32,
            indices: _.indices.len as u32,
            characters: _.characters.len as u32,
            long: _.long.len as u32,
            found: _.found.len as u32,
        };
    }

    fn hasAtomsSince(m: Mark): bool {
        return _.long.len > (m.long as usize) || _.found.len > (m.found as usize);
    }

    fn releaseLongFrom(*_, from_idx: usize) {
        const s = _.long.slice();
        let i = from_idx;
        while (i < s.len) : (i += 1) {
            if (s[i] != null) unsafe { Bun__WTFString__release(s[i]); }
        }
        _.long.truncate(from_idx);
    }

    fn releaseFoundFrom(*_, from_idx: usize) {
        const s = _.found.slice();
        let i = from_idx;
        while (i < s.len) : (i += 1) {
            if (s[i] != null) unsafe { JSC__PropertyNameArray__release(s[i]); }
        }
        _.found.truncate(from_idx);
    }

    fn rewind(*_, to: Mark) {
        _.entries.truncate(to.entries as usize);
        _.indices.truncate(to.indices as usize);
        _.characters.truncate(to.characters as usize);
        if ((to.long as usize) < _.long.len) {
            _.releaseLongFrom(to.long as usize);
        }
        if ((to.found as usize) < _.found.len) {
            _.releaseFoundFrom(to.found as usize);
        }
    }

    fn clear(*_) {
        _.entries.truncate(0);
        _.indices.truncate(0);
        _.characters.truncate(0);
        _.releaseLongFrom(0);
        _.releaseFoundFrom(0);
    }

    fn pushOwnProperty(*_, prop: OwnProperty) {
        const bytes = implBytes(prop.name);
        let place_u128: u128 = 0;
        let byte_len: u8 = 0;
        if (bytes.len <= 16) {
            place_u128 = packBytes(bytes);
            byte_len = bytes.len as u8;
        } else if (bytes.len > Names.MAX_COPIED || _.characters.len > 0x7FFF_FFFF) {
            const owned_str = unsafe { Bun__WTFString__fromImpl(prop.name) };
            const idx = _.long.len;
            _.long.push(owned_str);
            place_u128 = idx as u128;
            byte_len = 255;
        } else {
            const start = _.characters.len;
            _.characters.extendSlice(bytes);
            place_u128 = start as u128;
            byte_len = bytes.len as u8;
        }
        let place_bytes: [16]u8 = undefined;
        std.mem.writeInt(u128, &place_bytes, place_u128, .little);
        _.entries.push(Name{
            place: place_bytes,
            byte_length: byte_len,
            encoding: encodingOf(prop.name),
            hash: unsafe { Bun__WTFStringImpl__hash(prop.name) },
            slot: prop.slot,
            note: 0xFFFF_FFFF,
        });
    }

    fn addOwnProperties(*_, props: []const OwnProperty) {
        _.entries.reserve(props.len);
        for (p of props) {
            _.pushOwnProperty(p);
        }
    }

    fn addSlotsOf(*_, heap: JsHeap, object: JSFinalObject): RangeU32 ! NamesError {
        const start = _.entries.len;
        let err_code: u8 = 0;
        const ok = unsafe {
            JSC__JSFinalObject__withEnumerableSlots(
                object,
                heap,
                @ptrCast(_),
                namesOnPropertiesCb,
                &err_code,
            )
        };
        if (!ok || err_code != 0) return mapErrCode(err_code);
        return RangeU32{ start: start as u32, end: _.entries.len as u32 };
    }

    /// `null` if it takes `addNamesOf`.
    fn addFieldsOf(
        *_,
        heap: JsHeap,
        object: JSCompiledObject,
        values: MarkedList,
    ): (RangeU32?) ! NamesError {
        const start = _.entries.len;
        let has_fields = false;
        let err_code: u8 = 0;
        const ok = unsafe {
            JSC__JSCompiledObject__withEnumerableFields(
                object,
                heap,
                values,
                @intFromEnum(OtherProperties.Skip),
                @ptrCast(_),
                namesOnPropertiesCb,
                &has_fields,
                &err_code,
            )
        };
        if (!ok || err_code != 0) return mapErrCode(err_code);
        if (!has_fields) return null;
        return RangeU32{ start: start as u32, end: _.entries.len as u32 };
    }

    fn addNamesOf(*_, cx: JsScope, object: JSObject): RangeU32 ! NamesError {
        const start = _.entries.len;
        let err_code: u8 = 0;
        const found_arr = unsafe { JSC__JSObject__ownEnumerableNames(object, cx, &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        const count = unsafe { JSC__PropertyNameArray__len(found_arr) };
        _.entries.reserve(count);
        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            const atom = unsafe { JSC__PropertyNameArray__at(found_arr, idx) };
            _.pushOwnProperty(OwnProperty{ name: atom, slot: idx as i32 });
        }
        if (_.entries.len > start) {
            _.found.push(found_arr);
        } else if (found_arr != null) {
            unsafe { JSC__PropertyNameArray__release(found_arr); }
        }
        return RangeU32{ start: start as u32, end: _.entries.len as u32 };
    }

    /// `name` is from the call of `addNamesOf` after `before`.
    fn getFoundProperty(
        cx: JsScope,
        object: JSObject,
        before: Mark,
        name: *const Name,
    ): (JSValue?) ! NamesError {
        const arr = _.found.slice()[before.found as usize];
        const atom = unsafe { JSC__PropertyNameArray__at(arr, name.slot as usize) };
        let has_val = false;
        let err_code: u8 = 0;
        const val = unsafe { JSC__JSObject__getOwnByImpl(object, cx, atom, &has_val, &err_code) };
        if (err_code != 0) return mapErrCode(err_code);
        if (!has_val) return null;
        return val;
    }

    fn addIndicesOf(*_, object: JSFinalObject): void ! NamesError {
        const elems = unsafe { JSC__JSFinalObject__asOrdinaryElements(object) };
        const end_dense = unsafe { JSC__OrdinaryElements__endOfDenseElements(elems) };
        let idx: u32 = 0;
        while (idx < end_dense) : (idx += 1) {
            if (!unsafe { JSC__OrdinaryElements__directElementIsEmpty(elems, idx) }) {
                _.indices.push(idx);
            }
        }
        return _.addSparseIndicesOf(elems, .Enumerable);
    }

    /// Appends sparse indices in ascending numerical order.
    fn addSparseIndicesOf(*_, object: OrdinaryElements, which: SparseIndices): void ! NamesError {
        const start = _.indices.len;
        let err_code: u8 = 0;
        const ok = unsafe {
            JSC__OrdinaryElements__appendSparseIndices(
                object,
                @intFromEnum(which),
                @ptrCast(_),
                namesOnSparseIndexCb,
                &err_code,
            )
        };
        if (!ok || err_code != 0) return mapErrCode(err_code);
        const slice_mut = _.indices.sliceMut();
        if (slice_mut.len > start) {
            const empty_ctx: void = undefined;
            std.mem.sort(u32, slice_mut[start..slice_mut.len], empty_ctx, std.sort.asc(u32));
        }
    }

    fn getOwnProperty(
        cx: JsScope,
        object: JSObject,
        name: *const Name,
    ): (JSValue?) ! NamesError {
        let has_val = false;
        let err_code: u8 = 0;
        if (atom := _.longAtom(name)) {
            const val = unsafe {
                JSC__JSObject__getOwnByImpl(object, cx, atom, &has_val, &err_code)
            };
            if (err_code != 0) return mapErrCode(err_code);
            if (!has_val) return null;
            return val;
        }
        const t = _.text(name);
        const val = unsafe {
            JSC__JSObject__getOwnText(
                object,
                cx,
                t.bytes.ptr,
                t.bytes.len,
                @intFromEnum(t.encoding),
                &has_val,
                &err_code,
            )
        };
        if (err_code != 0) return mapErrCode(err_code);
        if (!has_val) return null;
        return val;
    }

    ~init() {
        _.releaseLongFrom(0);
        _.releaseFoundFrom(0);
    }
}

fn namesOnPropertiesCb(ctx: *!?, ptr: [*]const OwnProperty!, len: usize) {
    if (ctx == null || len == 0) return;
    const names: *Names! = unsafe { @ptrCast(@alignCast(ctx.?)) };
    const slice = unsafe { ptr[0..len] };
    unsafe { names.addOwnProperties(slice); }
}

fn namesOnSparseIndexCb(ctx: *!?, idx: u32) {
    if (ctx == null) return;
    const names: *Names! = unsafe { @ptrCast(@alignCast(ctx.?)) };
    unsafe { names.indices.push(idx); }
}
