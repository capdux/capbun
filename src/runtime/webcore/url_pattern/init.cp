// Source: bun-v1.5.0 src/runtime/webcore/url_pattern/init.rs | Eco: bun-only

//! <https://urlpattern.spec.whatwg.org/#canon-processing-for-init>

pub type BunString = *!?;
pub type ParsedUrlPtr = *!?;
pub type UrlPtr = *!?;

pub err PatternError {
    TypeError,
    AllocError,
    PendingException,
}

pub const INVALID_BASE_URL_MSG: string = "Invalid baseURL.";

/// URLPattern component kinds in canonical processing order.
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

pub const KIND_COUNT: usize = 8;

pub const ALL_KINDS: [KIND_COUNT]Kind = [
    Kind.Protocol,
    Kind.Username,
    Kind.Password,
    Kind.Hostname,
    Kind.Pathname,
    Kind.Port,
    Kind.Search,
    Kind.Hash,
];

/// Whether `URLPatternInit` is processed as a pattern or as a concrete URL.
pub enum InitType: u8 {
    Pattern = 0,
    Url = 1,
}

/// Latin-1 or UTF-16 encoded slice passed across the URLPattern/core boundary.
@c pub struct EncodedSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
    is_utf16: bool = false,

    static fn empty(): EncodedSlice {
        return EncodedSlice{ ptr: null, len: 0, is_utf16: false };
    }

    static fn latin1(bytes: string): EncodedSlice {
        return EncodedSlice{
            ptr: bytes.ptr,
            len: bytes.len,
            is_utf16: false,
        };
    }

    fn hasAsciiPrefix(prefix: string): bool {
        if (_.len < prefix.len) return false;
        return unsafe { Bun__EncodedSlice__startsWithAscii(_, prefix.ptr, prefix.len) };
    }
}

/// Component canonicalization encoding descriptor.
@c pub struct EncodingSpec {
    tag: u8 = 0,
    default_port: u16 = 0,
    has_default_port: bool = false,
}

pub @c {
    fn Bun__String__toEncodedSlice(s: BunString): EncodedSlice;
    fn Bun__String__deref(s: BunString);
    fn Bun__EncodedSlice__startsWithAscii(
        slice: EncodedSlice,
        prefix: [*]const u8!,
        prefix_len: usize,
    ): bool;
    fn Bun__URL__parseFromString(s: BunString): ParsedUrlPtr;
    fn Bun__URL__parsedAsUrl(parsed: ParsedUrlPtr): UrlPtr;
    fn Bun__URL__parsedDrop(parsed: ParsedUrlPtr);
    fn Bun__URL__hasOpaquePath(url: UrlPtr): bool;
    fn Bun__URL__pathname(url: UrlPtr): EncodedSlice;
    fn Bun__URL__componentOf(url: UrlPtr, kind: u8, out_owned: *BunString!, out_slice: *EncodedSlice!): bool;
    fn Bun__URLPattern__escapePatternString(slice: EncodedSlice, out: *BunString!): u8;
    fn Bun__URLPattern__lastSlashUtf8(slice: EncodedSlice, out_slash: *usize!, out_buf: *([*]const u8!)?, out_len: *usize!): bool;
    fn Bun__URLPattern__concatTwo(a: EncodedSlice, b: EncodedSlice, out: *BunString!): u8;
    fn Bun__URLPattern__encodingForPathname(protocol: EncodedSlice): EncodingSpec;
    fn Bun__URLPattern__defaultPort(protocol: EncodedSlice, out_port: *u16!): bool;
    fn Bun__URLPattern__withoutDelimiter(spec: EncodingSpec, slice: EncodedSlice): EncodedSlice;
    fn Bun__URLPattern__canonicalize(spec: EncodingSpec, slice: EncodedSlice, out: *BunString!): u8;
}

/// Owning `Parsed` URL storage with deterministic RAII cleanup.
pub struct ParsedUrl {
    ptr: ParsedUrlPtr = null,

    static fn empty(): ParsedUrl {
        return ParsedUrl{ ptr: null };
    }

    static fn parseFromString(s: BunString): ParsedUrl {
        const raw_ptr = unsafe { Bun__URL__parseFromString(s) };
        return ParsedUrl{ ptr: raw_ptr };
    }

    fn isPresent(): bool {
        return _.ptr != null;
    }

    fn take(*_): ParsedUrl {
        const out = ParsedUrl{ ptr: _.ptr };
        _.ptr = null;
        return out;
    }

    fn replace(*_, move next: ParsedUrl): UrlPtr {
        if (old := _.ptr) {
            _.ptr = null;
            unsafe { Bun__URL__parsedDrop(old); }
        }
        _.ptr = next.ptr;
        return unsafe { Bun__URL__parsedAsUrl(_.ptr) };
    }

    ~init() {
        if (p := _.ptr) {
            _.ptr = null;
            unsafe { Bun__URL__parsedDrop(p); }
        }
    }
}

