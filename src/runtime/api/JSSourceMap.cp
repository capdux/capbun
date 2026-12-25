// Source: bun-v1.5.0 src/runtime/api/JSSourceMap.rs | Eco: bun-only

//! This implements the JavaScript SourceMap class from Node.js.

pub type JSValue = i64;
pub type JSGlobalObjectPtr = *!?;
pub type JsScopeHandle = *!?;
pub type JsLocalHandle = *!?;
pub type JsStructureHandle = *!?;
pub type JsWrapperHandle = *!?;
pub type ParsedSourceMapArcHandle = *!?;
pub type BunStringHandle = *!?;
pub type StringListHandle = *!?;
pub type ArrayIterHandle = *!?;
pub type MappingParseErrHandle = *!?;

pub const JSVALUE_ZERO: JSValue = 0;
pub const JSVALUE_UNDEFINED: JSValue = 10;

pub err SourceMapError {
    JsException,
    InvalidArguments,
    SyntaxError,
    InvalidUrl,
}

@c pub struct RawSlice {
    ptr: ([*]const u8!)?,
    len: usize,
}

@c pub struct Utf8GuardRaw {
    ptr: ([*]const u8!)?,
    len: usize,
    owner: *!?,
}

@c pub struct MappingC {
    generated_line: i32,
    generated_column: i32,
    original_line: i32,
    original_column: i32,
    source_index: i32,
    name_index: i32,
}

