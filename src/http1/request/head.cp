// Source: bun-v1.5.0 src/http1/request/head.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import req_err from "./error.cp";

const ByteSet = byte_sets.ByteSet;
const ABOVE_SPACE = byte_sets.ABOVE_SPACE;
const CONTENT = byte_sets.CONTENT;
const CONTENT_OR_DELETE = byte_sets.CONTENT_OR_DELETE;
const LIST_ELEMENT = byte_sets.LIST_ELEMENT;
const METHOD = byte_sets.METHOD;
const NOT_QUESTION_MARK = byte_sets.NOT_QUESTION_MARK;
const NOT_SLASH = byte_sets.NOT_SLASH;
const RELAXED_CONTENT = byte_sets.RELAXED_CONTENT;
const TOKEN = byte_sets.TOKEN;
const UPPERCASE_METHOD = byte_sets.UPPERCASE_METHOD;
const VISIBLE = byte_sets.VISIBLE;
const RequestError = req_err.RequestError;

/// 2 fewer than `UWS_HTTP_MAX_HEADERS_COUNT` in HttpParser.h.
pub const MAX_FIELDS: usize = 198;
pub const MAX_TRAILER_FIELDS: usize = 199;
pub const BLANKS: []const u8 = " \t";

const HTTP_1_1: []const u8 = " HTTP/1.1\r\n";
const HTTP_1_0: []const u8 = " HTTP/1.0\r\n";
const H2_PREFACE: []const u8 = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";

const KNOWN_NODE_METHODS: [36][]const u8 = [
    "ACL", "BIND", "CHECKOUT", "CONNECT", "COPY", "DELETE",
    "GET", "HEAD", "LINK", "LOCK", "M-SEARCH", "MERGE",
    "MKACTIVITY", "MKADDRESSBOOK", "MKCALENDAR", "MKCOL", "MOVE", "NOTIFY",
    "OPTIONS", "PATCH", "POST", "PROPFIND", "PROPPATCH", "PURGE",
    "PUT", "QUERY", "REBIND", "REPORT", "SEARCH", "SOURCE",
    "SUBSCRIBE", "TRACE", "UNBIND", "UNLINK", "UNLOCK", "UNSUBSCRIBE",
];

@c pub struct RequestOptions {
    /// 0 if it is not set.
    max_header_size: u64 = 0,
    /// 0 if it is not set.
    max_headers_count: u32 = 0,
    requires_host: bool = false,
    has_lenient_values: bool = false,
    has_lenient_transfer_encoding: bool = false,
}

pub struct Field { name: []const u8, value: []const u8 }
pub type FieldStorage = [MAX_FIELDS]Field;
pub struct SplitBytes { head: []const u8, tail: []const u8 }
pub struct ParsedHead { request: Request, head_len: usize }
pub union(enum) ParseHeadResult { ok: ParsedHead, stop: Stop }
pub struct ParsedLine { line: RequestLine, rest: []const u8 }
pub union(enum) ParseLineResult { ok: ParsedLine, stop: Stop }
pub enum Version: u8 { http10 = 0, http11 = 1 }

pub union(enum) Stop {
    short,
    failed: RequestError,
    static fn fromErr(e: RequestError): Stop { return Stop{ failed: e }; }
}

/// Fixed-capacity stack-owned trailer field collection (max `MAX_TRAILER_FIELDS`).
pub struct TrailerList {
    items: [MAX_TRAILER_FIELDS]Field = undefined,
    len_val: usize = 0,

