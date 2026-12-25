// Source: bun-v1.5.0 src/runtime/server/ServerRouteList.rs | Eco: bun-only

//! The handlers of the `routes` option of `Bun.serve()`, and the parameters of their paths.

pub type JSGlobalObjectPtr = *!?;
pub type JSObjectPtr = *!?;
pub type JSValue = i64;
pub type JsHeapPtr = *!?;
pub type JsSlotsPtr = *!?;
pub type JsHiddenSlotsPtr = *!?;
pub type ShapePtr = *!?;
pub type InlineSlotsPtr = *!?;
pub type AnyRequestPtr = *!?;
pub type RouteListObjectPtr = *!?;
pub type RouteListPayloadPtr = *!?;
pub type DecodedStringPtr = *!?;

pub err ParamsError {
    DecodeFailed,
    PutPropertyFailed,
}

/// Interned JSC property identifier (`bun_jsc::js_object::Identifier`).
@c pub struct Identifier {
    addr: usize = 0,
    is_index: bool = false,

    fn address(): usize {
        return _.addr;
    }

    fn isIndex(): bool {
        return _.is_index;
    }
}

/// Optional identifier slot stored per captured route segment (`/:` has `present = false`).
@c pub struct OptionalIdentifier {
    present: bool = false,
    ident: Identifier = Identifier{},

    static fn none(): OptionalIdentifier {
        return OptionalIdentifier{ present: false, ident: Identifier{} };
    }

    static fn some(ident: Identifier): OptionalIdentifier {
        return OptionalIdentifier{ present: true, ident: ident };
    }
}

/// Single `(path, handler)` pair passed to `ServerRouteList.create()`.
pub struct RouteEntry {
    path: []const u8,
    handler: JSValue,
}

pub @c {
    fn Bun__outOfMemory();
    fn Bun__JSObject__maxInlineCapacity(): u32;
    fn Bun__JsHeap__fromGlobal(global: JSGlobalObjectPtr): JsHeapPtr;
    fn Bun__JsHeap__tryCreateSlots(heap: JsHeapPtr, count: u32): JsSlotsPtr;
    fn Bun__JsHeap__tryCreateHiddenSlots(heap: JsHeapPtr, count: u32): JsHiddenSlotsPtr;
    fn Bun__JsSlots__set(slots: JsSlotsPtr, heap: JsHeapPtr, index: u32, val: JSValue);
    fn Bun__JsSlots__get(slots: JsSlotsPtr, index: u32): JSValue;
    fn Bun__JsHiddenSlots__getShape(slots: JsHiddenSlotsPtr, index: u32): ShapePtr;
    fn Bun__JsHiddenSlots__setShape(slots: JsHiddenSlotsPtr, heap: JsHeapPtr, index: u32, shape: ShapePtr);
    fn Bun__Identifier__newLatin1(heap: JsHeapPtr, ptr: [*]const u8!, len: usize): Identifier;
    fn Bun__GlobalScope__requestParamsPrototype(heap: JsHeapPtr): JSObjectPtr;
    fn Bun__JsHeap__createPermanentShape(
        heap: JsHeapPtr,
        prototype: JSObjectPtr,
        names_ptr: [*]const Identifier!,
        names_len: usize,
    ): ShapePtr;
    fn Bun__JsHeap__createObjectWithoutPrototype(heap: JsHeapPtr): JSObjectPtr;
    fn Bun__JsHeap__createObjectWithPrototype(heap: JsHeapPtr, prototype: JSObjectPtr): JSObjectPtr;
    fn Bun__Shape__createBlankObject(shape: ShapePtr, heap: JsHeapPtr): JSObjectPtr;
    fn Bun__InlineSlots__ofFresh(object: JSObjectPtr): InlineSlotsPtr;
    fn Bun__InlineSlots__set(slots: InlineSlotsPtr, heap: JsHeapPtr, slot: u32, val: JSValue);
    fn Bun__JSObject__putByIdentifier(
        object: JSObjectPtr,
        heap: JsHeapPtr,
        name: *const Identifier!,
        val: JSValue,
    ): bool;
    fn Bun__AnyRequest__parameter(
        request: AnyRequestPtr,
        position: u16,
        out_ptr: *([*]const u8!)?!,
        out_len: *usize!,
    );
    fn Bun__UriComponent__decode(
        in_ptr: [*]const u8!,
        in_len: usize,
        out_str: *DecodedStringPtr!,
    ): bool;
    fn Bun__JsHeap__adoptStringAsValue(heap: JsHeapPtr, decoded: DecodedStringPtr): JSValue;
    fn Bun__ServerRouteList__allocNames(len: usize): ([*]OptionalIdentifier!)?;
    fn Bun__ServerRouteList__freeNames(ptr: ([*]OptionalIdentifier!)?, len: usize);
    fn Bun__ServerRouteList__allocEnds(len: usize): ([*]u32!)?;
    fn Bun__ServerRouteList__freeEnds(ptr: ([*]u32!)?, len: usize);
    fn Bun__ServerRouteList__intoJs(
        heap: JsHeapPtr,
        names_ptr: ([*]OptionalIdentifier!)?,
        names_len: usize,
        ends_ptr: ([*]u32!)?,
        ends_len: usize,
    ): RouteListObjectPtr;
    fn Bun__ServerRouteList__toJsValue(obj: RouteListObjectPtr): JSValue;
    fn Bun__ServerRouteList__setHandlers(obj: RouteListObjectPtr, heap: JsHeapPtr, handlers: JsSlotsPtr);
    fn Bun__ServerRouteList__setShapes(obj: RouteListObjectPtr, heap: JsHeapPtr, shapes: JsHiddenSlotsPtr);
    fn Bun__ServerRouteList__getHandlers(obj: RouteListObjectPtr, heap: JsHeapPtr): JsSlotsPtr;
    fn Bun__ServerRouteList__getShapes(obj: RouteListObjectPtr, heap: JsHeapPtr): JsHiddenSlotsPtr;
    fn Bun__ServerRouteList__borrowPayload(
        obj: RouteListObjectPtr,
        out_names_ptr: *([*]const OptionalIdentifier!)?!,
        out_names_len: *usize!,
        out_ends_ptr: *([*]const u32!)?!,
        out_ends_len: *usize!,
    );
}