// Hand-written in `src/jsc/modules/NodeModuleModule.cpp` plus runtime bridge helpers.
pub @c {
    fn Bun__createNodeModuleSourceMapOriginObject(
        globalObject: JSGlobalObjectPtr,
        name: JSValue,
        line: JSValue,
        column: JSValue,
        source: JSValue,
    ): JSValue;

    fn Bun__createNodeModuleSourceMapEntryObject(
        globalObject: JSGlobalObjectPtr,
        generatedLine: JSValue,
        generatedColumn: JSValue,
        originalLine: JSValue,
        originalColumn: JSValue,
        source: JSValue,
        name: JSValue,
    ): JSValue;

    fn Bun__SM__scopeGlobal(cx: JsScopeHandle): JSGlobalObjectPtr;
    fn Bun__SM__localToJs(local: JsLocalHandle): JSValue;
    fn Bun__SM__isString(val: JSValue): bool;
    fn Bun__SM__isObject(val: JSValue): bool;
    fn Bun__SM__isArray(val: JSValue): bool;
    fn Bun__SM__isEmpty(val: JSValue): bool;
    fn Bun__SM__jsNumber(n: f64): JSValue;
    fn Bun__SM__createEmptyObject(global: JSGlobalObjectPtr, capacity: usize): JSValue;
    fn Bun__SM__coerceToI32(val: JSValue, global: JSGlobalObjectPtr, out: *i32!): bool;
    fn Bun__SM__validateObject(global: JSGlobalObjectPtr, name: RawSlice, val: JSValue): bool;
    fn Bun__SM__getIfPropertyExists(
        obj: JSValue,
        global: JSGlobalObjectPtr,
        key: RawSlice,
        out_found: *bool!,
        out_val: *JSValue!,
    ): bool;
    fn Bun__SM__getStringishAllowEmpty(
        obj: JSValue,
        global: JSGlobalObjectPtr,
        key: RawSlice,
        out_found: *bool!,
        out_str: *BunStringHandle!,
    ): bool;
    fn Bun__SM__getArray(
        obj: JSValue,
        global: JSGlobalObjectPtr,
        key: RawSlice,
        out_found: *bool!,
        out_arr: *JSValue!,
    ): bool;
    fn Bun__SM__arrayIterInit(arr: JSValue, global: JSGlobalObjectPtr, out_iter: *ArrayIterHandle!): bool;
    fn Bun__SM__arrayIterNext(iter: ArrayIterHandle, out_has: *bool!, out_val: *JSValue!): bool;
    fn Bun__SM__arrayIterDrop(iter: ArrayIterHandle);

    fn Bun__SM__stringFromJs(val: JSValue, global: JSGlobalObjectPtr, out_str: *BunStringHandle!): bool;
    fn Bun__SM__stringToJs(str_handle: BunStringHandle, global: JSGlobalObjectPtr, out_val: *JSValue!): bool;
    fn Bun__SM__stringToUtf8(str_handle: BunStringHandle, out: *Utf8GuardRaw!);
    fn Bun__SM__utf8Drop(raw: *Utf8GuardRaw!);
    fn Bun__SM__stringDrop(str_handle: BunStringHandle);
    fn Bun__SM__stringIsDead(str_handle: BunStringHandle): bool;
    fn Bun__SM__pathFromFileUrl(url_str: BunStringHandle): BunStringHandle;
    fn Bun__SM__createUtf8ForJs(global: JSGlobalObjectPtr, text: RawSlice, out_val: *JSValue!): bool;

    fn Bun__SM__throwInvalidUrl(global: JSGlobalObjectPtr, url: RawSlice);
    fn Bun__SM__throwInvalidArguments(global: JSGlobalObjectPtr, msg: RawSlice);
    fn Bun__SM__throwSyntaxError(global: JSGlobalObjectPtr, err_handle: MappingParseErrHandle);

    fn Bun__SM__vmLookupSourceMap(global: JSGlobalObjectPtr, url: RawSlice): ParsedSourceMapArcHandle;
    fn Bun__SM__arcDrop(arc: ParsedSourceMapArcHandle);
    fn Bun__SM__arcMemoryCost(arc: ParsedSourceMapArcHandle): usize;
    fn Bun__SM__arcFindMapping(
        arc: ParsedSourceMapArcHandle,
        line: i32,
        column: i32,
        out: *MappingC!,
    ): bool;
    fn Bun__SM__arcGetName(arc: ParsedSourceMapArcHandle, name_index: i32, out: *RawSlice!): bool;

    fn Bun__SM__parseMappings(
        mappings_utf8: RawSlice,
        sources_count: i32,
        allow_names: bool,
        sort: bool,
        out_arc: *ParsedSourceMapArcHandle!,
        out_err: *MappingParseErrHandle!,
    ): bool;
    fn Bun__SM__parseErrDrop(err_handle: MappingParseErrHandle);

    fn Bun__SM__stringListNew(): StringListHandle;
    fn Bun__SM__stringListFromSingle(str_handle: BunStringHandle): StringListHandle;
    fn Bun__SM__stringListPush(list: StringListHandle, str_handle: BunStringHandle);
    fn Bun__SM__stringListLen(list: StringListHandle): usize;
    fn Bun__SM__stringListGet(list: StringListHandle, idx: usize): BunStringHandle;
    fn Bun__SM__stringListDrop(list: StringListHandle);
    fn Bun__SM__bunStringSizeOf(): usize;

    fn Bun__SM__intoJs(
        cx: JsScopeHandle,
        sourcemap: ParsedSourceMapArcHandle,
        sources: StringListHandle,
        names: StringListHandle,
    ): JsWrapperHandle;
    fn Bun__SM__structureCreate(
        cx: JsScopeHandle,
        structure: JsStructureHandle,
        sourcemap: ParsedSourceMapArcHandle,
        sources: StringListHandle,
        names: StringListHandle,
    ): JsWrapperHandle;
    fn Bun__SM__wrapperToJs(wrapper: JsWrapperHandle): JSValue;
    fn Bun__SM__payloadSetCached(wrapper_js: JSValue, global: JSGlobalObjectPtr, payload: JSValue);
    fn Bun__SM__lineLengthsSetCached(wrapper_js: JSValue, global: JSGlobalObjectPtr, lengths: JSValue);
}

fn toRawSlice(s: string): RawSlice {
    return RawSlice{
        ptr: if (s.len == 0) null else s.ptr,
        len: s.len,
    };
}

fn fromRawSlice(r: RawSlice): string {
    if (r.len == 0) return "";
    if (p := r.ptr) {
        return unsafe { p[0..r.len] };
    }
    return "";
}

