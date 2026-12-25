// Source: bun-v1.5.0 src/runtime/webcore/url_pattern/canonicalize.rs | Eco: standalone

//! <https://urlpattern.spec.whatwg.org/#canon-encoding-callbacks>

pub type BunStringHandle = *!?;
pub type ParsedUrlHandle = *!?;
pub type UrlHandle = *!?;

pub err PatternError {
    OutOfMemory,
    InvalidProtocol,
    InvalidHost,
    InvalidIPv6Host,
    InvalidPort,
    InvalidOpaquePath,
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

pub enum UrlPartKind: u8 {
    Protocol = 0,
    EncodedUsername = 1,
    EncodedPassword = 2,
    Host = 3,
    Pathname = 4,
    PathnameSkip2 = 5,
    Query = 6,
    FragmentIdentifier = 7,
}

pub enum EncodingKind: u8 {
    Protocol = 0,
    Username = 1,
    Password = 2,
    Hostname = 3,
    IPv6Hostname = 4,
    Port = 5,
    Pathname = 6,
    OpaquePathname = 7,
    Search = 8,
    Hash = 9,
}

pub struct SpecialScheme {
    name: string,
    default_port: u16?,
}

pub const SPECIAL_SCHEMES: [6]SpecialScheme = [
    SpecialScheme{ name: "ftp", default_port: 21 },
    SpecialScheme{ name: "file", default_port: null },
    SpecialScheme{ name: "http", default_port: 80 },
    SpecialScheme{ name: "https", default_port: 443 },
    SpecialScheme{ name: "ws", default_port: 80 },
    SpecialScheme{ name: "wss", default_port: 443 },
];

/// Latin-1 or UTF-16 encoded slice.
@c pub struct EncodedSlice {
    ptr: ([*]const u8!)? = null,
    len: usize = 0,
    is_utf16: bool = false,

    static fn empty(): EncodedSlice {
        return EncodedSlice{};
    }

    static fn latin1(bytes: string): EncodedSlice {
        return EncodedSlice{
            ptr: bytes.ptr,
            len: bytes.len,
            is_utf16: false,
        };
    }

    fn isEmpty(): bool {
        return _.len == 0;
    }

    fn is16Bit(): bool {
        return _.is_utf16;
    }

    fn charAt(index: usize): u16 {
        if (_.ptr == null || index >= _.len) {
            return 0;
        }
        if (!_.is_utf16) {
            return u16(unsafe { _.ptr.?[index] });
        }
        const lo = u16(unsafe { _.ptr.?[index * 2] });
        const hi = u16(unsafe { _.ptr.?[index * 2 + 1] });
        return lo | (hi << 8);
    }

    fn substring(start: usize): EncodedSlice {
        if (start >= _.len) {
            return EncodedSlice.empty();
        }
        return _.substringWithLen(start, _.len - start);
    }

    fn substringWithLen(start: usize, sub_len: usize): EncodedSlice {
        if (_.ptr == null || start >= _.len || sub_len == 0) {
            return EncodedSlice.empty();
        }
        const avail = _.len - start;
        const actual = if (sub_len < avail) sub_len else avail;
        const byte_offset = if (_.is_utf16) start * 2 else start;
        return EncodedSlice{
            ptr: unsafe { _.ptr.? + byte_offset },
            len: actual,
            is_utf16: _.is_utf16,
        };
    }

    fn hasAsciiPrefix(prefix: string): bool {
        if (prefix.len > _.len) {
            return false;
        }
        let i: usize = 0;
        while (i < prefix.len) : (i += 1) {
            if (_.charAt(i) != u16(prefix[i])) {
                return false;
            }
        }
        return true;
    }

    fn eqAscii(other: string): bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < other.len) : (i += 1) {
            if (_.charAt(i) != u16(other[i])) {
                return false;
            }
        }
        return true;
    }

    fn indexOfByte(needle: u8): usize? {
        const target = u16(needle);
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.charAt(i) == target) {
                return i;
            }
        }
        return null;
    }
}