/// Owning RAII boxed slice for `Box<[Option<Identifier>]>`.
pub struct NameList {
    ptr: ([*]OptionalIdentifier!)? = null,
    len: usize = 0,

    static fn alloc(len: usize): NameList {
        if (len == 0) {
            return NameList{ ptr: null, len: 0 };
        }
        const p = unsafe { Bun__ServerRouteList__allocNames(len) };
        if (p == null) {
            unsafe { Bun__outOfMemory(); }
        }
        return NameList{ ptr: p, len: len };
    }

    fn set(*_, index: usize, value: OptionalIdentifier) {
        if (_.ptr != null) {
            let p = _.ptr.?;
            if (index < _.len) {
                unsafe { p[index] = value; }
            }
        }
    }

    fn takePtr(*_): ([*]OptionalIdentifier!)? {
        const p = _.ptr;
        _.ptr = null;
        _.len = 0;
        return p;
    }

    ~init() {
        if (p := _.ptr) {
            const len = _.len;
            _.ptr = null;
            _.len = 0;
            if (len > 0) {
                unsafe { Bun__ServerRouteList__freeNames(p, len); }
            }
        }
    }
}

/// Owning RAII boxed slice for `Box<[u32]>`.
pub struct EndList {
    ptr: ([*]u32!)? = null,
    len: usize = 0,

    static fn alloc(len: usize): EndList {
        if (len == 0) {
            return EndList{ ptr: null, len: 0 };
        }
        const p = unsafe { Bun__ServerRouteList__allocEnds(len) };
        if (p == null) {
            unsafe { Bun__outOfMemory(); }
        }
        return EndList{ ptr: p, len: len };
    }

    fn set(*_, index: usize, value: u32) {
        if (_.ptr != null) {
            let p = _.ptr.?;
            if (index < _.len) {
                unsafe { p[index] = value; }
            }
        }
    }

    fn takePtr(*_): ([*]u32!)? {
        const p = _.ptr;
        _.ptr = null;
        _.len = 0;
        return p;
    }

    ~init() {
        if (p := _.ptr) {
            const len = _.len;
            _.ptr = null;
            _.len = 0;
            if (len > 0) {
                unsafe { Bun__ServerRouteList__freeEnds(p, len); }
            }
        }
    }
}

/// Extract the parameter name slice after the last `:` in a `:segment` path component.
fn extractParamName(seg: []const u8): []const u8 {
    let last_colon: usize = 0;
    let i: usize = 0;
    while (i < seg.len) : (i += 1) {
        if (seg[i] == ':') {
            last_colon = i;
        }
    }
    if (last_colon + 1 >= seg.len) {
        return "";
    }
    return seg[last_colon + 1..seg.len];
}

/// Count how many `:`-prefixed segments exist in `path` when split by `'/'`.
fn countParamSegments(path: []const u8): usize {
    let count: usize = 0;
    let seg_start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) : (i += 1) {
        if (i == path.len || path[i] == '/') {
            if (i > seg_start && path[seg_start] == ':') {
                count += 1;
            }
            seg_start = i + 1;
        }
    }
    return count;
}

