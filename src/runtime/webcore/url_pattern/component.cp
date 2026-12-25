// Source: bun-v1.5.0 src/runtime/webcore/url_pattern/component.rs | Eco: bun-only

//! <https://urlpattern.spec.whatwg.org/#component>

pub type JsHeap = *!?;
pub type JsRegExp = *!?;
pub type BunString = *!?;
pub type PartsHandle = *!?;

pub err PatternError {
    TypeError,
    AllocError,
    PendingException,
}

pub const INVALID_REGEXP_MSG: string =
    "Unable to create RegExp object regular expression from provided URLPattern string.";

/// RegExp compilation flag bits matching `bun_jsc::regular_expression::Flags`.
pub enum RegExpFlag: u8 {
    IgnoreCase = 1 << 2,
    UnicodeSets = 1 << 6,
}

/// Component canonicalization encoding mode.
pub enum Encoding: u8 {
    Default = 0,
    Protocol = 1,
    Username = 2,
    Password = 3,
    Hostname = 4,
    IPv6Hostname = 5,
    Pathname = 6,
    OpaquePathname = 7,
    Search = 8,
    Hash = 9,
}

/// Parser options for URLPattern component compilation.
@c pub struct Options {
    delimiter_code_point: u8,
    prefix_code_point: u8,
    ignore_case: bool,
}

/// Latin-1 or UTF-16 encoded slice passed across the URLPattern/JSC boundary.
@c pub struct EncodedSlice {
    ptr: ([*]const u8!)?,
    len: usize,
    is_utf16: bool,

    static fn latin1(bytes: string): EncodedSlice {
        return EncodedSlice{
            ptr: bytes.ptr,
            len: bytes.len,
            is_utf16: false,
        };
    }
}

/// WHATWG URL special schemes (matching `canonicalize::SPECIAL_SCHEMES`).
pub const SPECIAL_SCHEMES: [6]string = [
    "ftp",
    "file",
    "http",
    "https",
    "ws",
    "wss",
];

pub @c {
    fn Bun__URLPattern__Parts__new(input: *const EncodedSlice!, options: *const Options!): PartsHandle;
    fn Bun__URLPattern__Parts__drop(parts: PartsHandle);
    fn Bun__URLPattern__Parts__parse(parts: PartsHandle, encoding: u8): u8;
    fn Bun__URLPattern__Parts__toRegexp(parts: PartsHandle, out_str: *BunString!): u8;
    fn Bun__URLPattern__Parts__toPatternString(parts: PartsHandle, out_str: *BunString!): u8;
    fn Bun__URLPattern__Parts__hasRegexpGroups(parts: PartsHandle): bool;
    fn Bun__URLPattern__Parts__groupNameCount(parts: PartsHandle): usize;
    fn Bun__URLPattern__Parts__groupNameAt(parts: PartsHandle, index: usize): EncodedSlice;

    fn Bun__String__cloneFromEncoded(slice: *const EncodedSlice!, out_str: *BunString!): bool;
    fn Bun__String__deref(str_handle: BunString);

    fn Bun__JsHeap__createRegExp(heap: JsHeap, pattern: BunString, flags: u8): JsRegExp;
    fn Bun__JsRegExp__test(
        reg_exp: JsRegExp,
        heap: JsHeap,
        input: *const EncodedSlice!,
        out_matched: *bool!,
    ): bool;
    fn Bun__JsRegExp__drop(reg_exp: JsRegExp);

    fn Bun__GroupNames__alloc(cap: usize): ([*]BunString!)?;
    fn Bun__GroupNames__free(ptr: ([*]BunString!)?, cap: usize);
}

fn mapPartsStatus(status: u8): PatternError? {
    if (status == 0) return null;
    if (status == 1) return error.TypeError;
    if (status == 2) return error.AllocError;
    return error.PendingException;
}

/// RAII wrapper over native `Parts` parser state.
struct PartsGuard {
    handle: PartsHandle = null,

    static fn create(input: *const EncodedSlice!, options: *const Options!): PartsGuard {
        const h = unsafe { Bun__URLPattern__Parts__new(input, options) };
        return PartsGuard{ handle: h };
    }

    ~init() {
        if (_.handle != null) {
            const h = _.handle;
            _.handle = null;
            unsafe { Bun__URLPattern__Parts__drop(h); }
        }
    }
}

/// SmallVec<[BunString; 16]> storing capture group names (empty string for numbered groups).
/// Deterministically frees all owned strings and any heap spill buffer in `~init()`.
pub struct GroupNames {
    inline_buf: [16]BunString = undefined,
    heap_ptr: ([*]BunString!)? = null,
    heap_cap: usize = 0,
    len: usize = 0,

    static fn init(): GroupNames {
        return GroupNames{
            inline_buf: undefined,
            heap_ptr: null,
            heap_cap: 0,
            len: 0,
        };
    }

    fn count(): usize {
        return _.len;
    }

