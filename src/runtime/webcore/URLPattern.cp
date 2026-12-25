// Source: bun-v1.5.0 src/runtime/webcore/URLPattern.rs | Eco: bun-only

//! <https://urlpattern.spec.whatwg.org/>

import * as url_canon from "./url_pattern/canonicalize.cp";
import * as url_comp from "./url_pattern/component.cp";
import * as url_ctor from "./url_pattern/constructor_string.cp";
import * as url_init from "./url_pattern/init.cp";

pub type JsHeap = *!?;
pub type JsStructure = *!?;
pub type JsWrapper = *!?;
pub type JsRegExp = *!?;
pub type JsLocal = *!?;
pub type BunString = *!?;
pub type CapturesHandle = *!?;

pub const KIND_COUNT: usize = 8;

pub err URLPatternError {
    TypeError,
    EmptyName,
    OutOfMemory,
    PendingException,
}

pub enum Kind: u8 {
    Protocol = 0,
    Username = 1,
    Password = 2,
    Hostname = 3,
    Pathname = 4,
    Port = 5,
    Search = 6,
    Hash = 7,
}

@c pub struct RangeU32 {
    start: u32 = 0,
    end: u32 = 0,
}

@c pub struct URLPatternOptions {
    ignore_case: bool = false,
}

pub union(enum) URLPatternInput {
    none: void,
    str: BunString,
    init_val: url_init.URLPatternInit,
}

@c pub struct URLPatternComponentResult {
    input: JsLocal = null,
    groups: JsLocal = null,
}

@c pub struct URLPatternResult {
    protocol: URLPatternComponentResult = URLPatternComponentResult{},
    username: URLPatternComponentResult = URLPatternComponentResult{},
    password: URLPatternComponentResult = URLPatternComponentResult{},
    hostname: URLPatternComponentResult = URLPatternComponentResult{},
    port: URLPatternComponentResult = URLPatternComponentResult{},
    pathname: URLPatternComponentResult = URLPatternComponentResult{},
    search: URLPatternComponentResult = URLPatternComponentResult{},
    hash: URLPatternComponentResult = URLPatternComponentResult{},
    inputs: JsLocal = null,
}

pub @c {
    fn Bun__String__clone(s: BunString): BunString;
    fn Bun__String__deref(s: BunString);
    fn Bun__String__isEmpty(s: BunString): bool;
    fn Bun__String__toEncodedSlice(s: BunString): url_init.EncodedSlice;

    fn Bun__URL__parseFromStringWithBase(url: BunString, base: url_init.ParsedUrlPtr): url_init.ParsedUrlPtr;

    fn Bun__JsHeap__throwTypeError(heap: JsHeap, ptr: ([*]const u8!)?, len: usize);
    fn Bun__JsHeap__throwOom(heap: JsHeap);
    fn Bun__JsHeap__createStringFromBun(heap: JsHeap, s: BunString, out: *JsLocal!): bool;
    fn Bun__JsHeap__createStringFromEncoded(heap: JsHeap, slice: url_init.EncodedSlice, out: *JsLocal!): bool;
    fn Bun__JsHeap__createEmptyObject(heap: JsHeap): JsLocal;
    fn Bun__JsHeap__createArray1(heap: JsHeap, first: JsLocal, out: *JsLocal!): bool;
    fn Bun__JsHeap__createArray2(heap: JsHeap, first: JsLocal, second: JsLocal, out: *JsLocal!): bool;
    fn Bun__JsHeap__undefined(): JsLocal;

    fn Bun__URLPatternInit__intoJs(realm: JsHeap, init_val: *const url_init.URLPatternInit!, out: *JsLocal!): bool;
    fn Bun__URLPattern__wrapperRealm(wrapper: JsWrapper, heap: JsHeap): JsHeap;
    fn Bun__URLPattern__structureCreate(structure: JsStructure, heap: JsHeap, pattern: *URLPattern!): JsWrapper;

    fn Bun__URLPattern__setRegExpSlot(wrapper: JsWrapper, heap: JsHeap, kind: u8, reg_exp: JsRegExp);
    fn Bun__URLPattern__getRegExpSlot(wrapper: JsWrapper, heap: JsHeap, kind: u8): JsRegExp;

    fn Bun__URLPattern__Captures__new(): CapturesHandle;
    fn Bun__URLPattern__Captures__drop(cap: CapturesHandle);
    fn Bun__URLPattern__Captures__len(cap: CapturesHandle): usize;
    fn Bun__URLPattern__Captures__get(cap: CapturesHandle, index: usize, out_start: *i32!, out_end: *i32!): bool;
    fn Bun__JsRegExp__exec(
        reg_exp: JsRegExp,
        heap: JsHeap,
        input: url_init.EncodedSlice,
        captures: CapturesHandle,
        out_matched: *bool!,
    ): bool;

    fn Bun__JsHeap__objectPutNamed(
        heap: JsHeap,
        obj: JsLocal,
        name: BunString,
        value: JsLocal,
    ): bool;
    fn Bun__JsHeap__objectPutIndex(
        heap: JsHeap,
        obj: JsLocal,
        index: u32,
        value: JsLocal,
    ): bool;
}

