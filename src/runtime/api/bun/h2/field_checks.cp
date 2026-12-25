// Source: bun-v1.5.0 src/runtime/api/bun/h2/field_checks.rs | Eco: standalone

//! The checks nghttp2 makes on the fields of one inbound header block (RFC 9113 §8.2 and §8.3).

pub enum Role: u8 {
    Client = 0,
    Server = 1,
}

pub enum RequestMethod: u8 {
    Other = 0,
    Head = 1,
    Connect = 2,

    static fn fromMethod(value: []const u8): RequestMethod {
        if (eqBytes(value, "HEAD")) return .Head;
        if (eqBytes(value, "CONNECT")) return .Connect;
        return .Other;
    }
}

const METHOD: u8 = 1;
const SCHEME: u8 = 2;
const AUTHORITY: u8 = 4;
const PATH: u8 = 8;
const STATUS: u8 = 16;
const PROTOCOL: u8 = 32;
const UNKNOWN: u8 = 64;

const AUTHORITY_EXTRA: string = "!$%&'()*+,-.:;=[]_~";
const SCHEME_EXTRA: string = "+-.";

fn eqBytes(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn toAsciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqIgnoreAsciiCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toAsciiLower(a[i]) != toAsciiLower(b[i])) return false;
    }
    return true;
}

fn isAsciiAlpha(c: u8): bool {
    return (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z');
}

fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

fn isAsciiAlnum(c: u8): bool {
    return isAsciiAlpha(c) || isAsciiDigit(c);
}

fn isAsciiUpper(c: u8): bool {
    return c >= 'A' && c <= 'Z';
}

fn containsByte(haystack: []const u8, needle: u8): bool {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (haystack[i] == needle) return true;
    }
    return false;
}

/// RFC 9110 §5.6.2 `tchar`.
fn isTokenChar(c: u8): bool {
    if (isAsciiAlnum(c)) return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

fn parseContentLengthStrict(value: []const u8): u64? {
    if (value.len == 0) return null;
    let n: u64 = 0;
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        if (!isAsciiDigit(c)) return null;
        const digit = @as(u64, c - '0');
        if (n > (std.math.maxInt(u64) - digit) / 10) return null;
        n = n * 10 + digit;
    }
    return n;
}

/// A response `:status`: three digits, 100 to 999, and never 101 (RFC 9113 §8.6).
fn parseStatusPseudoHeader(value: []const u8): u16? {
    if (value.len != 3) return null;
    const a = value[0];
    const b = value[1];
    const c = value[2];
    if (a < '1' || a > '9' || !isAsciiDigit(b) || !isAsciiDigit(c)) return null;
    const status = @as(u16, a - '0') * 100 + @as(u16, b - '0') * 10 + @as(u16, c - '0');
    if (status == 101) return null;
    return status;
}

fn isMalformedName(name: []const u8): bool {
    const rest = if (name.len > 0 && name[0] == ':') name[1..] else name;
    if (rest.len == 0) return true;
    let i: usize = 0;
    while (i < rest.len) : (i += 1) {
        const c = rest[i];
        if (!isTokenChar(c) || isAsciiUpper(c)) return true;
    }
    return false;
}

/// Returns true if `value` has a NUL, CR or LF (§8.2.1).
fn isMalformedValue(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        if (c == 0 || c == '\r' || c == '\n') return true;
    }
    return false;
}

/// Returns true if `value` has a control byte other than HTAB (RFC 9110 §5.5).
fn hasControlByte(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        if ((c < ' ' && c != '\t') || c == 0x7f) return true;
    }
    return false;
}

/// Returns true if `value` starts or ends with SP or HTAB (§8.2.1).
fn hasEdgeWhitespace(value: []const u8): bool {
    if (value.len == 0) return false;
    const first = value[0];
    const last = value[value.len - 1];
    return first == ' ' || first == '\t' || last == ' ' || last == '\t';
}

/// Returns true for the connection-specific fields that make a block malformed (§8.2.2).
fn isConnectionSpecific(name: []const u8): bool {
    return eqBytes(name, "connection")
        || eqBytes(name, "keep-alive")
        || eqBytes(name, "proxy-connection")
        || eqBytes(name, "transfer-encoding")
        || eqBytes(name, "upgrade");
}

fn allAlnumOrExtra(value: []const u8, extra: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        if (!isAsciiAlnum(c) && !containsByte(extra, c)) return false;
    }
    return true;
}

