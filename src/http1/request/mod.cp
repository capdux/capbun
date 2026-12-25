// Source: bun-v1.5.0 src/http1/request/mod.rs | Eco: standalone
//! The requests of a connection to `Bun.serve()` or, with `IS_NODE`, to a `node:http` server.

import chunks from "./chunks.cp";
import req_err from "./error.cp";
import framing_mod from "./framing.cp";
import head from "./head.cp";

pub const RequestError = req_err.RequestError;
pub const RequestOptions = head.RequestOptions;
pub const Field = head.Field;
pub const Request = head.Request;
pub const parseTrailers = head.parseTrailers;
pub const Body = chunks.Body;
pub const ByteBuf = chunks.ByteBuf;
pub const Framing = framing_mod.Framing;

const MAX_FIELDS = head.MAX_FIELDS;
const MAX_TRAILER_FIELDS = head.MAX_TRAILER_FIELDS;
const FieldStorage = head.FieldStorage;
const forEachTrailer = head.forEachTrailer;
const eqlIgnoringCase = head.eqlIgnoringCase;
const contentLengthField = framing_mod.contentLengthField;
const decideFraming = framing_mod.decideFraming;
const parseContentLength = framing_mod.parseContentLength;

/// Room for what `max_header_size` does not count: the method, the version, colons and line ends.
const MAX_FRAMING_LEN: u64 = (@as(u64, MAX_FIELDS) + 2) * 4 + 64;
/// Whatever the options say, so that JavaScript has a string for each part.
const MAX_HEAD_LEN: usize = @as(usize, std.math.maxInt(i32));
/// Of one chunk.
const MAX_EXTENSION_LEN: usize = 16 * 1024;

pub union(enum) Outcome {
    consumed,
    /// By the connection. What follows the first `consumed` bytes of the read is not HTTP.
    stopped: usize,
    /// By `RequestParser.parks_next_request`. What follows the first `consumed` bytes is for a later read.
    parked: usize,
    failed: RequestError,

    static fn fromErr(e: RequestError): Outcome {
        return Outcome{ failed: e };
    }
}

struct TrailerCheckCtx {
    count: usize = 0,
    framing_err: RequestError? = null,
}

fn onTrailerCheck(ctx: *TrailerCheckCtx, field: Field) {
    ctx.count += 1;
    if (eqlIgnoringCase(field.name, "content-length")) {
        if (ctx.framing_err == null) ctx.framing_err = .content_length_in_trailers;
    } else if (eqlIgnoringCase(field.name, "transfer-encoding")) {
        if (ctx.framing_err == null) ctx.framing_err = .invalid_transfer_encoding;
    }
}

/// packages/bun-uws/src/HttpParser.h mirrors the public fields and the size.
pub struct RequestParser {
    /// A request was the last one.
    is_closing: bool = false,
    is_body_until_eof: bool = false,
    /// After CONNECT or an accepted upgrade.
    is_tunnel: bool = false,
    /// `Bun.serve()` has one response at a time.
    parks_next_request: bool = false,
    has_size_digit: bool = false,
    body: Body = .none,
    /// Of the content, or of the chunk with its line end. The size so far in a chunk's first line.
    remaining: u64 = 0,
    extension_len: usize = 0,
    default_max_head_len: usize = 0,
    partial_head: ByteBuf = ByteBuf.init(),
    trailers: ByteBuf = ByteBuf.init(),

    static fn init(default_max_head_len: usize): RequestParser {
        return RequestParser{
            is_closing: false,
            is_body_until_eof: false,
            is_tunnel: false,
            parks_next_request: false,
            has_size_digit: false,
            body: .none,
            remaining: 0,
            extension_len: 0,
            default_max_head_len: default_max_head_len,
            partial_head: ByteBuf.init(),
            trailers: ByteBuf.init(),
        };
    }

    ~init() {
        _.partial_head.~init();
        _.trailers.~init();
    }

    fn hasPartialHead(): bool {
        return !_.partial_head.isEmpty();
    }

    fn hasIncompleteBody(): bool {
        return switch (_.body) {
            .none, .after_trailers => false,
            else => true,
        };
    }