/// Owned `BunString` handle with deterministic RAII release.
pub struct OwnedString {
    handle: BunString = null,

    static fn empty(): OwnedString {
        return OwnedString{ handle: null };
    }

    static fn fromRaw(handle: BunString): OwnedString {
        return OwnedString{ handle: handle };
    }

    fn cloneRaw(): BunString {
        if (h := _.handle) return unsafe { Bun__String__clone(h) };
        const null_str: BunString = null;
        return null_str;
    }

    ~init() {
        if (h := _.handle) {
            _.handle = null;
            unsafe { Bun__String__deref(h); }
        }
    }
}

/// RAII storage for 8 `CapturesHandle` slots.
struct CapturesSet {
    slots: [KIND_COUNT]CapturesHandle = [null, null, null, null, null, null, null, null],

    static fn create(): CapturesSet {
        let cs = CapturesSet{};
        let i: usize = 0;
        while (i < KIND_COUNT) : (i += 1) {
            cs.slots[i] = unsafe { Bun__URLPattern__Captures__new() };
        }
        return cs;
    }

    ~init() {
        let i: usize = 0;
        while (i < KIND_COUNT) : (i += 1) {
            if (h := _.slots[i]) {
                _.slots[i] = null;
                unsafe { Bun__URLPattern__Captures__drop(h); }
            }
        }
    }
}

fn throwTypeError(heap: JsHeap, msg: string): URLPatternError {
    unsafe { Bun__JsHeap__throwTypeError(heap, msg.ptr, msg.len); }
    return error.TypeError;
}

fn throwEmptyNameError(heap: JsHeap, position: usize): URLPatternError {
    let buf: [128]u8 = undefined;
    const msg = std.fmt.bufPrint(
        buf[0..128],
        "Name position {d} is less than name start {d}",
        .{ position, position },
    ) catch "Empty group name";
    return throwTypeError(heap, msg);
}

fn toCompSlice(s: url_init.EncodedSlice): url_comp.EncodedSlice {
    return url_comp.EncodedSlice{ ptr: s.ptr, len: s.len, is_utf16: s.is_utf16 };
}

fn toCtorSlice(s: url_init.EncodedSlice): url_ctor.EncodedSlice {
    return url_ctor.EncodedSlice{ ptr: s.ptr, len: s.len, is_utf16: s.is_utf16 };
}

fn fromCtorSlice(s: url_ctor.EncodedSlice): url_init.EncodedSlice {
    return url_init.EncodedSlice{ ptr: s.ptr, len: s.len, is_utf16: s.is_utf16 };
}

fn toCanonSlice(s: url_init.EncodedSlice): url_canon.EncodedSlice {
    return url_canon.EncodedSlice{ ptr: s.ptr, len: s.len, is_utf16: s.is_utf16 };
}

fn sliceCharAt(s: url_init.EncodedSlice, idx: usize): u16 {
    return toCanonSlice(s).charAt(idx);
}

fn sliceSub(s: url_init.EncodedSlice, start: usize, end: usize): url_init.EncodedSlice {
    const cs = toCanonSlice(s).substringWithLen(start, end);
    return url_init.EncodedSlice{ ptr: cs.ptr, len: cs.len, is_utf16: cs.is_utf16 };
}