    static fn init(): TrailerList { return TrailerList{ items: undefined, len_val: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const Field { return _.items[0.._.len_val]; }
    fn push(*_, field: Field) {
        if (_.len_val < MAX_TRAILER_FIELDS) {
            _.items[_.len_val] = field;
            _.len_val += 1;
        }
    }
}

/// Iterator over field values matching a header name (ASCII case-insensitive).
pub struct ValueIter {
    fields_slice: []const Field,
    idx: usize = 0,
    name: []const u8,

    fn next(*_): ([]const u8)? {
        while (_.idx < _.fields_slice.len) {
            const f = _.fields_slice[_.idx];
            _.idx += 1;
            if (eqlIgnoringCase(f.name, _.name)) return f.value;
        }
        return null;
    }
}

pub struct RequestLine {
    method: []const u8,
    target: []const u8,
    version: Version,
    is_connect: bool,

    static fn parse(comptime is_node: bool, bytes: []const u8, options: RequestOptions): ParseLineResult {
        const methods = if (is_node) UPPERCASE_METHOD else METHOD;
        const m_split = splitRun(bytes, methods);
        if (m_split.head.len == 0) return ParseLineResult{ stop: Stop.fromErr(.invalid_method) };
        if (m_split.tail.len == 0) return ParseLineResult{ stop: .short };
        const after_method_byte = m_split.tail[0];
        if (after_method_byte == '\r' || after_method_byte >= '!') return ParseLineResult{ stop: Stop.fromErr(.invalid_method) };
        if (after_method_byte != ' ') return ParseLineResult{ stop: Stop.fromErr(.invalid_version) };
        const method = m_split.head;
        const after_space = m_split.tail[1..];

        let is_connect = false;
        if (std.mem.eql(u8, method, "CONNECT")) {
            is_connect = true;
        } else if (after_space.len > 0 && after_space[0] == '/') {
            is_connect = false;
        } else if (std.mem.eql(u8, method, "PRI") && after_space.len > 0 && after_space[0] == '*') {
            return ParseLineResult{ stop: afterPri(bytes) };
        } else if (after_space.len >= 8 && skipScheme(after_space) != null) {
            is_connect = false;
        } else if (after_space.len < 8 && splitRun(after_space, ABOVE_SPACE).tail.len == 0) {
            return ParseLineResult{ stop: .short };
        } else {
            return ParseLineResult{ stop: Stop.fromErr(.invalid_request) };
        }
        if (is_node && !isKnownNodeMethod(method)) return ParseLineResult{ stop: Stop.fromErr(.invalid_method) };

        const t_split = splitRun(after_space, if (is_node) VISIBLE else ABOVE_SPACE);
        const target = t_split.head;
        const rest = t_split.tail;
        if (is_node && rest.len > 0 && rest[0] != ' ' && rest[0] != '\r' && rest[0] != '\n') {
            return ParseLineResult{ stop: Stop.fromErr(.invalid_target) };
        }
        if (options.max_header_size != 0 && @as(u64, target.len) > options.max_header_size) {
            return ParseLineResult{ stop: Stop.fromErr(.head_too_large) };
        }

        if (rest.len > HTTP_1_1.len && std.mem.eql(u8, rest[0..HTTP_1_1.len], HTTP_1_1)) {
            return ParseLineResult{ ok: ParsedLine{
                line: RequestLine{ method: method, target: target, version: .http11, is_connect: is_connect },
                rest: rest[HTTP_1_1.len..],
            } };
        }
        if (rest.len > HTTP_1_0.len && std.mem.eql(u8, rest[0..HTTP_1_0.len], HTTP_1_0)) {
            return ParseLineResult{ ok: ParsedLine{
                line: RequestLine{ method: method, target: target, version: .http10, is_connect: is_connect },
                rest: rest[HTTP_1_0.len..],
            } };
        }
        if (std.mem.startsWith(u8, HTTP_1_1, rest) || std.mem.startsWith(u8, HTTP_1_0, rest)) {
            return ParseLineResult{ stop: .short };
        }
        return ParseLineResult{ stop: Stop.fromErr(.invalid_version) };
    }
}

/// A Bloom filter without collisions among the common names of request fields.
struct NameFilter {
    words: [4]u64 = [ 0, 0, 0, 0 ],

    @inline static fn bits(name: []const u8): ([4]u8)? {
        if (name.len < 2) return null;
        const features: [4]u8 = [
            std.ascii.toLower(name[0]),
            std.ascii.toLower(name[name.len - 1]),
            std.ascii.toLower(name[name.len - 2]),
            std.ascii.toLower(name[name.len / 2]),
        ];
        const hash = std.mem.readInt(u32, &features, .little) *% @as(u32, 1_843_993_368);
        let out: [4]u8 = undefined;
        std.mem.writeInt(u32, &out, hash, .little);
        return out;
    }

    @inline fn add(*_, name: []const u8) {
        if (b := NameFilter.bits(name)) {
            for (bit of b) {
                const word_idx: usize = @as(usize, bit >> 6);
                if (word_idx < 4) _.words[word_idx] |= (@as(u64, 1) << @as(u6, @truncate(bit)));
            }
        }
    }

    @inline fn mayHave(name: []const u8): bool {
        if (b := NameFilter.bits(name)) {
            for (bit of b) {
                const word_idx: usize = @as(usize, bit >> 6);
                if (word_idx >= 4 || ((_.words[word_idx] >> @as(u6, @truncate(bit))) & 1) == 0) return false;
            }
        }
        return true;
    }
}

/// The head of a request, for as long as it is dispatched.
pub struct Request {
    line: RequestLine,
    /// Every known method fits.
    lowercase_method_buf: [16]u8,
    fields_slice: []Field,
    names: NameFilter,
    after_head: []const u8,
    content_length_val: u64?,
    has_transfer_encoding_val: bool,
    ends_connection_val: bool,
    asks_to_close_val: bool,

    /// Returns the request and the length of its head, which `bytes` starts with.
    static fn parse(
        comptime is_node: bool,
        bytes: []const u8,
        storage: *FieldStorage,
        options: RequestOptions,
    ): ParseHeadResult {
        const line_res = RequestLine.parse(is_node, bytes, options);
        let line: RequestLine = undefined;
        let rest: []const u8 = "";
        switch (line_res) {
            .ok => |p| { line = p.line; rest = p.rest; },
            .stop => |s| return ParseHeadResult{ stop: s },
        }

        // Like llhttp, it counts the target, the names and the values.
        let size: u64 = @as(u64, line.target.len);
        if (options.max_header_size != 0 && size >= options.max_header_size) {
            return ParseHeadResult{ stop: Stop.fromErr(.head_too_large) };
        }

        const max_fields: usize = if (options.max_headers_count == 0) MAX_FIELDS else @min(@as(usize, options.max_headers_count), MAX_FIELDS);
        const value_set = if (options.has_lenient_values) RELAXED_CONTENT else if (is_node) CONTENT else CONTENT_OR_DELETE;

        let fields_len: usize = 0;
        let names = NameFilter{};
        while (true) {
            if (rest.len >= 2 && rest[0] == '\r' && rest[1] == '\n') { rest = rest[2..]; break; }
            if (rest.len == 0 || (rest.len == 1 && rest[0] == '\r')) return ParseHeadResult{ stop: .short };
            if (rest.len == 1 && fields_len == 0) return ParseHeadResult{ stop: .short };
            if (rest[0] == '\r' && fields_len != 0) return ParseHeadResult{ stop: Stop.fromErr(.invalid_request) };
            if (fields_len == max_fields) return ParseHeadResult{ stop: Stop.fromErr(.head_too_large) };

            const name_split = splitRun(rest, TOKEN);
            const name = name_split.head;
            const after_name = name_split.tail;
            size += @as(u64, name.len);
            if (options.max_header_size != 0 && size >= options.max_header_size) {
                return ParseHeadResult{ stop: Stop.fromErr(.head_too_large) };
            }
            if (after_name.len == 0) return ParseHeadResult{ stop: .short };
            if (after_name[0] != ':' || name.len == 0) return ParseHeadResult{ stop: Stop.fromErr(.invalid_field) };
            const val_split = splitRun(after_name[1..], value_set);
            const after_value = val_split.tail;
            if (after_value.len > 0 && after_value[0] != '\r') return ParseHeadResult{ stop: Stop.fromErr(.invalid_field) };
            const trimmed_left = trimLeft(val_split.head, BLANKS);
            size += @as(u64, trimmed_left.len);
            if (options.max_header_size != 0 && size >= options.max_header_size) {
                return ParseHeadResult{ stop: Stop.fromErr(.head_too_large) };
            }
            if (after_value.len >= 2 && after_value[1] == '\n') {
                rest = after_value[2..];
            } else if (after_value.len >= 2) {
                return ParseHeadResult{ stop: Stop.fromErr(.lf_expected) };
            } else {
                return ParseHeadResult{ stop: .short };
            }
            storage.*[fields_len] = Field{ name: name, value: trimRight(trimmed_left, BLANKS) };
            fields_len += 1;
            names.add(name);
        }

        let lc_buf: [16]u8 = [ 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 ];
        if (bytes.len >= 16) {
            let i: usize = 0;
            while (i < 16) : (i += 1) { lc_buf[i] = bytes[i] | 0x20; }
        }
        const request = Request{
            line: line,
            lowercase_method_buf: lc_buf,
            fields_slice: storage.*[0..fields_len],
            names: names,
            after_head: "",
            content_length_val: null,
            has_transfer_encoding_val: false,
            ends_connection_val: false,
            asks_to_close_val: false,
        };
        return ParseHeadResult{ ok: ParsedHead{ request: request, head_len: bytes.len - rest.len } };
    }

    fn method(): []const u8 { return _.line.method; }
    /// One that is too long to be known stays as it was sent.
    fn lowercaseMethod(): []const u8 {
        const m = _.line.method;
        if (m.len <= 16) return _.lowercase_method_buf[0..m.len];
        return m;
    }
    fn target(): []const u8 { return _.line.target; }

    /// The target without its query, and without the scheme and the authority of an absolute one.
    fn path(): []const u8 {
        const p = splitRun(_.line.target, NOT_QUESTION_MARK).head;
        if (after_scheme := skipScheme(p)) {
            const after_auth = splitRun(after_scheme, NOT_SLASH).tail;
            return if (after_auth.len == 0) "/" else after_auth;
        }
        return p;
    }

    fn isHttp10(): bool { return _.line.version == .http10; }
    fn isConnect(): bool { return _.line.is_connect; }
    fn afterHead(): []const u8 { return _.after_head; }
    fn contentLength(): u64? { return _.content_length_val; }
    fn hasTransferEncoding(): bool { return _.has_transfer_encoding_val; }
    fn endsConnection(): bool { return _.ends_connection_val; }
    fn asksToClose(): bool { return _.asks_to_close_val; }
    fn fields(): []const Field { return _.fields_slice; }
    @inline fn mayHave(name: []const u8): bool { return _.names.mayHave(name); }

    @inline fn findIndex(name: []const u8): usize? {
        if (!_.mayHave(name)) return null;
        let i: usize = 0;
        while (i < _.fields_slice.len) : (i += 1) {
            if (eqlIgnoringCase(_.fields_slice[i].name, name)) return i;
        }
        return null;
    }

    /// The value of the first field of that name.
    @inline fn field(name: []const u8): ([]const u8)? {
        if (idx := _.findIndex(name)) return _.fields_slice[idx].value;
        return null;
    }

    /// Empties the value of the first field of that name.
    fn clearField(*_, name: []const u8) {
        if (idx := _.findIndex(name)) _.fields_slice[idx].value = "";
    }

    @inline fn values(name: []const u8): ValueIter {
        let empty: [0]Field = undefined;
        const slice: []const Field = if (_.mayHave(name)) _.fields_slice else empty[0..0];
        return ValueIter{ fields_slice: slice, idx: 0, name: name };
    }

    fn hasInConnection(option: []const u8): bool {
        let it = _.values("connection");
        while (val := it.next()) { if (hasElement(val, option)) return true; }
        return false;
    }

    /// llhttp reads `Proxy-Connection` like `Connection`.
    fn hasInConnectionOrProxyConnection(option: []const u8): bool {
        if (_.hasInConnection(option)) return true;
        let it = _.values("proxy-connection");
        while (val := it.next()) { if (hasElement(val, option)) return true; }
        return false;
    }

    /// llhttp's `upgrade` flag, for a method other than CONNECT.
    fn isUpgrade(): bool {
        let it = _.values("upgrade");
        let has_non_empty = false;
        while (val := it.next()) {
            if (val.len > 0) { has_non_empty = true; break; }
        }
        return has_non_empty && _.hasInConnectionOrProxyConnection("upgrade");
    }
}

fn afterPri(bytes: []const u8): Stop {
    if (std.mem.startsWith(u8, bytes, H2_PREFACE)) return Stop.fromErr(.http2_preface);
    if (std.mem.startsWith(u8, H2_PREFACE, bytes)) return .short;
    return Stop.fromErr(.invalid_request);
}

pub fn skipScheme(target: []const u8): ([]const u8)? {
    if (target.len < 7 || !eqlIgnoringCase(target[0..4], "http")) return null;
    if (target[4] == ':' && target[5] == '/' && target[6] == '/') return target[7..];
    if (target.len >= 8 && (target[4] == 's' || target[4] == 'S') && target[5] == ':' && target[6] == '/' && target[7] == '/') {
        return target[8..];
    }
    return null;
}

/// The first fields of a trailer section, which ends in an empty line. Empty if one is malformed.
pub fn parseTrailers(section: []const u8, has_lenient_values: bool): TrailerList {
    let list = TrailerList.init();
    const val_set = if (has_lenient_values) RELAXED_CONTENT else CONTENT;
    let rest = section;
    while (!std.mem.startsWith(u8, rest, "\r\n")) {
        const ns = splitRun(rest, TOKEN);
        if (ns.head.len == 0 || ns.tail.len == 0 || ns.tail[0] != ':') return TrailerList.init();
        const vs = splitRun(ns.tail[1..], val_set);
        if (vs.tail.len < 2 || vs.tail[0] != '\r' || vs.tail[1] != '\n') return TrailerList.init();
        list.push(Field{ name: ns.head, value: trim(vs.head, BLANKS) });
        rest = vs.tail[2..];
    }
    return list;
}

/// Iterates trailer fields and returns false if any field is malformed.
pub fn forEachTrailer(
    section: []const u8,
    has_lenient_values: bool,
    ctx: auto,
    comptime on_field: fn (@TypeOf(ctx), Field),
): bool {
    const val_set = if (has_lenient_values) RELAXED_CONTENT else CONTENT;
    let rest = section;
    while (!std.mem.startsWith(u8, rest, "\r\n")) {
        const ns = splitRun(rest, TOKEN);
        if (ns.head.len == 0 || ns.tail.len == 0 || ns.tail[0] != ':') return false;
        const vs = splitRun(ns.tail[1..], val_set);
        if (vs.tail.len < 2 || vs.tail[0] != '\r' || vs.tail[1] != '\n') return false;
        on_field(ctx, Field{ name: ns.head, value: trim(vs.head, BLANKS) });
        rest = vs.tail[2..];
    }
    return true;
}

/// For a CR without its LF behind `before`, the start of a trailer section.
pub fn strayCrInTrailers(before_in: []const u8, has_lenient_values: bool): RequestError {
    const val_set = if (has_lenient_values) RELAXED_CONTENT else CONTENT;
    let before = before_in;
    while (before.len > 0) {
        const ns = splitRun(before, TOKEN);
        if (ns.head.len == 0 || ns.tail.len == 0 || ns.tail[0] != ':') return .invalid_field;
        const vs = splitRun(ns.tail[1..], val_set);
        if (vs.tail.len >= 2 && vs.tail[0] == '\r' && vs.tail[1] == '\n') {
            before = vs.tail[2..];
        } else if (vs.tail.len == 0) {
            if (trim(vs.head, BLANKS).len == 0) break;
            return .lf_expected;
        } else {
            return .invalid_field;
        }
    }
    return .chunk_terminator_expected;
}

/// By llhttp's grammar of `Connection`, where a control character ends the list.
fn hasElement(list_in: []const u8, expected: []const u8): bool {
    let list = list_in;
    while (true) {
        const n = LIST_ELEMENT.prefixLen(list);
        const rest = list[n..];
        const is_expected = eqlIgnoringCase(trim(list[0..n], BLANKS), expected);
        if (rest.len == 0) return is_expected;
        if (rest[0] == ',') {
            if (is_expected) return true;
            list = rest[1..];
        } else {
            return false;
        }
    }
}

@inline pub fn splitRun(bytes: []const u8, set: ByteSet): SplitBytes {
    const n = set.prefixLen(bytes);
    return SplitBytes{ head: bytes[0..n], tail: bytes[n..] };
}
@inline pub fn eqlIgnoringCase(a: []const u8, b: []const u8): bool { return std.ascii.eqlIgnoreCase(a, b); }
@inline pub fn trimLeft(bytes: []const u8, blanks: []const u8): []const u8 { return std.mem.trimLeft(u8, bytes, blanks); }
@inline pub fn trimRight(bytes: []const u8, blanks: []const u8): []const u8 { return std.mem.trimRight(u8, bytes, blanks); }
@inline pub fn trim(bytes: []const u8, blanks: []const u8): []const u8 { return std.mem.trim(u8, bytes, blanks); }

fn isKnownNodeMethod(method: []const u8): bool {
    for (known of KNOWN_NODE_METHODS) {
        if (std.mem.eql(u8, known, method)) return true;
    }
    return false;
}