fn hasPrefix(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn indexOfStr(haystack: string, needle: string): usize? {
    if (needle.len == 0) return 0;
    if (haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

/// TODO: when we implement --enable-source-map CLI flag, set this to true.
let ENABLE_SOURCE_MAPS = std.atomic.Value(bool).init(false);

pub fn set_enable_source_maps(enabled: bool) {
    ENABLE_SOURCE_MAPS.store(enabled, .monotonic);
}

pub fn is_source_maps_enabled(): bool {
    return ENABLE_SOURCE_MAPS.load(.monotonic);
}

struct BunStringGuard {
    handle: BunStringHandle = null,

    fn take(*_): BunStringHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__SM__stringDrop(h); }
        }
    }
}

struct Utf8Guard {
    raw: Utf8GuardRaw = Utf8GuardRaw{ ptr: null, len: 0, owner: null },

    fn slice(): string {
        if (_.raw.len == 0) return "";
        if (p := _.raw.ptr) {
            return unsafe { p[0.._.raw.len] };
        }
        return "";
    }

    fn reset(*_, new_raw: Utf8GuardRaw) {
        if (_.raw.owner != null || _.raw.ptr != null) {
            unsafe { Bun__SM__utf8Drop(&_.raw); }
        }
        _.raw = new_raw;
    }

    ~init() {
        if (_.raw.owner != null || _.raw.ptr != null) {
            unsafe { Bun__SM__utf8Drop(&_.raw); }
            _.raw = Utf8GuardRaw{ ptr: null, len: 0, owner: null };
        }
    }
}

struct StringListGuard {
    handle: StringListHandle = null,

    fn take(*_): StringListHandle {
        const h = _.handle;
        _.handle = null;
        return h;
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__SM__stringListDrop(h); }
        }
    }
}

struct ArrayIterGuard {
    handle: ArrayIterHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__SM__arrayIterDrop(h); }
        }
    }
}

struct ParseErrGuard {
    handle: MappingParseErrHandle = null,

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__SM__parseErrDrop(h); }
        }
    }
}

pub struct JSSourceMap {
    sourcemap: ParsedSourceMapArcHandle = null,
    sources: StringListHandle = null,
    names: StringListHandle = null,

    fn estimated_size(): usize {
        const sources_len = if (_.sources != null) unsafe { Bun__SM__stringListLen(_.sources) } else 0;
        const elem_size = unsafe { Bun__SM__bunStringSizeOf() };
        const map_cost = if (_.sourcemap != null) unsafe { Bun__SM__arcMemoryCost(_.sourcemap) } else 0;
        return sources_len * elem_size + map_cost;
    }

    fn mapping_name_to_js(global: JSGlobalObjectPtr, m: MappingC): JSValue!SourceMapError {
        if (m.name_index >= 0) {
            const idx = @as(usize, @intCast(m.name_index));
            let name_raw = RawSlice{ ptr: null, len: 0 };
            if (unsafe { Bun__SM__arcGetName(_.sourcemap, m.name_index, &name_raw) }) {
                let out_val: JSValue = JSVALUE_UNDEFINED;
                if (!unsafe { Bun__SM__createUtf8ForJs(global, name_raw, &out_val) }) {
                    return SourceMapError.JsException;
                }
                return out_val;
            }
            if (_.names != null) {
                const names_len = unsafe { Bun__SM__stringListLen(_.names) };
                if (idx < names_len) {
                    const name_str = unsafe { Bun__SM__stringListGet(_.names, idx) };
                    let out_val: JSValue = JSVALUE_UNDEFINED;
                    if (!unsafe { Bun__SM__stringToJs(name_str, global, &out_val) }) {
                        return SourceMapError.JsException;
                    }
                    return out_val;
                }
            }
        }
        return JSVALUE_UNDEFINED;
    }

    fn source_name_to_js(global: JSGlobalObjectPtr, m: MappingC): JSValue!SourceMapError {
        if (m.source_index >= 0 && _.sources != null) {
            const idx = @as(usize, @intCast(m.source_index));
            const sources_len = unsafe { Bun__SM__stringListLen(_.sources) };
            if (idx < sources_len) {
                const src_str = unsafe { Bun__SM__stringListGet(_.sources, idx) };
                let out_val: JSValue = JSVALUE_UNDEFINED;
                if (!unsafe { Bun__SM__stringToJs(src_str, global, &out_val) }) {
                    return SourceMapError.JsException;
                }
                return out_val;
            }
        }
        return JSVALUE_UNDEFINED;
    }