/// An optional `+`, then ASCII digits and nothing else, fitting in `u16`.
pub fn parseU16(text: url_init.EncodedSlice): u16? {
    let start: usize = 0;
    if (text.len > 0 && sliceCharAt(text, 0) == '+') {
        start = 1;
    }
    if (start >= text.len) return null;
    let number: u32 = 0;
    let idx = start;
    while (idx < text.len) : (idx += 1) {
        const ch = sliceCharAt(text, idx);
        if (ch < '0' || ch > '9') return null;
        number = number * 10 + @as(u32, ch - '0');
        if (number > 65535) return null;
    }
    return @as(u16, @intCast(number));
}

/// <https://urlpattern.spec.whatwg.org/#hostname-pattern-is-an-ipv6-address>
pub fn isIpv6HostnamePattern(hostname: url_init.EncodedSlice): bool {
    if (hostname.len < 2) return false;
    return hostname.hasAsciiPrefix("[")
        || hostname.hasAsciiPrefix("{[")
        || hostname.hasAsciiPrefix("\\[");
}

/// What the constructor, `test` and `exec` take.
pub struct Inputs {
    input: URLPatternInput = URLPatternInput{ none: undefined },
    base_url: BunString = null,

    fn parseUrl(
        heap: JsHeap,
        storage: *url_init.ParsedUrl,
        has_result: *bool,
        result: *url_init.TextComponents,
    ): void!URLPatternError {
        has_result.* = false;
        switch (_.input) {
            .str url_str => {
                if (_.base_url == null) {
                    storage.* = url_init.ParsedUrl.parseFromString(url_str);
                } else {
                    const base_parsed = url_init.ParsedUrl.parseFromString(_.base_url);
                    if (base_parsed.isPresent()) {
                        const raw = unsafe { Bun__URL__parseFromStringWithBase(url_str, base_parsed.ptr) };
                        storage.* = url_init.ParsedUrl{ ptr: raw };
                    } else {
                        storage.* = url_init.ParsedUrl.empty();
                    }
                }
                if (storage.isPresent()) {
                    const url_ptr = storage.asUrl();
                    let k: usize = 0;
                    while (k < KIND_COUNT) : (k += 1) {
                        const kind = url_init.ALL_KINDS[k];
                        result.set(kind, url_init.Text.componentOf(url_ptr, kind));
                    }
                    has_result.* = true;
                }
                return;
            },
            else => {},
        }
        if (_.base_url != null) {
            return throwTypeError(
                heap,
                "Base URL string is provided with a URLPatternInit. If URLPatternInit is provided, please use URLPatternInit.baseURL property instead",
            );
        }
        let k: usize = 0;
        while (k < KIND_COUNT) : (k += 1) {
            result.set(url_init.ALL_KINDS[k], url_init.Text.empty());
        }
        has_result.* = true;
        switch (_.input) {
            .init_val raw_init => {
                const init_obj = url_init.Init.from(raw_init);
                init_obj.process(url_init.InitType.Url, storage, result) catch {
                    has_result.* = false;
                };
            },
            else => {},
        }
    }

    fn intoJs(heap: JsHeap, wrapper: JsWrapper): JsLocal!URLPatternError {
        const realm = unsafe { Bun__URLPattern__wrapperRealm(wrapper, heap) };
        let input_js: JsLocal = null;
        switch (_.input) {
            .str url_str => {
                if (!unsafe { Bun__JsHeap__createStringFromBun(heap, url_str, &input_js) }) {
                    return error.PendingException;
                }
            },
            .init_val raw_init => {
                if (!unsafe { Bun__URLPatternInit__intoJs(realm, &raw_init, &input_js) }) {
                    return error.PendingException;
                }
            },
            .none => {
                input_js = unsafe { Bun__JsHeap__createEmptyObject(realm) };
            },
        }
        let arr: JsLocal = null;
        if (b := _.base_url) {
            let base_js: JsLocal = null;
            if (!unsafe { Bun__JsHeap__createStringFromBun(heap, b, &base_js) }) {
                return error.PendingException;
            }
            if (!unsafe { Bun__JsHeap__createArray2(heap, input_js, base_js, &arr) }) {
                return error.PendingException;
            }
        } else {
            if (!unsafe { Bun__JsHeap__createArray1(heap, input_js, &arr) }) {
                return error.PendingException;
            }
        }
        return arr;
    }
}