pub @c {
    fn Bun__String__maxLength(): usize;
    fn Bun__String__isDead(s: BunStringHandle): bool;
    fn Bun__String__deref(s: BunStringHandle);
    fn Bun__String__toEncodedSlice(s: BunStringHandle): EncodedSlice;
    fn Bun__String__createUninitializedLatin1(
        len: usize,
        out_units: *([*]u8!)?!,
    ): BunStringHandle;
    fn Bun__String__createUninitializedUtf16(
        len: usize,
        out_units: *([*]u16!)?!,
    ): BunStringHandle;

    fn Bun__URL__parseFromString(s: BunStringHandle): ParsedUrlHandle;
    fn Bun__URL__parseStaticDummy(): ParsedUrlHandle;
    fn Bun__URL__destroy(url: ParsedUrlHandle);
    fn Bun__URL__protocolSlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__usernameOwned(url: UrlHandle): BunStringHandle;
    fn Bun__URL__passwordOwned(url: UrlHandle): BunStringHandle;
    fn Bun__URL__encodedUsernameSlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__encodedPasswordSlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__hostSlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__pathnameSlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__portValue(url: UrlHandle): i32;
    fn Bun__URL__querySlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__fragmentSlice(url: UrlHandle): EncodedSlice;
    fn Bun__URL__setUsername(url: ParsedUrlHandle, value: EncodedSlice);
    fn Bun__URL__setPassword(url: ParsedUrlHandle, value: EncodedSlice);
    fn Bun__URL__setHost(url: ParsedUrlHandle, value: EncodedSlice): bool;
    fn Bun__URL__setPathname(url: ParsedUrlHandle, value: EncodedSlice);
    fn Bun__URL__setQuery(url: ParsedUrlHandle, value: EncodedSlice);
    fn Bun__URL__setFragmentIdentifier(url: ParsedUrlHandle, value: EncodedSlice);
}

pub struct OwnedString {
    raw: BunStringHandle = null,