/// Check whether `names` can be represented by a permanent JSC inline-slot `Shape`.
pub fn canHaveShape(names: []const OptionalIdentifier): bool {
    const max_inline = @as(usize, unsafe { Bun__JSObject__maxInlineCapacity() });
    let count: usize = 0;

    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        if (!names[i].present) continue;
        const ident = names[i].ident;
        count += 1;
        if (ident.isIndex()) {
            return false;
        }
        let j: usize = 0;
        while (j < i) : (j += 1) {
            if (names[j].present && names[j].ident.address() == ident.address()) {
                return false;
            }
        }
    }

    return count < max_inline;
}

/// Borrowed view over a `ServerRouteList`'s captured names and route end offsets.
pub struct RouteListView {
    names: []const OptionalIdentifier,
    ends: []const u32,

    /// Return the slice of optional parameter identifiers for route `index`.
    fn namesForRoute(index: u32): []const OptionalIdentifier {
        let start: usize = 0;
        if (index > 0) {
            start = @as(usize, _.ends[@as(usize, index - 1)]);
        }
        const end = @as(usize, _.ends[@as(usize, index)]);
        return _.names[start..end];
    }
}

/// The handlers of the `routes` option of `Bun.serve()`, and the parameters of their paths.
pub struct ServerRouteList {
    /// For each segment that the router captures. `/:` has none.
    names: NameList,
    /// For each route, where its names end.
    ends: EndList,

    /// Create a JS-wrapped `ServerRouteList` from `routes`.
    static fn create(global: JSGlobalObjectPtr, routes: []const RouteEntry): JSValue {
        const heap = unsafe { Bun__JsHeap__fromGlobal(global) };
        const count = @as(u32, @intCast(routes.len));
        const handlers = unsafe { Bun__JsHeap__tryCreateSlots(heap, count) };
        const shapes = unsafe { Bun__JsHeap__tryCreateHiddenSlots(heap, count) };
        if (handlers == null || shapes == null) {
            unsafe { Bun__outOfMemory(); }
        }

        let total_names: usize = 0;
        let r: usize = 0;
        while (r < routes.len) : (r += 1) {
            total_names += countParamSegments(routes[r].path);
        }

        let names = NameList.alloc(total_names);
        let ends = EndList.alloc(routes.len);

        let name_cursor: usize = 0;
        let route_idx: usize = 0;
        while (route_idx < routes.len) : (route_idx += 1) {
            const path = routes[route_idx].path;
            let seg_start: usize = 0;
            let i: usize = 0;
            while (i <= path.len) : (i += 1) {
                if (i == path.len || path[i] == '/') {
                    if (i > seg_start && path[seg_start] == ':') {
                        const seg = path[seg_start..i];
                        const param_name = extractParamName(seg);
                        if (param_name.len > 0) {
                            const ident = unsafe {
                                Bun__Identifier__newLatin1(heap, param_name.ptr, param_name.len)
                            };
                            names.set(name_cursor, OptionalIdentifier.some(ident));
                        } else {
                            names.set(name_cursor, OptionalIdentifier.none());
                        }
                        name_cursor += 1;
                    }
                    seg_start = i + 1;
                }
            }
            ends.set(route_idx, @as(u32, @intCast(name_cursor)));
            unsafe {
                Bun__JsSlots__set(handlers, heap, @as(u32, @intCast(route_idx)), routes[route_idx].handler);
            }
        }

        const names_len = names.len;
        const ends_len = ends.len;
        const names_ptr = names.takePtr();
        const ends_ptr = ends.takePtr();

        const obj = unsafe {
            Bun__ServerRouteList__intoJs(heap, names_ptr, names_len, ends_ptr, ends_len)
        };
        unsafe {
            Bun__ServerRouteList__setHandlers(obj, heap, handlers);
            Bun__ServerRouteList__setShapes(obj, heap, shapes);
            return Bun__ServerRouteList__toJsValue(obj);
        }
    }

    /// Look up the JS route handler at `index`.
    static fn handler(obj: RouteListObjectPtr, heap: JsHeapPtr, index: u32): JSValue {
        const handlers = unsafe { Bun__ServerRouteList__getHandlers(obj, heap) };
        return unsafe { Bun__JsSlots__get(handlers, index) };
    }