fn compileComponent(
    heap: JsHeap,
    text: url_init.EncodedSlice,
    encoding: url_comp.Encoding,
    opts: url_comp.Options,
    group_names: *url_comp.GroupNames,
    out_pattern: *OwnedString,
    out_has_regexp_groups: *bool,
): JsRegExp!URLPatternError {
    const comp_slice = toCompSlice(text);
    const compiled = url_comp.Component.compile(heap, comp_slice, encoding, opts, group_names) catch |e| {
        if (e == error.AllocError) {
            unsafe { Bun__JsHeap__throwOom(heap); }
            return error.OutOfMemory;
        }
        if (e == error.PendingException) return error.PendingException;
        return throwTypeError(heap, url_comp.INVALID_REGEXP_MSG);
    };
    out_pattern.* = OwnedString.fromRaw(compiled.pattern);
    if (compiled.has_regexp_groups) out_has_regexp_groups.* = true;
    return compiled.reg_exp;
}

/// The regular expressions are stored in internal fields of the JS wrapper object.
pub struct URLPattern {
    patterns: [KIND_COUNT]OwnedString = [
        OwnedString.empty(), OwnedString.empty(), OwnedString.empty(), OwnedString.empty(),
        OwnedString.empty(), OwnedString.empty(), OwnedString.empty(), OwnedString.empty(),
    ],
    group_names: url_comp.GroupNames = url_comp.GroupNames{},
    group_names_of: [KIND_COUNT]RangeU32 = [
        RangeU32{}, RangeU32{}, RangeU32{}, RangeU32{},
        RangeU32{}, RangeU32{}, RangeU32{}, RangeU32{},
    ],
    has_regexp_groups: bool = false,

    static fn constructor(
        heap: JsHeap,
        structure: JsStructure,
        input: URLPatternInput,
        options: URLPatternOptions,
    ): JsWrapper!URLPatternError {
        const inputs = Inputs{ input: input, base_url: null };
        return URLPattern.create(heap, structure, inputs, options);
    }

    static fn constructorWithBaseUrl(
        heap: JsHeap,
        structure: JsStructure,
        input: URLPatternInput,
        base_url: BunString,
        options: URLPatternOptions,
    ): JsWrapper!URLPatternError {
        const inputs = Inputs{ input: input, base_url: base_url };
        return URLPattern.create(heap, structure, inputs, options);
    }