    fn toEncodedSlice(): EncodedSlice {
        if (_.raw == null) {
            return EncodedSlice.empty();
        }
        return unsafe { Bun__String__toEncodedSlice(_.raw) };
    }

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__String__deref(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct ParsedUrl {
    raw: ParsedUrlHandle = null,

    ~init() {
        if (_.raw != null) {
            unsafe {
                Bun__URL__destroy(_.raw);
            }
            _.raw = null;
        }
    }
}

pub struct PortDigits {
    buf: [5]u8 = undefined,
    len: usize = 0,

    static fn fromPort(port: u16?): PortDigits {
        let out = PortDigits{};
        if (p := port) {
            let tmp: [5]u8 = undefined;
            let count: usize = 0;
            let n: u16 = p;
            if (n == 0) {
                out.buf[0] = '0';
                out.len = 1;
                return out;
            }
            while (n > 0) {
                tmp[count] = '0' + u8(n % 10);
                count += 1;
                n /= 10;
            }
            let i: usize = 0;
            while (i < count) : (i += 1) {
                out.buf[i] = tmp[count - 1 - i];
            }
            out.len = count;
        }
        return out;
    }
}

pub enum TextKind: u8 {
    Borrowed = 0,
    Owned = 1,
    PartOf = 2,
    Digits = 3,
}

/// Latin-1 or UTF-16, and what holds it.
pub struct Text {
    kind: TextKind = .Borrowed,
    borrowed: EncodedSlice = EncodedSlice{},
    owned: OwnedString = OwnedString{},
    parsed: ParsedUrl = ParsedUrl{},
    part_kind: UrlPartKind = .Protocol,
    digits: PortDigits = PortDigits{},

    static fn empty(): Text {
        return Text{
            kind: .Borrowed,
            borrowed: EncodedSlice.empty(),
        };
    }

    static fn wildcard(): Text {
        return Text{
            kind: .Borrowed,
            borrowed: EncodedSlice.latin1("*"),
        };
    }

    static fn fromPort(port: u16?): Text {
        return Text{
            kind: .Digits,
            digits: PortDigits.fromPort(port),
        };
    }

    static fn componentOf(url: UrlHandle, kind: Kind): Text {
        return switch (kind) {
            .Protocol => Text{
                kind: .Borrowed,
                borrowed: unsafe { Bun__URL__protocolSlice(url) },
            },
            .Username => Text{
                kind: .Owned,
                owned: OwnedString{ raw: unsafe { Bun__URL__usernameOwned(url) } },
            },
            .Password => Text{
                kind: .Owned,
                owned: OwnedString{ raw: unsafe { Bun__URL__passwordOwned(url) } },
            },
            .Hostname => Text{
                kind: .Borrowed,
                borrowed: unsafe { Bun__URL__hostSlice(url) },
            },
            .Pathname => Text{
                kind: .Borrowed,
                borrowed: unsafe { Bun__URL__pathnameSlice(url) },
            },
            .Port => {
                const raw_port = unsafe { Bun__URL__portValue(url) };
                const opt_port: u16? = if (raw_port >= 0 && raw_port <= 65535)
                    u16(raw_port)
                else
                    null;
                return Text.fromPort(opt_port);
            },
            .Search => Text{
                kind: .Borrowed,
                borrowed: unsafe { Bun__URL__querySlice(url) },
            },
            .Hash => Text{
                kind: .Borrowed,
                borrowed: unsafe { Bun__URL__fragmentSlice(url) },
            },
        };
    }

    fn get(*_): EncodedSlice {
        return switch (_.kind) {
            .Borrowed => _.borrowed,
            .Owned => _.owned.toEncodedSlice(),
            .PartOf => switch (_.part_kind) {
                .Protocol => unsafe { Bun__URL__protocolSlice(_.parsed.raw) },
                .EncodedUsername => unsafe { Bun__URL__encodedUsernameSlice(_.parsed.raw) },
                .EncodedPassword => unsafe { Bun__URL__encodedPasswordSlice(_.parsed.raw) },
                .Host => unsafe { Bun__URL__hostSlice(_.parsed.raw) },
                .Pathname => unsafe { Bun__URL__pathnameSlice(_.parsed.raw) },
                .PathnameSkip2 => unsafe { Bun__URL__pathnameSlice(_.parsed.raw) }.substring(2),
                .Query => unsafe { Bun__URL__querySlice(_.parsed.raw) },
                .FragmentIdentifier => unsafe { Bun__URL__fragmentSlice(_.parsed.raw) },
            },
            .Digits => EncodedSlice{
                ptr: _.digits.buf[0.._.digits.len].ptr,
                len: _.digits.len,
                is_utf16: false,
            },
        };
    }

    ~init() {}
}

/// `null` for a scheme that is not special.
fn canonSpecialScheme(protocol: EncodedSlice): SpecialScheme? {
    let i: usize = 0;
    while (i < SPECIAL_SCHEMES.len) : (i += 1) {
        if (protocol.eqAscii(SPECIAL_SCHEMES[i].name)) {
            return SPECIAL_SCHEMES[i];
        }
    }
    return null;
}

pub fn defaultPort(protocol: EncodedSlice): u16? {
    if (scheme := canonSpecialScheme(protocol)) {
        return scheme.default_port;
    }
    return null;
}

pub fn allocated(move s: OwnedString): OwnedString!PatternError {
    if (s.raw == null || unsafe { Bun__String__isDead(s.raw) }) {
        return error.OutOfMemory;
    }
    return move s;
}

fn canonCheckLength(length: usize)!PatternError {
    if (length > unsafe { Bun__String__maxLength() }) {
        return error.OutOfMemory;
    }
}

/// Concatenates slices into a single `OwnedString` (Latin-1 fast path, UTF-16 fallback).
pub fn concat(pieces: []const EncodedSlice): OwnedString!PatternError {
    let total_len: usize = 0;
    let any_utf16 = false;
    let i: usize = 0;
    while (i < pieces.len) : (i += 1) {
        total_len += pieces[i].len;
        if (pieces[i].is16Bit()) {
            any_utf16 = true;
        }
    }
    if (!any_utf16) {
        let units_ptr: ([*]u8!)? = null;
        const raw_out = OwnedString{
            raw: unsafe { Bun__String__createUninitializedLatin1(total_len, &units_ptr) },
        };
        const out = allocated(move raw_out)?;
        if (units_ptr != null) {
            let start: usize = 0;
            i = 0;
            while (i < pieces.len) : (i += 1) {
                const p = pieces[i];
                let j: usize = 0;
                while (j < p.len) : (j += 1) {
                    unsafe {
                        units_ptr.?[start + j] = u8(p.charAt(j));
                    }
                }
                start += p.len;
            }
        }
        return move out;
    }

    let units16_ptr: ([*]u16!)? = null;
    const raw_out16 = OwnedString{
        raw: unsafe { Bun__String__createUninitializedUtf16(total_len, &units16_ptr) },
    };
    const out16 = allocated(move raw_out16)?;
    if (units16_ptr != null) {
        let start: usize = 0;
        i = 0;
        while (i < pieces.len) : (i += 1) {
            const p = pieces[i];
            let j: usize = 0;
            while (j < p.len) : (j += 1) {
                unsafe {
                    units16_ptr.?[start + j] = p.charAt(j);
                }
            }
            start += p.len;
        }
    }
    return move out16;
}

fn canonConcatWithinLimit(
    first: EncodedSlice,
    second: EncodedSlice,
): OwnedString!PatternError {
    canonCheckLength(first.len + second.len)?;
    const pieces: [2]EncodedSlice = [first, second];
    return concat(pieces[0..2]);
}

fn canonDummyUrl(): ParsedUrl {
    return ParsedUrl{ raw: unsafe { Bun__URL__parseStaticDummy() } };
}

pub fn withoutPrefix(value: EncodedSlice, prefix: u8): EncodedSlice {
    if (value.len > 0 && value.charAt(0) == u16(prefix)) {
        return value.substring(1);
    }
    return value;
}

fn canonWithoutSuffix(value: EncodedSlice, suffix: u8): EncodedSlice {
    if (value.len > 0 && value.charAt(value.len - 1) == u16(suffix)) {
        return value.substringWithLen(0, value.len - 1);
    }
    return value;
}

/// The query state of the URL parser, with a state override, does not end at a `#`.
fn canonSetQuery(url: *ParsedUrl, value: EncodedSlice)!PatternError {
    const starts_q = value.hasAsciiPrefix("?");
    const has_hash = value.indexOfByte('#') != null;
    if (!starts_q && !has_hash) {
        unsafe {
            Bun__URL__setQuery(url.raw, value);
        }
        return;
    }
    let hash_count: usize = 0;
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        if (value.charAt(i) == '#') {
            hash_count += 1;
        }
    }
    const new_len = 1 + value.len + hash_count * 2;
    canonCheckLength(new_len)?;

    if (!value.is16Bit()) {
        let units: ([*]u8!)? = null;
        const raw_out = OwnedString{
            raw: unsafe { Bun__String__createUninitializedLatin1(new_len, &units) },
        };
        const out = allocated(move raw_out)?;
        if (units != null) {
            let dst: usize = 0;
            unsafe {
                units.?[dst] = '?';
            }
            dst += 1;
            i = 0;
            while (i < value.len) : (i += 1) {
                const c = u8(value.charAt(i));
                if (c == '#') {
                    unsafe {
                        units.?[dst] = '%';
                        units.?[dst + 1] = '2';
                        units.?[dst + 2] = '3';
                    }
                    dst += 3;
                } else {
                    unsafe {
                        units.?[dst] = c;
                    }
                    dst += 1;
                }
            }
        }
        unsafe {
            Bun__URL__setQuery(url.raw, out.toEncodedSlice());
        }
        return;
    }

    let units16: ([*]u16!)? = null;
    const raw_out16 = OwnedString{
        raw: unsafe { Bun__String__createUninitializedUtf16(new_len, &units16) },
    };
    const out16 = allocated(move raw_out16)?;
    if (units16 != null) {
        let dst: usize = 0;
        unsafe {
            units16.?[dst] = '?';
        }
        dst += 1;
        i = 0;
        while (i < value.len) : (i += 1) {
            const c = value.charAt(i);
            if (c == '#') {
                unsafe {
                    units16.?[dst] = '%';
                    units16.?[dst + 1] = '2';
                    units16.?[dst + 2] = '3';
                }
                dst += 3;
            } else {
                unsafe {
                    units16.?[dst] = c;
                }
                dst += 1;
            }
        }
    }
    unsafe {
        Bun__URL__setQuery(url.raw, out16.toEncodedSlice());
    }
}

/// The port state of the URL parser, with a state override. `null` if there is no digit.
fn canonParsePort(value: EncodedSlice): u16?!PatternError {
    let port: u16? = null;
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const unit = value.charAt(i);
        if (unit == '\t' || unit == '\n' || unit == '\r') {
            continue;
        }
        if (unit >= '0' && unit <= '9') {
            const cur: u32 = if (p := port) u32(p) else 0;
            const next: u32 = cur * 10 + u32(unit - '0');
            if (next > 65535) {
                return error.InvalidPort;
            }
            port = u16(next);
        } else if (port == null) {
            return error.InvalidPort;
        } else {
            break;
        }
    }
    return port;
}