    fn find_origin(
        cx: JsScopeHandle,
        line_number: JsLocalHandle,
        column_number: JsLocalHandle,
    ): JSValue!SourceMapError {
        const global = unsafe { Bun__SM__scopeGlobal(cx) };
        const lc = get_line_column(global, line_number, column_number)?;
        if (lc[0] < 0 || lc[1] < 0) {
            return unsafe { Bun__SM__createEmptyObject(global, 0) };
        }

        let m = std.mem.zeroes(MappingC);
        if (!unsafe { Bun__SM__arcFindMapping(_.sourcemap, lc[0], lc[1], &m) }) {
            return unsafe { Bun__SM__createEmptyObject(global, 0) };
        }

        const name = _.mapping_name_to_js(global, m)?;
        const source = _.source_name_to_js(global, m)?;
        return unsafe {
            Bun__createNodeModuleSourceMapOriginObject(
                global,
                name,
                Bun__SM__jsNumber(@floatFromInt(m.original_line)),
                Bun__SM__jsNumber(@floatFromInt(m.original_column)),
                source,
            )
        };
    }

    fn find_entry(
        cx: JsScopeHandle,
        line_offset: JsLocalHandle,
        column_offset: JsLocalHandle,
    ): JSValue!SourceMapError {
        const global = unsafe { Bun__SM__scopeGlobal(cx) };
        const lc = get_line_column(global, line_offset, column_offset)?;
        if (lc[0] < 0 || lc[1] < 0) {
            return unsafe { Bun__SM__createEmptyObject(global, 0) };
        }

        let m = std.mem.zeroes(MappingC);
        if (!unsafe { Bun__SM__arcFindMapping(_.sourcemap, lc[0], lc[1], &m) }) {
            return unsafe { Bun__SM__createEmptyObject(global, 0) };
        }

        const name = _.mapping_name_to_js(global, m)?;
        const source = _.source_name_to_js(global, m)?;
        return unsafe {
            Bun__createNodeModuleSourceMapEntryObject(
                global,
                Bun__SM__jsNumber(@floatFromInt(m.generated_line)),
                Bun__SM__jsNumber(@floatFromInt(m.generated_column)),
                Bun__SM__jsNumber(@floatFromInt(m.original_line)),
                Bun__SM__jsNumber(@floatFromInt(m.original_column)),
                source,
                name,
            )
        };
    }