    /// <https://urlpattern.spec.whatwg.org/#url-pattern-create>
    static fn create(
        heap: JsHeap,
        structure: JsStructure,
        inputs: Inputs,
        options: URLPatternOptions,
    ): JsWrapper!URLPatternError {
        let init_obj = url_init.Init{};
        switch (inputs.input) {
            .str input_str => {
                const enc = unsafe { Bun__String__toEncodedSlice(input_str) };
                const parsed = url_ctor.parse(heap, toCtorSlice(enc)) catch {
                    return throwTypeError(heap, "Invalid constructor string.");
                };
                const proto_present = parsed.present[0];
                const proto_empty = !proto_present || parsed.values[0].len == 0;
                if (inputs.base_url == null && proto_empty) {
                    return throwTypeError(
                        heap,
                        "Relative constructor string must have additional baseURL argument.",
                    );
                }
                let k: usize = 0;
                while (k < KIND_COUNT) : (k += 1) {
                    if (parsed.present[k]) {
                        init_obj.has_component[k] = true;
                        init_obj.components[k] = fromCtorSlice(parsed.values[k]);
                    }
                }
                init_obj.base_url = inputs.base_url;
            },
            .init_val raw_init => {
                if (inputs.base_url != null) {
                    return throwTypeError(
                        heap,
                        "Constructor with a URLPatternInit should have a null baseURL argument.",
                    );
                }
                init_obj = url_init.Init.from(raw_init);
            },
            .none => {
                if (inputs.base_url != null) {
                    return throwTypeError(
                        heap,
                        "Constructor with a URLPatternInit should have a null baseURL argument.",
                    );
                }
            },
        }

        let storage = url_init.ParsedUrl.empty();
        let texts = url_init.TextComponents{};
        let wi: usize = 0;
        while (wi < KIND_COUNT) : (wi += 1) {
            texts.set(url_init.ALL_KINDS[wi], url_init.Text.wildcard());
        }
        init_obj.process(url_init.InitType.Pattern, &storage, &texts) catch |e| {
            if (e == error.AllocError) {
                unsafe { Bun__JsHeap__throwOom(heap); }
                return error.OutOfMemory;
            }
            if (e == error.PendingException) return error.PendingException;
            return throwTypeError(heap, url_init.INVALID_BASE_URL_MSG);
        };

        const port_opt = parseU16(texts.getSlice(url_init.Kind.Port));
        if (port_val := port_opt) {
            const def_port = url_canon.defaultPort(toCanonSlice(texts.getSlice(url_init.Kind.Protocol)));
            if (dp := def_port) {
                if (dp == port_val) {
                    texts.set(url_init.Kind.Port, url_init.Text.empty());
                }
            }
        }

        let pat = URLPattern{};
        const def_opts = url_comp.Options{ delimiter_code_point: 0, prefix_code_point: 0, ignore_case: false };
        const host_opts = url_comp.Options{ delimiter_code_point: '.', prefix_code_point: 0, ignore_case: false };
        const path_opts = url_comp.Options{ delimiter_code_point: '/', prefix_code_point: '/', ignore_case: options.ignore_case };
        const case_opts = url_comp.Options{ delimiter_code_point: 0, prefix_code_point: 0, ignore_case: options.ignore_case };

        let reg_exps: [KIND_COUNT]JsRegExp = [null, null, null, null, null, null, null, null];
        const encodings: [3]url_comp.Encoding = [
            url_comp.Encoding.Protocol,
            url_comp.Encoding.Username,
            url_comp.Encoding.Password,
        ];
        let ci: usize = 0;
        while (ci < 3) : (ci += 1) {
            const start = @as(u32, @intCast(pat.group_names.len));
            reg_exps[ci] = compileComponent(
                heap,
                texts.getSlice(url_init.ALL_KINDS[ci]),
                encodings[ci],
                def_opts,
                &pat.group_names,
                &pat.patterns[ci],
                &pat.has_regexp_groups,
            )?;
            pat.group_names_of[ci] = RangeU32{ start: start, end: @as(u32, @intCast(pat.group_names.len)) };
        }

        const host_start = @as(u32, @intCast(pat.group_names.len));
        const host_slice = texts.getSlice(url_init.Kind.Hostname);
        const host_enc = if (isIpv6HostnamePattern(host_slice)) url_comp.Encoding.IPv6Hostname else url_comp.Encoding.Hostname;
        reg_exps[3] = compileComponent(heap, host_slice, host_enc, host_opts, &pat.group_names, &pat.patterns[3], &pat.has_regexp_groups)?;
        pat.group_names_of[3] = RangeU32{ start: host_start, end: @as(u32, @intCast(pat.group_names.len)) };

        const port_start = @as(u32, @intCast(pat.group_names.len));
        reg_exps[5] = compileComponent(heap, texts.getSlice(url_init.Kind.Port), url_comp.Encoding.Default, def_opts, &pat.group_names, &pat.patterns[5], &pat.has_regexp_groups)?;
        pat.group_names_of[5] = RangeU32{ start: port_start, end: @as(u32, @intCast(pat.group_names.len)) };

        const is_special = url_comp.matchesSpecialScheme(heap, reg_exps[0]) catch {
            return error.PendingException;
        };
        const path_start = @as(u32, @intCast(pat.group_names.len));
        if (is_special) {
            reg_exps[4] = compileComponent(heap, texts.getSlice(url_init.Kind.Pathname), url_comp.Encoding.Pathname, path_opts, &pat.group_names, &pat.patterns[4], &pat.has_regexp_groups)?;
        } else {
            reg_exps[4] = compileComponent(heap, texts.getSlice(url_init.Kind.Pathname), url_comp.Encoding.OpaquePathname, case_opts, &pat.group_names, &pat.patterns[4], &pat.has_regexp_groups)?;
        }
        pat.group_names_of[4] = RangeU32{ start: path_start, end: @as(u32, @intCast(pat.group_names.len)) };

        const search_start = @as(u32, @intCast(pat.group_names.len));
        reg_exps[6] = compileComponent(heap, texts.getSlice(url_init.Kind.Search), url_comp.Encoding.Search, case_opts, &pat.group_names, &pat.patterns[6], &pat.has_regexp_groups)?;
        pat.group_names_of[6] = RangeU32{ start: search_start, end: @as(u32, @intCast(pat.group_names.len)) };

        const hash_start = @as(u32, @intCast(pat.group_names.len));
        reg_exps[7] = compileComponent(heap, texts.getSlice(url_init.Kind.Hash), url_comp.Encoding.Hash, case_opts, &pat.group_names, &pat.patterns[7], &pat.has_regexp_groups)?;
        pat.group_names_of[7] = RangeU32{ start: hash_start, end: @as(u32, @intCast(pat.group_names.len)) };

        const wrapper = unsafe { Bun__URLPattern__structureCreate(structure, heap, &pat) };
        let si: usize = 0;
        while (si < KIND_COUNT) : (si += 1) {
            unsafe { Bun__URLPattern__setRegExpSlot(wrapper, heap, @as(u8, @intCast(si)), reg_exps[si]); }
        }
        return wrapper;
    }