    fn releaseBuffers(*_) {
        _.partial_head.~init();
        _.trailers.~init();
    }

    /// The trailer section of the current request, with the empty line that ends it.
    fn takeTrailers(*_): ByteBuf {
        return _.trailers.take();
    }

    /// Not behind the last request: parking can pause reads, and closing over unread bytes resets the connection.
    fn isParking(comptime is_node: bool): bool {
        return !is_node && _.parks_next_request && !_.is_closing;
    }

    fn startChunk(*_) {
        chunks.startChunk(&_.body, &_.remaining, &_.has_size_digit);
    }

    fn nextChunk(*_, input: *[]const u8, max_trailers_len: usize, has_lenient_values: bool): ([]const u8)? {
        return chunks.nextChunk(
            &_.body,
            &_.remaining,
            &_.has_size_digit,
            &_.extension_len,
            &_.trailers,
            input,
            max_trailers_len,
            has_lenient_values,
        );
    }

    fn checkTrailers(options: RequestOptions): RequestError? {
        const tr = _.trailers.slice();
        if (tr.len <= 2) return null;
        let ctx = TrailerCheckCtx{};
        const is_valid = forEachTrailer(tr, options.has_lenient_values, &ctx, onTrailerCheck);
        if (!is_valid) return .invalid_field;
        const max_count: usize = @as(usize, options.max_headers_count);
        if (max_count != 0 && @min(MAX_TRAILER_FIELDS, ctx.count) > max_count) {
            return .trailers_too_large;
        }
        if (options.has_lenient_transfer_encoding) return null;
        return ctx.framing_err;
    }
}

/// What came of the bytes that follow a message.
union(enum) Start {
    short,
    not_http,
    request: Framing,
}

union(enum) StepResult {
    ok: []const u8,
    done: Outcome,
}

struct StartOk {
    rest: []const u8,
    start: Start,
}

union(enum) StartResult {
    ok: StartOk,
    done: Outcome,
}

/// Parses what `connection` has just read.
/// `connection` must provide `parser(*_): *RequestParser`, `onRequest(*_, Request): bool`,
/// and `onBody(*_, []const u8, bool): bool`.
pub fn read(
    comptime is_node: bool,
    connection: auto,
    bytes: []const u8,
    options: RequestOptions,
): Outcome {
    const max_head_raw: usize = if (options.max_header_size == 0)
        connection.parser().default_max_head_len
    else
        std.math.cast(usize, options.max_header_size +| MAX_FRAMING_LEN) ?? std.math.maxInt(usize);
    const reader = Reader{
        bytes: bytes,
        options: options,
        max_head_len: @min(max_head_raw, MAX_HEAD_LEN),
    };
    return reader.run(is_node, connection);
}

struct Reader {
    bytes: []const u8,
    options: RequestOptions,
    max_head_len: usize,

    fn run(comptime is_node: bool, connection: auto): Outcome {
        let rest = _.bytes;
        const parser = connection.parser();
        if (parser.is_body_until_eof || parser.body != .none) {
            switch (_.continueBody(is_node, connection, rest)) {
                .ok => |next_rest| rest = next_rest,
                .done => |out| return out,
            }
        } else if (parser.hasPartialHead()) {
            switch (_.continueHead(is_node, connection)) {
                .ok => |next_rest| rest = next_rest,
                .done => |out| return out,
            }
        }

        while (true) {
            // RFC 9112 §2.2
            if (is_node) {
                while (rest.len > 0 && (rest[0] == '\r' || rest[0] == '\n')) {
                    rest = rest[1..];
                }
            }
            if (rest.len == 0) return .consumed;
            if (connection.parser().isParking(is_node)) {
                return Outcome{ parked: _.bytes.len - rest.len };
            }
            let start_val: Start = .short;
            switch (_.start(is_node, connection, rest, 0, rest)) {
                .ok => |s| {
                    rest = s.rest;
                    start_val = s.start;
                },
                .done => |out| return out,
            }
            switch (start_val) {
                .request => |framing| {
                    switch (_.startBody(is_node, connection, framing, rest)) {
                        .ok => |next_rest| rest = next_rest,
                        .done => |out| return out,
                    }
                },
                .not_http => return .consumed,
                .short => {
                    if (rest.len >= _.max_head_len) {
                        return Outcome.fromErr(.head_too_large);
                    }
                    connection.parser().partial_head.extendFromSlice(rest);
                    return .consumed;
                },
            }
        }
    }

