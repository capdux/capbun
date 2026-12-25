// Source: bun-v1.5.0 src/http1/request/framing.rs | Eco: standalone

import byte_sets from "../byte_sets.cp";
import req_err from "./error.cp";
import head from "./head.cp";

const NOT_COMMA = byte_sets.NOT_COMMA;
const RequestError = req_err.RequestError;
const Request = head.Request;
const RequestOptions = head.RequestOptions;
const BLANKS = head.BLANKS;
const eqlIgnoringCase = head.eqlIgnoringCase;
const trim = head.trim;

const MAX_CONTENT_LENGTH_DIGITS: usize = 18;
const MAX_CONTENT_LENGTH: u64 = (@as(u64, 1) << 59) - 1;

/// How the body of a request ends (RFC 9112 §6.3).
pub enum Framing: u8 {
    content_length = 0,
    chunked = 1,
    until_eof = 2,
    /// llhttp rejects it after the request is dispatched.
    invalid = 3,
}

pub union(enum) ContentLengthFieldResult { ok: ([]const u8)?, failed: RequestError }
pub union(enum) FramingResult { ok: Framing, failed: RequestError }
pub union(enum) ContentLengthResult { ok: u64, failed: RequestError }

struct TransferEncoding {
    has_value: bool = false,
    follows_content_length: bool = false,
    /// The last coding is `chunked`.
    is_chunked: bool = false,
    has_more_after_chunked: bool = false,
    has_many_codings: bool = false,
    /// The last element, which is empty after a comma, is `chunked`.
    ends_in_chunked: bool = false,

    static fn of(request: Request): TransferEncoding? {
        if (!request.mayHave("transfer-encoding")) return null;
        let found: TransferEncoding? = null;
        let has_coding = false;
        let has_content_length = false;
        for (field of request.fields()) {
            if (eqlIgnoringCase(field.name, "content-length")) { has_content_length = true; }
            if (!eqlIgnoringCase(field.name, "transfer-encoding")) continue;
            let te = found ?? TransferEncoding{};
            te.follows_content_length = te.follows_content_length || has_content_length;
            te.has_more_after_chunked = te.has_more_after_chunked || te.is_chunked;
            let list: ([]const u8)? = if (field.value.len > 0) field.value else null;
            while (elements := list) {
                const idx = NOT_COMMA.prefixLen(elements);
                const element = elements[0..idx];
                const rest = elements[idx..];
                list = if (rest.len > 0 && rest[0] == ',') rest[1..] else null;
                const coding = trim(element, BLANKS);
                te.has_value = true;
                te.ends_in_chunked = eqlIgnoringCase(coding, "chunked");
                if (coding.len > 0) {
                    te.has_more_after_chunked = te.has_more_after_chunked || te.is_chunked;
                    te.has_many_codings = te.has_many_codings || has_coding;
                    te.is_chunked = te.ends_in_chunked;
                    has_coding = true;
                }
                // llhttp rejects a comma after `chunked`, even with nothing behind it.
                te.has_more_after_chunked = te.has_more_after_chunked || (te.is_chunked && list != null);
            }
            found = te;
        }
        return found;
    }
}

/// The value that all `Content-Length` fields have.
pub fn contentLengthField(request: Request): ContentLengthFieldResult {
    let values = request.values("content-length");
    if (first := values.next()) {
        if (first.len == 0) return ContentLengthFieldResult{ failed: .empty_content_length };
        while (other := values.next()) {
            if (!std.mem.eql(u8, other, first)) {
                return ContentLengthFieldResult{ failed: .duplicate_content_length };
            }
        }
        return ContentLengthFieldResult{ ok: first };
    }
    return ContentLengthFieldResult{ ok: null };
}

pub fn decideFraming(
    comptime is_node: bool,
    request: *Request,
    has_content_length: bool,
    options: RequestOptions,
): FramingResult {
    let encoding: TransferEncoding = undefined;
    if (te := TransferEncoding.of(request.*)) {
        encoding = te;
    } else {
        return FramingResult{ ok: .content_length };
    }
    const is_lenient = options.has_lenient_transfer_encoding;
    // llhttp takes an empty field for none, but rejects one after `Content-Length` by its name.
    if (is_node && !encoding.has_value && (!encoding.follows_content_length || is_lenient)) {
        return FramingResult{ ok: .content_length };
    }
    if (is_lenient) {
        encoding.has_more_after_chunked = false;
        encoding.is_chunked = encoding.ends_in_chunked;
    }
    if (has_content_length ||
        encoding.has_more_after_chunked ||
        (!is_node && (request.isHttp10() || encoding.has_many_codings || !encoding.is_chunked)))
    {
        return FramingResult{ failed: .invalid_transfer_encoding };
    }
    // https://github.com/nodejs/llhttp/blob/v9.4.1/src/native/http.c#L41-L50
    if (!encoding.is_chunked && (request.isConnect() || request.isUpgrade())) {
        request.ends_connection_val = !request.isConnect();
        return FramingResult{ ok: .content_length };
    }
    request.has_transfer_encoding_val = true;
    if (encoding.is_chunked) return FramingResult{ ok: .chunked };
    if (is_lenient) return FramingResult{ ok: .until_eof };
    return FramingResult{ ok: .invalid };
}

pub fn parseContentLength(value: []const u8): ContentLengthResult {
    for (b of value) {
        if (!std.ascii.isDigit(b)) return ContentLengthResult{ failed: .invalid_content_length };
    }
    if (value.len > MAX_CONTENT_LENGTH_DIGITS) return ContentLengthResult{ failed: .content_length_overflow };
    let length: u64 = 0;
    for (b of value) { length = length * 10 + @as(u64, b - '0'); }
    if (length <= MAX_CONTENT_LENGTH) return ContentLengthResult{ ok: length };
    return ContentLengthResult{ failed: .content_length_overflow };
}