    /// Get or lazily create the cached permanent `Shape` for route `index`.
    static fn shape(
        obj: RouteListObjectPtr,
        heap: JsHeapPtr,
        index: u32,
        names: []const OptionalIdentifier,
    ): *!? {
        const shapes = unsafe { Bun__ServerRouteList__getShapes(obj, heap) };
        const existing = unsafe { Bun__JsHiddenSlots__getShape(shapes, index) };
        if (existing != null) {
            return existing;
        }
        if (!canHaveShape(names)) {
            return null;
        }

        let compact: [64]Identifier = undefined;
        let compact_len: usize = 0;
        let i: usize = 0;
        while (i < names.len && compact_len < 64) : (i += 1) {
            if (names[i].present) {
                compact[compact_len] = names[i].ident;
                compact_len += 1;
            }
        }

        const prototype = unsafe { Bun__GlobalScope__requestParamsPrototype(heap) };
        const created = unsafe {
            Bun__JsHeap__createPermanentShape(heap, prototype, &compact[0], compact_len)
        };
        unsafe { Bun__JsHiddenSlots__setShape(shapes, heap, index, created); }
        return created;
    }

    /// Construct the `req.params` JS object for route `index` from `request`.
    static fn createParams(
        obj: RouteListObjectPtr,
        heap: JsHeapPtr,
        index: u32,
        request: AnyRequestPtr,
    ): JSObjectPtr!ParamsError {
        let names_ptr: ([*]const OptionalIdentifier!)? = null;
        let names_len: usize = 0;
        let ends_ptr: ([*]const u32!)? = null;
        let ends_len: usize = 0;
        unsafe {
            Bun__ServerRouteList__borrowPayload(
                obj,
                &names_ptr,
                &names_len,
                &ends_ptr,
                &ends_len,
            );
        }

        let names_slice: []const OptionalIdentifier = [];
        if (np := names_ptr) {
            names_slice = unsafe { np[0..names_len] };
        }
        let ends_slice: []const u32 = [];
        if (ep := ends_ptr) {
            ends_slice = unsafe { ep[0..ends_len] };
        }

        const view = RouteListView{ names: names_slice, ends: ends_slice };
        const route_names = view.namesForRoute(index);

        let all_none = true;
        let check_i: usize = 0;
        while (check_i < route_names.len) : (check_i += 1) {
            if (route_names[check_i].present) {
                all_none = false;
                break;
            }
        }
        if (all_none) {
            return unsafe { Bun__JsHeap__createObjectWithoutPrototype(heap) };
        }

        const cached_shape = ServerRouteList.shape(obj, heap, index, route_names);
        if (cached_shape != null) {
            const object = unsafe { Bun__Shape__createBlankObject(cached_shape, heap) };
            const slots = unsafe { Bun__InlineSlots__ofFresh(object) };
            let slot: u32 = 0;
            let pos: usize = 0;
            while (pos < route_names.len) : (pos += 1) {
                if (!route_names[pos].present) continue;
                const param_pos: u16 = if (pos <= 65535) @as(u16, @intCast(pos)) else 65535;
                let raw_ptr: ([*]const u8!)? = null;
                let raw_len: usize = 0;
                unsafe { Bun__AnyRequest__parameter(request, param_pos, &raw_ptr, &raw_len); }

                let decoded: DecodedStringPtr = null;
                const ok = if (rp := raw_ptr) unsafe {
                    Bun__UriComponent__decode(rp, raw_len, &decoded)
                } else unsafe {
                    Bun__UriComponent__decode("".ptr, 0, &decoded)
                };
                if (!ok) {
                    return error.DecodeFailed;
                }
                const val = unsafe { Bun__JsHeap__adoptStringAsValue(heap, decoded) };
                unsafe { Bun__InlineSlots__set(slots, heap, slot, val); }
                slot += 1;
            }
            return object;
        }

        const prototype = unsafe { Bun__GlobalScope__requestParamsPrototype(heap) };
        const object = unsafe { Bun__JsHeap__createObjectWithPrototype(heap, prototype) };
        let pos: usize = 0;
        while (pos < route_names.len) : (pos += 1) {
            if (!route_names[pos].present) continue;
            const param_pos: u16 = if (pos <= 65535) @as(u16, @intCast(pos)) else 65535;
            let raw_ptr: ([*]const u8!)? = null;
            let raw_len: usize = 0;
            unsafe { Bun__AnyRequest__parameter(request, param_pos, &raw_ptr, &raw_len); }

            let decoded: DecodedStringPtr = null;
            const ok = if (rp := raw_ptr) unsafe {
                Bun__UriComponent__decode(rp, raw_len, &decoded)
            } else unsafe {
                Bun__UriComponent__decode("".ptr, 0, &decoded)
            };
            if (!ok) {
                return error.DecodeFailed;
            }
            const val = unsafe { Bun__JsHeap__adoptStringAsValue(heap, decoded) };
            const ident = route_names[pos].ident;
            const put_ok = unsafe { Bun__JSObject__putByIdentifier(object, heap, &ident, val) };
            if (!put_ok) {
                return error.PutPropertyFailed;
            }
        }
        return object;
    }

    ~init() {
        _.names.~init();
        _.ends.~init();
    }
}