/// nghttp2_check_method, nghttp2_check_path, check_scheme, check_authority and parse_status_code.
fn isValidPseudoValue(bit: u8, value: []const u8): bool {
    if (bit == METHOD) {
        let i: usize = 0;
        while (i < value.len) : (i += 1) {
            if (!isTokenChar(value[i])) return false;
        }
        return true;
    }
    if (bit == PATH) {
        let i: usize = 0;
        while (i < value.len) : (i += 1) {
            const c = value[i];
            if (c <= ' ' || c == 0x7f) return false;
        }
        return true;
    }
    if (bit == SCHEME) {
        return value.len > 0 && isAsciiAlpha(value[0]) && allAlnumOrExtra(value, SCHEME_EXTRA);
    }
    if (bit == AUTHORITY) {
        return allAlnumOrExtra(value, AUTHORITY_EXTRA);
    }
    if (bit == STATUS) {
        return parseStatusPseudoHeader(value) != null;
    }
    return true;
}

fn isAllSpaceOrTab(value: []const u8): bool {
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        if (c != ' ' && c != '\t') return false;
    }
    return true;
}

/// The part of a message that a block holds (§8.1).
pub enum Section: u8 {
    Request = 0,
    /// The block arrived in a PUSH_PROMISE, so it's a request although a client receives it.
    PromisedRequest = 1,
    /// Also a block that arrives on a closed stream.
    Response = 2,
    Trailers = 3,

    fn opensStream(): bool {
        return _ == .Request || _ == .PromisedRequest;
    }
}

/// What the frame and the session say about a block before its first field.
pub struct BlockKind {
    role: Role = .Server,
    section: Section = .Request,
    /// Our SETTINGS_ENABLE_CONNECT_PROTOCOL. Like nghttp2, the submitted value counts, not the ACKed one.
    connect_protocol_enabled: bool = false,
    strict_whitespace: bool = false,
    /// SETTINGS_MAX_HEADER_LIST_SIZE counts name + value + 32 per field (§10.5.1).
    max_list_size: usize = 0,
    max_fields: usize = 0,
}

pub struct FieldChecks {
    kind: BlockKind = BlockKind{},
    list_size: usize = 0,
    field_count: usize = 0,
    seen_regular: bool = false,
    seen_pseudo: u8 = 0,
    saw_options: bool = false,
    http_scheme: bool = false,
    origin_form: bool = false,
    asterisk_form: bool = false,
    /// The list is over a size limit. The rest of the block is only decoded to keep the HPACK table in sync.
    rejected: bool = false,
    malformed: bool = false,
    saw_connect: bool = false,
    saw_host: bool = false,
    informational: bool = false,
    /// `:status` is 204 or 304.
    no_body_status: bool = false,
    method: RequestMethod = .Other,
    content_length: u64? = null,

    /// `saw_host` is true if an earlier block of the stream had a `host`.
    static fn init(kind: BlockKind, saw_host: bool, malformed: bool): FieldChecks {
        return FieldChecks{
            kind: kind,
            saw_host: saw_host,
            malformed: malformed,
        };
    }

    fn isRequestLike(): bool {
        return _.kind.role == .Server || _.kind.section == .PromisedRequest;
    }

    /// Returns true if the field is to be delivered.
    fn accept(*_, name: []const u8, value: []const u8): bool {
        _.list_size += name.len + value.len + 32;
        _.field_count += 1;
        if (_.rejected || _.list_size > _.kind.max_list_size || _.field_count > _.kind.max_fields) {
            _.rejected = true;
            return false;
        }
        if (_.malformed) {
            return false;
        }
        // A CR or LF that reached the application could split a header when it proxies to HTTP/1.
        if (isMalformedName(name) || isMalformedValue(value)) {
            _.malformed = true;
            return false;
        }
        let keep = true;
        if (name.len > 0 && name[0] == ':') {
            _.pseudoHeader(name[1..], value);
        } else {
            keep = _.regularField(name, value);
        }
        return keep && !_.malformed;
    }