fn canonIsAsciiHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

pub struct Encoding {
    kind: EncodingKind = .Protocol,
    default_port: u16? = null,

    static fn ofPathname(protocol: EncodedSlice): Encoding {
        if (protocol.isEmpty() || canonSpecialScheme(protocol) != null) {
            return Encoding{ kind: .Pathname };
        }
        return Encoding{ kind: .OpaquePathname };
    }

    fn withoutDelimiter(value: EncodedSlice): EncodedSlice {
        return switch (_.kind) {
            .Protocol => canonWithoutSuffix(value, ':'),
            .Search => withoutPrefix(value, '?'),
            .Hash => withoutPrefix(value, '#'),
            else => value,
        };
    }

    /// The result is ASCII.
    fn canonicalize(value: EncodedSlice): Text!PatternError {
        if (value.isEmpty()) {
            return Text.empty();
        }
        switch (_.kind) {
            .Protocol => {
                const combined = canonConcatWithinLimit(value, EncodedSlice.latin1("://w/"))?;
                const parsed = ParsedUrl{
                    raw: unsafe { Bun__URL__parseFromString(combined.raw) },
                };
                if (parsed.raw == null) {
                    return error.InvalidProtocol;
                }
                return Text{
                    kind: .PartOf,
                    parsed: move parsed,
                    part_kind: .Protocol,
                };
            },
            .Username => {
                const url = canonDummyUrl();
                unsafe {
                    Bun__URL__setUsername(url.raw, value);
                }
                return Text{
                    kind: .PartOf,
                    parsed: move url,
                    part_kind: .EncodedUsername,
                };
            },
            .Password => {
                const url = canonDummyUrl();
                unsafe {
                    Bun__URL__setPassword(url.raw, value);
                }
                return Text{
                    kind: .PartOf,
                    parsed: move url,
                    part_kind: .EncodedPassword,
                };
            },
            .Hostname => {
                const url = canonDummyUrl();
                if (!unsafe { Bun__URL__setHost(url.raw, value) }) {
                    return error.InvalidHost;
                }
                return Text{
                    kind: .PartOf,
                    parsed: move url,
                    part_kind: .Host,
                };
            },
            .IPv6Hostname => {
                let units: ([*]u8!)? = null;
                const raw_out = OwnedString{
                    raw: unsafe { Bun__String__createUninitializedLatin1(value.len, &units) },
                };
                const out = allocated(move raw_out)?;
                let i: usize = 0;
                while (i < value.len) : (i += 1) {
                    const unit = value.charAt(i);
                    if (unit > 0xFF) {
                        return error.InvalidIPv6Host;
                    }
                    let c = u8(unit);
                    if (!canonIsAsciiHexDigit(c) && c != '[' && c != ']' && c != ':') {
                        return error.InvalidIPv6Host;
                    }
                    if (c >= 'A' && c <= 'F') {
                        c += 32;
                    }
                    if (units != null) {
                        unsafe {
                            units.?[i] = c;
                        }
                    }
                }
                return Text{
                    kind: .Owned,
                    owned: move out,
                };
            },
            .Port => {
                const parsed_port = canonParsePort(value)?;
                if (p := parsed_port) {
                    if (def := _.default_port) {
                        if (p == def) {
                            return Text.fromPort(null);
                        }
                    }
                    return Text.fromPort(p);
                }
                return Text.fromPort(null);
            },
            .Pathname => {
                if (value.hasAsciiPrefix("/")) {
                    canonCheckLength(value.len)?;
                    const url = canonDummyUrl();
                    unsafe {
                        Bun__URL__setPathname(url.raw, value);
                    }
                    return Text{
                        kind: .PartOf,
                        parsed: move url,
                        part_kind: .Pathname,
                    };
                }
                const prefixed = canonConcatWithinLimit(EncodedSlice.latin1("/-"), value)?;
                const url = canonDummyUrl();
                unsafe {
                    Bun__URL__setPathname(url.raw, prefixed.toEncodedSlice());
                }
                return Text{
                    kind: .PartOf,
                    parsed: move url,
                    part_kind: .PathnameSkip2,
                };
            },
            .OpaquePathname => {
                const combined = canonConcatWithinLimit(EncodedSlice.latin1("a:"), value)?;
                const parsed = ParsedUrl{
                    raw: unsafe { Bun__URL__parseFromString(combined.raw) },
                };
                if (parsed.raw == null) {
                    return error.InvalidOpaquePath;
                }
                return Text{
                    kind: .PartOf,
                    parsed: move parsed,
                    part_kind: .Pathname,
                };
            },
            .Search => {
                let url = canonDummyUrl();
                canonSetQuery(*url, value)?;
                return Text{
                    kind: .PartOf,
                    parsed: move url,
                    part_kind: .Query,
                };
            },
            .Hash => {
                const url = canonDummyUrl();
                unsafe {
                    Bun__URL__setFragmentIdentifier(url.raw, value);
                }
                return Text{
                    kind: .PartOf,
                    parsed: move url,
                    part_kind: .FragmentIdentifier,
                };
            },
        }
    }
}
