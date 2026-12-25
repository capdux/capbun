// Source: bun-v1.5.0 src/uws_sys/http1.rs | Eco: decouple

import req_mod from "../http1/request/mod.cp";

const Outcome = req_mod.Outcome;
const Request = req_mod.Request;
const RequestOptions = req_mod.RequestOptions;
const RequestParser = req_mod.RequestParser;

@c pub struct Bytes {
    data: ([*]const u8!)? = null,
    len: usize = 0,

    static fn fromSlice(bytes: []const u8): Bytes {
        if (bytes.len == 0) return Bytes{ data: null, len: 0 };
        return Bytes{ data: bytes.ptr, len: bytes.len };
    }

    fn toSlice(): []const u8 {
        if (_.len == 0) return [];
        if (p := _.data) return unsafe { p[0.._.len] };
        return [];
    }
}

/// The handlers return null if the read is over, as after a close or an upgrade.
@c pub struct Socket {
    parser: *RequestParser!,
    user: *!?,
    on_request: *const fn (*!?, *const Request!) callconv(.c) *!?,
    on_body: *const fn (*!?, Bytes, bool) callconv(.c) *!?,
}

struct SocketConnection {
    socket: *Socket!,

    fn parser(*_): *RequestParser! {
        return unsafe { _.socket.parser };
    }

    fn onRequest(*_, request: Request): bool {
        const req_copy = request;
        const res = unsafe { _.socket.on_request(_.socket.user, &req_copy) };
        return res != null;
    }

    fn onBody(*_, data: []const u8, is_last: bool): bool {
        const res = unsafe { _.socket.on_body(_.socket.user, Bytes.fromSlice(data), is_last) };
        return res != null;
    }
}

@c pub struct ReadResult {
    /// 0 if there is none.
    error_code: u8 = 0,
    is_stopped: bool = false,
    is_parked: bool = false,
    consumed: usize = 0,
    error_response: Bytes = Bytes{},

    static fn fromOutcome(outcome: Outcome): ReadResult {
        return switch (outcome) {
            .Consumed => ReadResult{
                error_code: 0,
                is_stopped: false,
                is_parked: false,
                consumed: 0,
                error_response: Bytes{},
            },
            .Stopped consumed => ReadResult{
                error_code: 0,
                is_stopped: true,
                is_parked: false,
                consumed: consumed,
                error_response: Bytes{},
            },
            .Parked consumed => ReadResult{
                error_code: 0,
                is_stopped: false,
                is_parked: true,
                consumed: consumed,
                error_response: Bytes{},
            },
            .Failed err_val => ReadResult{
                error_code: @intFromEnum(err_val),
                is_stopped: true,
                is_parked: false,
                consumed: 0,
                error_response: Bytes.fromSlice(err_val.response()),
            },
        };
    }
}

fn sliceFromRaw(data: ([*]const u8!)?, len: usize): []const u8 {
    if (len == 0) return [];
    if (p := data) return unsafe { p[0..len] };
    return [];
}

@callconv(.c)
pub fn bunRequestParserConstruct(parser: *RequestParser!, default_max_head_len: usize) {
    unsafe { parser.* = RequestParser.init(default_max_head_len); }
}

@callconv(.c)
pub fn bunRequestParserReleaseBuffers(parser: *RequestParser!) {
    unsafe { parser.releaseBuffers(); }
}

@callconv(.c)
pub fn bunRequestParserRead(
    socket: *Socket!,
    data: ([*]const u8!)?,
    len: usize,
    options: *const RequestOptions!,
): ReadResult {
    let conn = SocketConnection{ socket: socket };
    const outcome = req_mod.read(false, &conn, sliceFromRaw(data, len), unsafe { options.* });
    return ReadResult.fromOutcome(outcome);
}

@callconv(.c)
pub fn bunRequestParserReadForNode(
    socket: *Socket!,
    data: ([*]const u8!)?,
    len: usize,
    options: *const RequestOptions!,
): ReadResult {
    let conn = SocketConnection{ socket: socket };
    const outcome = req_mod.read(true, &conn, sliceFromRaw(data, len), unsafe { options.* });
    return ReadResult.fromOutcome(outcome);
}

@callconv(.c)
pub fn bunRequestParserHasPartialHead(parser: *const RequestParser!): bool {
    return unsafe { parser.hasPartialHead() };
}

@callconv(.c)
pub fn bunRequestParserHasIncompleteBody(parser: *const RequestParser!): bool {
    return unsafe { parser.hasIncompleteBody() };
}

@callconv(.c)
pub fn bunHttp1RequestMethod(request: *const Request!, out: *Bytes!) {
    unsafe { out.* = Bytes.fromSlice(request.method()); }
}

@callconv(.c)
pub fn bunHttp1RequestTarget(request: *const Request!, out: *Bytes!) {
    unsafe { out.* = Bytes.fromSlice(request.target()); }
}

@callconv(.c)
pub fn bunHttp1RequestPath(request: *const Request!, out: *Bytes!) {
    unsafe { out.* = Bytes.fromSlice(request.path()); }
}

@callconv(.c)
pub fn bunHttp1RequestAfterHead(request: *const Request!, out: *Bytes!) {
    unsafe { out.* = Bytes.fromSlice(request.afterHead()); }
}

@callconv(.c)
pub fn bunHttp1RequestIsHttp10(request: *const Request!): bool {
    return unsafe { request.isHttp10() };
}

@callconv(.c)
pub fn bunHttp1RequestEndsWithRead(request: *const Request!): bool {
    const has_te = unsafe { request.hasTransferEncoding() };
    const after_len: u64 = @intCast(unsafe { request.afterHead().len });
    const cl: u64 = unsafe { request.contentLength() } ?? 0;
    return !has_te && after_len == cl;
}

/// `NO_CONTENT_LENGTH` (`u64::MAX`) if there is none.
@callconv(.c)
pub fn bunHttp1RequestContentLength(request: *const Request!): u64 {
    return unsafe { request.contentLength() } ?? std.math.maxInt(u64);
}

@callconv(.c)
pub fn bunHttp1RequestField(
    request: *const Request!,
    name: ([*]const u8!)?,
    len: usize,
    out: *Bytes!,
) {
    const field_val = unsafe { request.field(sliceFromRaw(name, len)) } ?? "";
    unsafe { out.* = Bytes.fromSlice(field_val); }
}