    fn continueHead(comptime is_node: bool, connection: auto): StepResult {
        // The request borrows it while the parser can be dropped.
        let head_buf = connection.parser().partial_head.take();
        const earlier = head_buf.len();
        const room = _.max_head_len -% earlier;
        const copy_len = @min(_.bytes.len, room);
        const copied = _.bytes[0..copy_len];
        const beyond = _.bytes[copy_len..];
        head_buf.extendFromSlice(copied);

        let rest: []const u8 = "";
        let start_val: Start = .short;
        switch (_.start(is_node, connection, head_buf.slice(), earlier, _.bytes)) {
            .ok => |s| {
                rest = s.rest;
                start_val = s.start;
            },
            .done => |out| return StepResult{ done: out },
        }
        if (start_val == .short) {
            const out: Outcome = if (head_buf.len() == _.max_head_len)
                Outcome.fromErr(.head_too_large)
            else
                .consumed;
            connection.parser().partial_head = move head_buf;
            return StepResult{ done: out };
        } else {
            head_buf.clear();
            const parser = connection.parser();
            parser.partial_head = move head_buf;
            switch (start_val) {
                .request => |framing| {
                    // `Bun.serve()` drops what it parsed the head from.
                    if (!is_node && parser.is_tunnel) {
                        parser.body = .tunnel;
                        return _.continueBody(is_node, connection, beyond);
                    }
                    return _.startBody(is_node, connection, framing, rest);
                },
                else => return StepResult{ ok: rest },
            }
        }
    }

    /// `message` has `earlier` bytes of earlier reads, then all or the start of `unread`.
    fn start(
        comptime is_node: bool,
        connection: auto,
        message: []const u8,
        earlier: usize,
        unread: []const u8,
    ): StartResult {
        const parser = connection.parser();
        if (parser.is_closing) {
            if (is_node) {
                return StartResult{ done: Outcome.fromErr(.closed_connection) };
            }
            const after_msg = sliceAfter(unread, message.len, earlier);
            return StartResult{ ok: StartOk{ rest: after_msg, start: .not_http } };
        }

        let storage: FieldStorage = undefined;
        let request: Request = undefined;
        let head_len: usize = 0;
        switch (Request.parse(is_node, message, &storage, _.options)) {
            .ok => |parsed| {
                request = parsed.request;
                head_len = parsed.head_len;
            },
            .stop => |s| switch (s) {
                .short => return StartResult{ ok: StartOk{ rest: unread, start: .short } },
                .failed => |e| return StartResult{ done: Outcome.fromErr(e) },
            },
        }
        if (head_len > _.max_head_len) {
            return StartResult{ done: Outcome.fromErr(.head_too_large) };
        }
        request.asks_to_close_val = if (is_node)
            request.hasInConnectionOrProxyConnection("close")
        else
            request.hasInConnection("close");
        parser.is_closing = request.isHttp10() || request.asks_to_close_val;

        let cl_raw: ([]const u8)? = null;
        switch (contentLengthField(request)) {
            .ok => |v| cl_raw = v,
            .failed => |e| return StartResult{ done: Outcome.fromErr(e) },
        }
        let framing: Framing = .content_length;
        switch (decideFraming(is_node, &request, cl_raw != null, _.options)) {
            .ok => |f| framing = f,
            .failed => |e| return StartResult{ done: Outcome.fromErr(e) },
        }
        let hosts = request.values("host");
        if (hosts.next() == null && _.options.requires_host && !request.isHttp10()) {
            return StartResult{ done: Outcome.fromErr(.missing_host) };
        }
        // RFC 9112 §3.2. llhttp keeps the first.
        if (!is_node && hosts.next() != null) {
            return StartResult{ done: Outcome.fromErr(.invalid_request) };
        }
        if (raw := cl_raw) {
            switch (parseContentLength(raw)) {
                .ok => |len_val| request.content_length_val = len_val,
                .failed => |e| {
                    parser.body = Body{ failed: e };
                    return StartResult{ done: Outcome.fromErr(e) };
                },
            }
        }
        const cl_num: u64 = request.content_length_val ?? 0;
        parser.remaining = cl_num;
        if (cl_num != 0) {
            parser.body = .content;
        }
        parser.is_tunnel = parser.is_tunnel || request.isConnect();

        const rest = sliceAfter(unread, head_len, earlier);
        request.after_head = rest;
        const has_body = request.hasTransferEncoding() || cl_num != 0;
        if (!connection.onRequest(request)) {
            return StartResult{ done: _.stop(if (has_body) "" else rest) };
        }

        // Only now, so that the response to an accepted upgrade does not close its tunnel.
        const parser_after = connection.parser();
        parser_after.is_closing = parser_after.is_closing || request.endsConnection();
        if (framing == .invalid) {
            return StartResult{ done: Outcome.fromErr(.invalid_transfer_encoding) };
        }
        parser_after.trailers.clear();
        return StartResult{ ok: StartOk{ rest: rest, start: Start{ request: framing } } };
    }