    fn push(*_, name: BunString)!PatternError {
        if (_.heap_ptr == null && _.len < 16) {
            _.inline_buf[_.len] = name;
            _.len += 1;
            return;
        }
        if (_.heap_ptr == null) {
            const new_cap: usize = 32;
            const mem = unsafe { Bun__GroupNames__alloc(new_cap) };
            if (mem == null) {
                unsafe { Bun__String__deref(name); }
                return error.AllocError;
            }
            let dst = mem.?;
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { dst[i] = _.inline_buf[i]; }
            }
            unsafe { dst[_.len] = name; }
            _.heap_ptr = dst;
            _.heap_cap = new_cap;
            _.len += 1;
            return;
        }
        if (_.len >= _.heap_cap) {
            const new_cap = _.heap_cap * 2;
            const mem = unsafe { Bun__GroupNames__alloc(new_cap) };
            if (mem == null) {
                unsafe { Bun__String__deref(name); }
                return error.AllocError;
            }
            let dst = mem.?;
            const old = _.heap_ptr.?;
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                unsafe { dst[i] = old[i]; }
            }
            unsafe { Bun__GroupNames__free(old, _.heap_cap); }
            _.heap_ptr = dst;
            _.heap_cap = new_cap;
        }
        let buf = _.heap_ptr.?;
        unsafe { buf[_.len] = name; }
        _.len += 1;
    }

    ~init() {
        if (p := _.heap_ptr) {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const s = unsafe { p[i] };
                if (s != null) {
                    unsafe { Bun__String__deref(s); }
                }
            }
            _.heap_ptr = null;
            const cap = _.heap_cap;
            _.heap_cap = 0;
            _.len = 0;
            unsafe { Bun__GroupNames__free(p, cap); }
        } else {
            let i: usize = 0;
            while (i < _.len) : (i += 1) {
                const s = _.inline_buf[i];
                if (s != null) {
                    unsafe { Bun__String__deref(s); }
                }
            }
            _.len = 0;
        }
    }
}

/// Compiled URLPattern component holding its canonical pattern string, compiled RegExp, and flag.
pub struct Component {
    pattern: BunString = null,
    reg_exp: JsRegExp = null,
    has_regexp_groups: bool = false,

    /// <https://urlpattern.spec.whatwg.org/#compile-a-component>. Appends capture names to `group_names`.
    static fn compile(
        heap: JsHeap,
        input: EncodedSlice,
        encoding: Encoding,
        options: Options,
        group_names: *GroupNames,
    ): Component!PatternError {
        let local_input = input;
        let local_options = options;
        const parts = PartsGuard.create(unsafe { &local_input }, unsafe { &local_options });
        if (parts.handle == null) {
            return error.AllocError;
        }

        const parse_status = unsafe {
            Bun__URLPattern__Parts__parse(parts.handle, @intFromEnum(encoding))
        };
        if (err_val := mapPartsStatus(parse_status)) {
            return err_val;
        }

        const flags: u8 = if (options.ignore_case)
            @intFromEnum(RegExpFlag.UnicodeSets) | @intFromEnum(RegExpFlag.IgnoreCase)
        else
            @intFromEnum(RegExpFlag.UnicodeSets);

        let regexp_str: BunString = null;
        const regexp_status = unsafe {
            Bun__URLPattern__Parts__toRegexp(parts.handle, &regexp_str)
        };
        if (err_val := mapPartsStatus(regexp_status)) {
            return err_val;
        }

        const reg_exp = unsafe { Bun__JsHeap__createRegExp(heap, regexp_str, flags) };
        if (regexp_str != null) {
            unsafe { Bun__String__deref(regexp_str); }
        }
        if (reg_exp == null) {
            return error.TypeError;
        }

        let pattern: BunString = null;
        const pattern_status = unsafe {
            Bun__URLPattern__Parts__toPatternString(parts.handle, &pattern)
        };
        if (err_val := mapPartsStatus(pattern_status)) {
            unsafe { Bun__JsRegExp__drop(reg_exp); }
            return err_val;
        }

        const name_count = unsafe { Bun__URLPattern__Parts__groupNameCount(parts.handle) };
        let i: usize = 0;
        while (i < name_count) : (i += 1) {
            let encoded = unsafe { Bun__URLPattern__Parts__groupNameAt(parts.handle, i) };
            let cloned: BunString = null;
            const cloned_ok = unsafe { Bun__String__cloneFromEncoded(&encoded, &cloned) };
            if (!cloned_ok) {
                if (pattern != null) {
                    unsafe { Bun__String__deref(pattern); }
                }
                unsafe { Bun__JsRegExp__drop(reg_exp); }
                return error.AllocError;
            }
            group_names.push(cloned) catch |e| {
                if (pattern != null) {
                    unsafe { Bun__String__deref(pattern); }
                }
                unsafe { Bun__JsRegExp__drop(reg_exp); }
                return e;
            };
        }

        const has_groups = unsafe { Bun__URLPattern__Parts__hasRegexpGroups(parts.handle) };
        return Component{
            pattern: pattern,
            reg_exp: reg_exp,
            has_regexp_groups: has_groups,
        };
    }

    ~init() {
        if (_.pattern != null) {
            const p = _.pattern;
            _.pattern = null;
            unsafe { Bun__String__deref(p); }
        }
        if (_.reg_exp != null) {
            const r = _.reg_exp;
            _.reg_exp = null;
            unsafe { Bun__JsRegExp__drop(r); }
        }
    }
}

/// <https://urlpattern.spec.whatwg.org/#protocol-component-matches-a-special-scheme>
pub fn matchesSpecialScheme(heap: JsHeap, protocol: JsRegExp): bool!PatternError {
    for (scheme of SPECIAL_SCHEMES) {
        let encoded = EncodedSlice.latin1(scheme);
        let matched: bool = false;
        const ok = unsafe {
            Bun__JsRegExp__test(protocol, heap, &encoded, &matched)
        };
        if (!ok) {
            return error.PendingException;
        }
        if (matched) {
            return true;
        }
    }
    return false;
}