    fn getProtocol(): BunString { return _.patterns[0].cloneRaw(); }
    fn getUsername(): BunString { return _.patterns[1].cloneRaw(); }
    fn getPassword(): BunString { return _.patterns[2].cloneRaw(); }
    fn getHostname(): BunString { return _.patterns[3].cloneRaw(); }
    fn getPathname(): BunString { return _.patterns[4].cloneRaw(); }
    fn getPort(): BunString { return _.patterns[5].cloneRaw(); }
    fn getSearch(): BunString { return _.patterns[6].cloneRaw(); }
    fn getHash(): BunString { return _.patterns[7].cloneRaw(); }
    fn getHasRegExpGroups(): bool { return _.has_regexp_groups; }

    static fn matches(
        wrapper: JsWrapper,
        heap: JsHeap,
        url: url_init.TextComponents,
        captures: (*CapturesSet)?,
    ): bool!URLPatternError {
        let k: usize = 0;
        while (k < KIND_COUNT) : (k += 1) {
            const reg_exp = unsafe { Bun__URLPattern__getRegExpSlot(wrapper, heap, @as(u8, @intCast(k))) };
            const cap_slot: CapturesHandle = if (cs := captures) cs.slots[k] else null;
            let matched = false;
            if (!unsafe { Bun__JsRegExp__exec(reg_exp, heap, url.getSlice(url_init.ALL_KINDS[k]), cap_slot, &matched) }) {
                return error.PendingException;
            }
            if (!matched) return false;
        }
        return true;
    }

    fn testPattern(
        wrapper: JsWrapper,
        heap: JsHeap,
        input: URLPatternInput,
        base_url: BunString,
    ): bool!URLPatternError {
        const inputs = Inputs{ input: input, base_url: base_url };
        let storage = url_init.ParsedUrl.empty();
        let has_texts = false;
        let texts = url_init.TextComponents{};
        inputs.parseUrl(heap, &storage, &has_texts, &texts)?;
        if (!has_texts) return false;
        return URLPattern.matches(wrapper, heap, texts, null);
    }