    static fn constructor(
        cx: JsScopeHandle,
        structure: JsStructureHandle,
        payload_local: JsLocalHandle,
        options_local: JsLocalHandle,
    ): JsWrapperHandle!SourceMapError {
        const global = unsafe { Bun__SM__scopeGlobal(cx) };
        const payload = unsafe { Bun__SM__localToJs(payload_local) };
        const options = unsafe { Bun__SM__localToJs(options_local) };

        if (!unsafe { Bun__SM__validateObject(global, toRawSlice("payload"), payload) }) {
            return SourceMapError.JsException;
        }

        let line_lengths: JSValue = JSVALUE_ZERO;
        if (unsafe { Bun__SM__isObject(options) }) {
            let found_lengths = false;
            let lengths_val: JSValue = JSVALUE_ZERO;
            if (!unsafe {
                Bun__SM__getIfPropertyExists(
                    options,
                    global,
                    toRawSlice("lineLengths"),
                    &found_lengths,
                    &lengths_val,
                )
            }) {
                return SourceMapError.JsException;
            }
            if (found_lengths && unsafe { Bun__SM__isArray(lengths_val) }) {
                line_lengths = lengths_val;
            }
        }

        let found_mappings = false;
        let mappings_handle: BunStringHandle = null;
        if (!unsafe {
            Bun__SM__getStringishAllowEmpty(
                payload,
                global,
                toRawSlice("mappings"),
                &found_mappings,
                &mappings_handle,
            )
        }) {
            return SourceMapError.JsException;
        }
        if (!found_mappings) {
            unsafe {
                Bun__SM__throwInvalidArguments(global, toRawSlice("payload 'mappings' must be a string"));
            }
            return SourceMapError.InvalidArguments;
        }
        const mappings_guard = BunStringGuard{ handle: mappings_handle };

        let mappings_utf8_raw = Utf8GuardRaw{ ptr: null, len: 0, owner: null };
        unsafe { Bun__SM__stringToUtf8(mappings_guard.handle, &mappings_utf8_raw); }
        const mappings_utf8 = Utf8Guard{ raw: mappings_utf8_raw };

        let sources_guard = StringListGuard{ handle: unsafe { Bun__SM__stringListNew() } };
        let names_guard = StringListGuard{ handle: unsafe { Bun__SM__stringListNew() } };

        let found_sources = false;
        let sources_arr: JSValue = JSVALUE_ZERO;
        if (!unsafe {
            Bun__SM__getArray(payload, global, toRawSlice("sources"), &found_sources, &sources_arr)
        }) {
            return SourceMapError.JsException;
        }
        if (found_sources) {
            let iter_raw: ArrayIterHandle = null;
            if (!unsafe { Bun__SM__arrayIterInit(sources_arr, global, &iter_raw) }) {
                return SourceMapError.JsException;
            }
            const iter_guard = ArrayIterGuard{ handle: iter_raw };
            while (true) {
                let has_next = false;
                let elem: JSValue = JSVALUE_ZERO;
                if (!unsafe { Bun__SM__arrayIterNext(iter_guard.handle, &has_next, &elem) }) {
                    return SourceMapError.JsException;
                }
                if (!has_next) break;
                let s_handle: BunStringHandle = null;
                if (!unsafe { Bun__SM__stringFromJs(elem, global, &s_handle) }) {
                    return SourceMapError.JsException;
                }
                unsafe { Bun__SM__stringListPush(sources_guard.handle, s_handle); }
            }
        }

        let found_names = false;
        let names_arr: JSValue = JSVALUE_ZERO;
        if (!unsafe {
            Bun__SM__getArray(payload, global, toRawSlice("names"), &found_names, &names_arr)
        }) {
            return SourceMapError.JsException;
        }
        if (found_names) {
            let iter_raw: ArrayIterHandle = null;
            if (!unsafe { Bun__SM__arrayIterInit(names_arr, global, &iter_raw) }) {
                return SourceMapError.JsException;
            }
            const iter_guard = ArrayIterGuard{ handle: iter_raw };
            while (true) {
                let has_next = false;
                let elem: JSValue = JSVALUE_ZERO;
                if (!unsafe { Bun__SM__arrayIterNext(iter_guard.handle, &has_next, &elem) }) {
                    return SourceMapError.JsException;
                }
                if (!has_next) break;
                let s_handle: BunStringHandle = null;
                if (!unsafe { Bun__SM__stringFromJs(elem, global, &s_handle) }) {
                    return SourceMapError.JsException;
                }
                unsafe { Bun__SM__stringListPush(names_guard.handle, s_handle); }
            }
        }

        const sources_len = unsafe { Bun__SM__stringListLen(sources_guard.handle) };
        let parsed_arc: ParsedSourceMapArcHandle = null;
        let parse_err_raw: MappingParseErrHandle = null;
        const parsed_ok = unsafe {
            Bun__SM__parseMappings(
                toRawSlice(mappings_utf8.slice()),
                @as(i32, @intCast(sources_len)),
                true,
                true,
                &parsed_arc,
                &parse_err_raw,
            )
        };
        const parse_err_guard = ParseErrGuard{ handle: parse_err_raw };
        if (!parsed_ok) {
            unsafe { Bun__SM__throwSyntaxError(global, parse_err_guard.handle); }
            return SourceMapError.SyntaxError;
        }

        const wrapper = unsafe {
            Bun__SM__structureCreate(
                cx,
                structure,
                parsed_arc,
                sources_guard.take(),
                names_guard.take(),
            )
        };

        const global_after = unsafe { Bun__SM__scopeGlobal(cx) };
        const wrapper_js = unsafe { Bun__SM__wrapperToJs(wrapper) };
        unsafe { Bun__SM__payloadSetCached(wrapper_js, global_after, payload); }
        if (!unsafe { Bun__SM__isEmpty(line_lengths) }) {
            unsafe { Bun__SM__lineLengthsSetCached(wrapper_js, global_after, line_lengths); }
        }

        return wrapper;
    }