/// Borrowed or owned text produced during `URLPatternInit` canonicalization.
pub struct Text {
    slice: EncodedSlice = EncodedSlice.empty(),
    owned: BunString = null,

    static fn borrowed(slice: EncodedSlice): Text {
        return Text{ slice: slice, owned: null };
    }

    static fn fromOwned(s: BunString): Text {
        const sl = unsafe { Bun__String__toEncodedSlice(s) };
        return Text{ slice: sl, owned: s };
    }

    static fn componentOf(base_url: UrlPtr, kind: Kind): Text {
        let out_owned: BunString = null;
        let out_slice = EncodedSlice.empty();
        const is_owned = unsafe {
            Bun__URL__componentOf(base_url, @intFromEnum(kind), &out_owned, &out_slice)
        };
        if (is_owned) {
            return Text.fromOwned(out_owned);
        }
        return Text.borrowed(out_slice);
    }

    fn get(): EncodedSlice {
        return _.slice;
    }

    fn take(*_): Text {
        const out = Text{ slice: _.slice, owned: _.owned };
        _.slice = EncodedSlice.empty();
        _.owned = null;
        return out;
    }

    fn assign(*_, move next: Text) {
        if (old := _.owned) {
            _.owned = null;
            unsafe { Bun__String__deref(old); }
        }
        _.slice = next.slice;
        _.owned = next.owned;
        next.owned = null;
    }

    ~init() {
        if (s := _.owned) {
            _.owned = null;
            unsafe { Bun__String__deref(s); }
        }
    }
}

/// Eight component slots holding canonicalized `Text` values with RAII teardown.
pub struct TextComponents {
    items: [KIND_COUNT]Text = [
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
        Text.borrowed(EncodedSlice.empty()),
    ],

    fn getSlice(kind: Kind): EncodedSlice {
        return _.items[@intFromEnum(kind)].get();
    }

    fn set(*_, kind: Kind, move value: Text) {
        _.items[@intFromEnum(kind)].assign(move value);
    }

    ~init() {
        let i: usize = 0;
        while (i < KIND_COUNT) : (i += 1) {
            _.items[i].~init();
        }
    }
}

/// Raw `URLPatternInit` dictionary strings borrowed from JS.
pub struct URLPatternInit {
    protocol: BunString = null,
    username: BunString = null,
    password: BunString = null,
    hostname: BunString = null,
    pathname: BunString = null,
    port: BunString = null,
    search: BunString = null,
    hash: BunString = null,
    base_url: BunString = null,
}

/// <https://urlpattern.spec.whatwg.org/#process-a-base-url-string>
pub fn processBaseUrlString(init_type: InitType, move text: Text): Text!PatternError {
    if (init_type == InitType.Url) {
        return text.take();
    }
    let escaped: BunString = null;
    const status = unsafe { Bun__URLPattern__escapePatternString(text.get(), &escaped) };
    if (status != 0 || escaped == null) return error.AllocError;
    return Text.fromOwned(escaped);
}

/// <https://urlpattern.spec.whatwg.org/#is-an-absolute-pathname>
pub fn isAbsolutePathname(init_type: InitType, pathname: EncodedSlice): bool {
    if (pathname.hasAsciiPrefix("/")) return true;
    if (init_type == InitType.Pattern) {
        return pathname.hasAsciiPrefix("\\/") || pathname.hasAsciiPrefix("{/");
    }
    return false;
}

/// Resolve a relative pathname against `base_url`.
pub fn resolvePathname(
    init_type: InitType,
    pathname: EncodedSlice,
    base_url: UrlPtr,
): Text!PatternError {
    if (!unsafe { Bun__URL__hasOpaquePath(base_url) } && !isAbsolutePathname(init_type, pathname)) {
        const raw_base_path = unsafe { Bun__URL__pathname(base_url) };
        let base_path = processBaseUrlString(init_type, Text.borrowed(raw_base_path))?;
        let slash: usize = 0;
        let utf8_ptr: ([*]const u8!)? = null;
        let utf8_len: usize = 0;
        if (unsafe { Bun__URLPattern__lastSlashUtf8(base_path.get(), &slash, &utf8_ptr, &utf8_len) }) {
            if (p := utf8_ptr) {
                const dir_slice = unsafe { p[0..(slash + 1)] };
                const directory = EncodedSlice.latin1(dir_slice);
                let out: BunString = null;
                const status = unsafe { Bun__URLPattern__concatTwo(directory, pathname, &out) };
                if (status != 0 || out == null) return error.AllocError;
                return Text.fromOwned(out);
            }
        }
    }
    return Text.borrowed(pathname);
}