    /// <https://urlpattern.spec.whatwg.org/#url-pattern-match>
    fn exec(
        wrapper: JsWrapper,
        heap: JsHeap,
        input: URLPatternInput,
        base_url: BunString,
    ): (URLPatternResult?)!URLPatternError {
        const inputs = Inputs{ input: input, base_url: base_url };
        let storage = url_init.ParsedUrl.empty();
        let has_texts = false;
        let texts = url_init.TextComponents{};
        inputs.parseUrl(heap, &storage, &has_texts, &texts)?;
        if (!has_texts) return null;

        let captures = CapturesSet.create();
        const ok = URLPattern.matches(wrapper, heap, texts, &captures)?;
        if (!ok) return null;

        const realm = unsafe { Bun__URLPattern__wrapperRealm(wrapper, heap) };
        let comp_res: [KIND_COUNT]URLPatternComponentResult = [
            URLPatternComponentResult{}, URLPatternComponentResult{}, URLPatternComponentResult{}, URLPatternComponentResult{},
            URLPatternComponentResult{}, URLPatternComponentResult{}, URLPatternComponentResult{}, URLPatternComponentResult{},
        ];
        let k: usize = 0;
        while (k < KIND_COUNT) : (k += 1) {
            const rng = _.group_names_of[k];
            comp_res[k] = createComponentResult(
                realm,
                texts.getSlice(url_init.ALL_KINDS[k]),
                _.group_names,
                rng,
                captures.slots[k],
            )?;
        }
        const inputs_js = inputs.intoJs(heap, wrapper)?;
        return URLPatternResult{
            protocol: comp_res[0],
            username: comp_res[1],
            password: comp_res[2],
            hostname: comp_res[3],
            pathname: comp_res[4],
            port: comp_res[5],
            search: comp_res[6],
            hash: comp_res[7],
            inputs: inputs_js,
        };
    }

    ~init() {
        let i: usize = 0;
        while (i < KIND_COUNT) : (i += 1) {
            _.patterns[i].~init();
        }
        _.group_names.~init();
    }
}

/// <https://urlpattern.spec.whatwg.org/#create-a-component-match-result>
fn createComponentResult(
    heap: JsHeap,
    text: url_init.EncodedSlice,
    group_names: url_comp.GroupNames,
    range: RangeU32,
    captures: CapturesHandle,
): URLPatternComponentResult!URLPatternError {
    let input_js: JsLocal = null;
    if (!unsafe { Bun__JsHeap__createStringFromEncoded(heap, text, &input_js) }) {
        return error.PendingException;
    }
    const groups = unsafe { Bun__JsHeap__createEmptyObject(heap) };
    const cap_len = unsafe { Bun__URLPattern__Captures__len(captures) };
    const name_start = @as(usize, range.start);
    const name_end = @as(usize, range.end);
    let numbered: u32 = 0;
    let i: usize = 0;
    while (i < cap_len) : (i += 1) {
        let c_start: i32 = -1;
        let c_end: i32 = -1;
        * = unsafe { Bun__URLPattern__Captures__get(captures, i, &c_start, &c_end) };

        let val_js: JsLocal = unsafe { Bun__JsHeap__undefined() };
        if (c_start >= 0) {
            const first = @as(usize, @intCast(c_start));
            const last = if (c_end < c_start)
                text.len
            else if (@as(usize, @intCast(c_end)) < text.len)
                @as(usize, @intCast(c_end))
            else
                text.len;
            if (first == 0 && last == text.len) {
                val_js = input_js;
            } else {
                const sub_start = if (first < last) first else last;
                const sub = sliceSub(text, sub_start, last);
                if (!unsafe { Bun__JsHeap__createStringFromEncoded(heap, sub, &val_js) }) {
                    return error.PendingException;
                }
            }
        }

        const name_idx = name_start + i;
        if (name_idx < name_end && group_names.ptr != null) {
            const name_h = unsafe { group_names.ptr.?[name_idx] };
            if (name_h != null && !unsafe { Bun__String__isEmpty(name_h) }) {
                if (!unsafe { Bun__JsHeap__objectPutNamed(heap, groups, name_h, val_js) }) {
                    return error.PendingException;
                }
            } else {
                if (!unsafe { Bun__JsHeap__objectPutIndex(heap, groups, numbered, val_js) }) {
                    return error.PendingException;
                }
                numbered += 1;
            }
        } else {
            if (!unsafe { Bun__JsHeap__objectPutNamed(heap, groups, null, val_js) }) {
                return error.PendingException;
            }
        }
    }
    return URLPatternComponentResult{ input: input_js, groups: groups };
}