    ~init() {
        if (_.sourcemap != null) {
            const arc = _.sourcemap;
            _.sourcemap = null;
            unsafe { Bun__SM__arcDrop(arc); }
        }
        if (_.sources != null) {
            const s = _.sources;
            _.sources = null;
            unsafe { Bun__SM__stringListDrop(s); }
        }
        if (_.names != null) {
            const n = _.names;
            _.names = null;
            unsafe { Bun__SM__stringListDrop(n); }
        }
    }
}

pub fn find_source_map(
    cx: JsScopeHandle,
    path: JsLocalHandle,
): (JsWrapperHandle?)!SourceMapError {
    if (!ENABLE_SOURCE_MAPS.load(.monotonic)) {
        return null;
    }

    const global = unsafe { Bun__SM__scopeGlobal(cx) };
    const source_url_value = unsafe { Bun__SM__localToJs(path) };
    if (!unsafe { Bun__SM__isString(source_url_value) }) {
        return null;
    }

    let url_handle: BunStringHandle = null;
    if (!unsafe { Bun__SM__stringFromJs(source_url_value, global, &url_handle) }) {
        return SourceMapError.JsException;
    }
    let url_guard = BunStringGuard{ handle: url_handle };

    let utf8_raw = Utf8GuardRaw{ ptr: null, len: 0, owner: null };
    unsafe { Bun__SM__stringToUtf8(url_guard.handle, &utf8_raw); }
    let utf8_guard = Utf8Guard{ raw: utf8_raw };

    const initial_url = utf8_guard.slice();
    if (hasPrefix(initial_url, "node:") || hasPrefix(initial_url, "bun:") || hasPrefix(initial_url, "data:")) {
        return null;
    }

    if (scheme_idx := indexOfStr(initial_url, "://")) {
        if (std.mem.eql(u8, initial_url[0..scheme_idx], "file")) {
            const converted = unsafe { Bun__SM__pathFromFileUrl(url_guard.handle) };
            if (unsafe { Bun__SM__stringIsDead(converted) }) {
                unsafe {
                    Bun__SM__stringDrop(converted);
                    Bun__SM__throwInvalidUrl(global, toRawSlice(initial_url));
                }
                return SourceMapError.InvalidUrl;
            }
            // Replace the file:// URL with the absolute path.
            utf8_guard.reset(Utf8GuardRaw{ ptr: null, len: 0, owner: null });
            const old_url = url_guard.take();
            unsafe { Bun__SM__stringDrop(old_url); }
            url_guard.handle = converted;
            let new_utf8 = Utf8GuardRaw{ ptr: null, len: 0, owner: null };
            unsafe { Bun__SM__stringToUtf8(url_guard.handle, &new_utf8); }
            utf8_guard.reset(new_utf8);
        }
    }

    const final_url = utf8_guard.slice();
    const source_map = unsafe { Bun__SM__vmLookupSourceMap(global, toRawSlice(final_url)) };
    if (source_map == null) {
        return null;
    }

    utf8_guard.reset(Utf8GuardRaw{ ptr: null, len: 0, owner: null });
    const fake_sources = unsafe { Bun__SM__stringListFromSingle(url_guard.take()) };
    const empty_names = unsafe { Bun__SM__stringListNew() };
    return unsafe { Bun__SM__intoJs(cx, source_map, fake_sources, empty_names) };
}

fn get_line_column(
    global: JSGlobalObjectPtr,
    line_number: JsLocalHandle,
    column_number: JsLocalHandle,
): [2]i32!SourceMapError {
    let line: i32 = 0;
    let col: i32 = 0;
    const line_js = unsafe { Bun__SM__localToJs(line_number) };
    const col_js = unsafe { Bun__SM__localToJs(column_number) };
    if (!unsafe { Bun__SM__coerceToI32(line_js, global, &line) }) {
        return SourceMapError.JsException;
    }
    if (!unsafe { Bun__SM__coerceToI32(col_js, global, &col) }) {
        return SourceMapError.JsException;
    }
    const res: [2]i32 = [line, col];
    return res;
}