    fn startBody(comptime is_node: bool, connection: auto, framing: Framing, rest: []const u8): StepResult {
        const parser = connection.parser();
        if (parser.is_tunnel) {
            // Node has the rest of the read from `after_head`.
            parser.body = .tunnel;
            return StepResult{ done: .consumed };
        }
        switch (framing) {
            .content_length, .invalid => {},
            .chunked => parser.startChunk(),
            .until_eof => {
                parser.is_body_until_eof = true;
                if (rest.len == 0) return StepResult{ done: .consumed };
            },
        }
        return _.continueBody(is_node, connection, rest);
    }

    fn continueBody(comptime is_node: bool, connection: auto, rest_in: []const u8): StepResult {
        let rest = rest_in;
        const parser = connection.parser();
        if (parser.is_body_until_eof) {
            if (!connection.onBody(rest, false)) {
                return StepResult{ done: _.stop("") };
            }
            return StepResult{ done: .consumed };
        }
        if (parser.is_tunnel) {
            * = connection.onBody(rest, false);
            return StepResult{ done: .consumed };
        }
        if (parser.body == .none || parser.body == .content) {
            const rem_len: usize = std.math.cast(usize, parser.remaining) ?? std.math.maxInt(usize);
            const split_pos = @min(rest.len, rem_len);
            const data = rest[0..split_pos];
            const next_rest = rest[split_pos..];
            parser.remaining -= @as(u64, data.len);
            const is_last = parser.remaining == 0;
            if (is_last) {
                parser.body = .none;
            }
            if (!connection.onBody(data, is_last)) {
                return StepResult{ done: _.stop(next_rest) };
            }
            return StepResult{ ok: next_rest };
        }
        while (true) {
            const p = connection.parser();
            const chunk = p.nextChunk(&rest, _.max_head_len, _.options.has_lenient_values);
            if (p.extension_len > MAX_EXTENSION_LEN) {
                return StepResult{ done: Outcome.fromErr(.chunk_extensions_too_large) };
            }
            if (data := chunk) {
                const is_last = data.len == 0;
                if (is_last) {
                    if (tr_err := p.checkTrailers(_.options)) {
                        return StepResult{ done: Outcome.fromErr(tr_err) };
                    }
                    if (!is_node) {
                        p.trailers.~init();
                    }
                }
                if (!connection.onBody(data, is_last)) {
                    return StepResult{ done: _.stop(if (is_last) rest else "") };
                }
            } else {
                switch (p.body) {
                    .failed => |e| return StepResult{ done: Outcome.fromErr(e) },
                    else => return StepResult{ ok: rest },
                }
            }
        }
    }

    fn stop(rest: []const u8): Outcome {
        return Outcome{ stopped: _.bytes.len - rest.len };
    }
}

@inline fn sliceAfter(unread: []const u8, len: usize, earlier: usize): []const u8 {
    const start_idx = len -| earlier;
    if (start_idx >= unread.len) return "";
    return unread[start_idx..];
}