fn encodingForKind(kind: Kind, protocol_slice: EncodedSlice): EncodingSpec {
    switch (kind) {
        .Protocol => return EncodingSpec{ tag: 1 },
        .Username => return EncodingSpec{ tag: 2 },
        .Password => return EncodingSpec{ tag: 3 },
        .Hostname => return EncodingSpec{ tag: 4 },
        .Pathname => return unsafe { Bun__URLPattern__encodingForPathname(protocol_slice) },
        .Port => {
            let port: u16 = 0;
            const has_port = unsafe { Bun__URLPattern__defaultPort(protocol_slice, &port) };
            return EncodingSpec{ tag: 8, default_port: port, has_default_port: has_port };
        },
        .Search => return EncodingSpec{ tag: 9 },
        .Hash => return EncodingSpec{ tag: 10 },
    }
}

/// Normalized `URLPatternInit` view ready for canonical processing.
pub struct Init {
    components: [KIND_COUNT](EncodedSlice?) = [null, null, null, null, null, null, null, null],
    base_url: BunString = null,

    static fn from(raw: URLPatternInit): Init {
        let out = Init{ base_url: raw.base_url };
        const fields: [KIND_COUNT]BunString = [
            raw.protocol,
            raw.username,
            raw.password,
            raw.hostname,
            raw.pathname,
            raw.port,
            raw.search,
            raw.hash,
        ];
        let i: usize = 0;
        while (i < KIND_COUNT) : (i += 1) {
            if (s := fields[i]) {
                out.components[i] = unsafe { Bun__String__toEncodedSlice(s) };
            }
        }
        return out;
    }

    fn isMissing(kind: Kind): bool {
        return _.components[@intFromEnum(kind)] == null;
    }

    /// Whether a component that is missing comes from the base URL.
    fn inherits(kind: Kind, init_type: InitType): bool {
        switch (kind) {
            .Protocol => return true,
            .Hostname => return _.isMissing(Kind.Protocol),
            .Port => return _.isMissing(Kind.Protocol) && _.isMissing(Kind.Hostname),
            .Username => {
                if (init_type == InitType.Pattern) return false;
                return _.isMissing(Kind.Protocol) && _.isMissing(Kind.Hostname) && _.isMissing(Kind.Port);
            },
            .Pathname => {
                return _.isMissing(Kind.Protocol) && _.isMissing(Kind.Hostname) && _.isMissing(Kind.Port);
            },
            .Password => {
                if (init_type == InitType.Pattern) return false;
                return _.isMissing(Kind.Protocol)
                    && _.isMissing(Kind.Hostname)
                    && _.isMissing(Kind.Port)
                    && _.isMissing(Kind.Username);
            },
            .Search => {
                return _.isMissing(Kind.Protocol)
                    && _.isMissing(Kind.Hostname)
                    && _.isMissing(Kind.Port)
                    && _.isMissing(Kind.Pathname);
            },
            .Hash => {
                return _.isMissing(Kind.Protocol)
                    && _.isMissing(Kind.Hostname)
                    && _.isMissing(Kind.Port)
                    && _.isMissing(Kind.Pathname)
                    && _.isMissing(Kind.Search);
            },
        }
    }

    /// <https://urlpattern.spec.whatwg.org/#process-a-urlpatterninit>.
    /// `storage` takes the base URL. What is missing stays as it is in `result`.
    fn process(
        init_type: InitType,
        storage: *ParsedUrl,
        result: *TextComponents,
    )!PatternError {
        let base_url: UrlPtr = null;
        if (raw_base := _.base_url) {
            let parsed = ParsedUrl.parseFromString(raw_base);
            if (!parsed.isPresent()) {
                return error.TypeError;
            }
            base_url = storage.replace(parsed.take());
        }

        for (kind of ALL_KINDS) {
            const idx = @intFromEnum(kind);
            const value_opt = _.components[idx];
            if (value := value_opt) {
                const protocol_slice = result.getSlice(Kind.Protocol);
                const spec = encodingForKind(kind, protocol_slice);
                let text = Text.borrowed(EncodedSlice.empty());
                if (kind == Kind.Pathname && base_url != null) {
                    let resolved = resolvePathname(init_type, value, base_url)?;
                    text.assign(move resolved);
                } else {
                    const stripped = unsafe { Bun__URLPattern__withoutDelimiter(spec, value) };
                    text.assign(Text.borrowed(stripped));
                }
                if (init_type == InitType.Pattern) {
                    result.set(kind, text.take());
                } else {
                    let canon: BunString = null;
                    const status = unsafe { Bun__URLPattern__canonicalize(spec, text.get(), &canon) };
                    if (status == 1) return error.TypeError;
                    if (status != 0 || canon == null) return error.AllocError;
                    result.set(kind, Text.fromOwned(canon));
                }
            } else {
                if (base_url != null && _.inherits(kind, init_type)) {
                    let inherited = Text.componentOf(base_url, kind);
                    let processed = processBaseUrlString(init_type, inherited.take())?;
                    result.set(kind, processed.take());
                }
            }
        }
    }
}