    fn pseudoHeader(*_, name: []const u8, value: []const u8) {
        let bit: u8 = UNKNOWN;
        if (eqBytes(name, "method")) {
            bit = METHOD;
        } else if (eqBytes(name, "scheme")) {
            bit = SCHEME;
        } else if (eqBytes(name, "authority")) {
            bit = AUTHORITY;
        } else if (eqBytes(name, "path")) {
            bit = PATH;
        } else if (eqBytes(name, "status")) {
            bit = STATUS;
        } else if (eqBytes(name, "protocol")) {
            bit = PROTOCOL;
        }

        // §8.3: `:status` is the only pseudo-header of a response, and a request doesn't have it.
        const wrong_direction = (bit == STATUS) == _.isRequestLike();
        // RFC 8441 §4
        const protocol_disabled = _.kind.role == .Server
            && bit == PROTOCOL
            && !_.kind.connect_protocol_enabled;
        // JS drops such a field, so it doesn't count as present. Without strict validation nghttp2 takes a `:protocol` that isn't all whitespace.
        const edge_whitespace = hasEdgeWhitespace(value)
            && (_.kind.strict_whitespace || bit != PROTOCOL || isAllSpaceOrTab(value));

        if (_.seen_regular
            || bit == UNKNOWN
            || (_.seen_pseudo & bit) != 0
            || wrong_direction
            || protocol_disabled
            || _.kind.section == .Trailers
            || value.len == 0
            || edge_whitespace
            || hasControlByte(value)
            || !isValidPseudoValue(bit, value))
        {
            _.malformed = true;
        }
        _.seen_pseudo |= bit;

        if (bit == METHOD) {
            _.saw_options = eqBytes(value, "OPTIONS");
            _.method = RequestMethod.fromMethod(value);
            if (_.method == .Connect) {
                _.saw_connect = true;
                // nghttp2's http_request_on_header refuses CONNECT in a PUSH_PROMISE.
                if (_.kind.section == .PromisedRequest) {
                    _.malformed = true;
                }
            }
        } else if (bit == STATUS) {
            _.informational = value.len == 3 && value[0] == '1';
            _.no_body_status = eqBytes(value, "204") || eqBytes(value, "304");
        } else if (bit == SCHEME) {
            _.http_scheme = eqIgnoreAsciiCase(value, "http") || eqIgnoreAsciiCase(value, "https");
        } else if (bit == PATH) {
            _.origin_form = value.len > 0 && value[0] == '/';
            _.asterisk_form = eqBytes(value, "*");
        }
    }

    /// Returns false for a field nghttp2 ignores (NGHTTP2_ERR_IGN_HTTP_HEADER).
    fn regularField(*_, name: []const u8, value: []const u8): bool {
        _.seen_regular = true;
        if (isConnectionSpecific(name)) {
            _.malformed = true;
        } else if (eqBytes(name, "host") && _.isRequestLike()) {
            if (!isValidPseudoValue(AUTHORITY, value)) {
                return false;
            }
            // check_pseudo_header: not empty, and one per stream.
            if (value.len == 0 || _.saw_host) {
                _.malformed = true;
            }
            _.saw_host = true;
        } else if (eqBytes(name, "te")) {
            if (!eqIgnoreAsciiCase(value, "trailers")) {
                _.malformed = true;
            }
        } else if (eqBytes(name, "content-length")) {
            if (n := parseContentLengthStrict(value)) {
                if (_.content_length == null) {
                    _.content_length = n;
                } else {
                    _.malformed = true;
                }
            } else {
                _.malformed = true;
            }
        }
        return !hasControlByte(value);
    }

    /// The checks that need the whole block: nghttp2_http_on_request_headers and nghttp2_http_on_response_headers.
    fn finish(*_) {
        if (_.rejected) {
            return;
        }
        const seen = _.seen_pseudo;
        if (_.kind.section.opensStream() && !_.malformed) {
            const extended_connect = (seen & PROTOCOL) == PROTOCOL;
            // Plain CONNECT has `:authority` and neither `:scheme` nor `:path` (§8.5).
            if (_.saw_connect && !extended_connect) {
                _.malformed = (seen & (SCHEME | PATH)) != 0 || (seen & AUTHORITY) != AUTHORITY;
            } else {
                const req_bits = METHOD | SCHEME | PATH;
                const has_req = (seen & req_bits) == req_bits;
                const has_auth = (seen & AUTHORITY) == AUTHORITY;
                _.malformed = !has_req
                    || (!has_auth && !_.saw_host)
                    || (extended_connect && (!_.saw_connect || !has_auth))
                    || (_.http_scheme
                        && !_.origin_form
                        && !(_.asterisk_form && _.saw_options));
            }
        }
        if (_.kind.role == .Client && _.kind.section == .Response) {
            if ((seen & STATUS) != STATUS) {
                _.malformed = true;
            }
        }
    }
}
