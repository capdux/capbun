// Source: bun-v1.5.0 src/http1/response.rs | Eco: standalone
import bun from "bun";
import byte_sets from "./byte_sets.cp";
import http1_err from "./error.cp";

const CONTENT = byte_sets.CONTENT;
const TOKEN = byte_sets.TOKEN;
const Http1Error = http1_err.Http1Error;

pub struct StringPointer { offset: u32 = 0, length: u32 = 0 }
pub struct HeaderEntry { name: StringPointer = StringPointer{}, value: StringPointer = StringPointer{} }

/// Owned growable RAII buffer isolating raw allocator calls inside `unsafe {}` and `~init()`.
pub struct OwnedBuf<T> {
    ptr: [*]T! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): OwnedBuf<T> { return OwnedBuf<T>{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    static fn withCapacity(cap: usize): OwnedBuf<T> {
        if (cap == 0) return OwnedBuf<T>.init();
        const buf = unsafe { bun.handleOom(bun.default_allocator.alloc(T, cap)) };
        return OwnedBuf<T>{ ptr: buf.ptr, len_val: 0, cap_val: buf.len };
    }
    fn len(): usize { return _.len_val; }
    fn capacity(): usize { return _.cap_val; }
    fn slice(): []const T {
        if (_.len_val == 0) { let empty: [0]T = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn clear(*_) { _.len_val = 0; }
    fn setCapacity(*_, new_cap: usize) {
        if (new_cap <= _.cap_val) return;
        unsafe {
            const buf = if (_.cap_val == 0) bun.handleOom(bun.default_allocator.alloc(T, new_cap))
                else bun.handleOom(bun.default_allocator.realloc(_.ptr[0.._.cap_val], new_cap));
            _.ptr = buf.ptr;
            _.cap_val = buf.len;
        }
    }
    fn append(*_, item: T) {
        if (_.len_val == _.cap_val) _.setCapacity(if (_.cap_val == 0) 8 else _.cap_val * 2);
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    fn extendFromSlice(*_, data: []const T) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            let new_cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
            while (new_cap < needed) { new_cap = @max(new_cap * 2, needed); }
            _.setCapacity(new_cap);
        }
        unsafe { @memcpy(_.ptr[_.len_val..needed], data); }
        _.len_val = needed;
    }
    fn take(*_): OwnedBuf<T> {
        const out = OwnedBuf<T>{ ptr: _.ptr, len_val: _.len_val, cap_val: _.cap_val };
        _.ptr = undefined;
        _.len_val = 0;
        _.cap_val = 0;
        return out;
    }
    fn memoryCost(): usize { return _.cap_val * @sizeOf(T); }
    ~init() {
        if (_.cap_val > 0) {
            unsafe { bun.default_allocator.free(_.ptr[0.._.cap_val]); }
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

/// Response header buffer and indexed field entries.
pub struct Headers {
    buf: OwnedBuf<u8> = OwnedBuf<u8>.init(),
    entries: OwnedBuf<HeaderEntry> = OwnedBuf<HeaderEntry>.init(),

    static fn init(): Headers { return Headers{}; }
    fn asStr(p: StringPointer): []const u8 {
        const data = _.buf.slice();
        const start: usize = @intCast(p.offset);
        const end: usize = start + @as(usize, @intCast(p.length));
        return if (end <= data.len) data[start..end] else "";
    }
    fn memoryCost(): usize { return _.buf.memoryCost() + _.entries.memoryCost(); }
    fn take(*_): Headers { return Headers{ buf: _.buf.take(), entries: _.entries.take() }; }
}

/// The status and header fields of a response.
pub struct Response {
    minor_version: u8 = 0,
    status_code: u32 = 0,
    /// From a `ResponseParser`, `buf` is the head as it was received.
    headers: Headers = Headers.init(),
    /// In `headers.buf`.
    status_text: StringPointer = StringPointer{},

    static fn init(): Response { return Response{}; }
    /// For HTTP/2 and HTTP/3, which have no status line.
    static fn fromFields(status_code: u32, move headers: Headers): Response {
        return Response{ minor_version: 1, status_code: status_code, headers: move headers, status_text: StringPointer{} };
    }
    fn statusText(): []const u8 { return _.headers.asStr(_.status_text); }
    fn take(*_): Response {
        const out = Response{ minor_version: _.minor_version, status_code: _.status_code, headers: _.headers.take(), status_text: _.status_text };
        _.minor_version = 0;
        _.status_code = 0;
        _.status_text = StringPointer{};
        return out;
    }
}

pub struct HeadOptions {
    /// Of one head, from the status line to the empty line.
    max_len: u32,
    max_headers: usize,
    /// Of all interim responses together.
    max_interim_len: usize,
    /// To leave after the head in `headers.buf`.
    spare_capacity: usize,
}

pub struct FeedOutput { response: Response, rest: []const u8 }
err Stop { Malformed, TooManyHeaders, Short }

/// What an incomplete line ends in. The line is not parsed again while more of it arrives.
enum Run: u8 {
    Spaces = 0,
    Token = 1,
    Content = 2,

    fn covers(bytes: []const u8): bool {
        if (_ == .Spaces) return skipSpaces(bytes).len == 0;
        if (_ == .Token) return TOKEN.prefixLen(bytes) == bytes.len;
        return CONTENT.prefixLen(bytes) == bytes.len;
    }
}

/// The complete lines of a head.
struct Lines {
    response: Response = Response.init(),
    len: usize = 0,
    short_run: Run? = null,

    fn clear(*_) {
        _.response.headers.entries.clear();
        _.len = 0;
        _.short_run = null;
    }

    /// Returns the length of the head, which `head` starts with.
    fn parse(*_, head: []const u8, max_headers: usize): usize ! Stop {
        _.short_run = null;
        let rest = if (_.len == 0) _.parseStatusLine(head)? else if (_.len <= head.len) head[_.len..] else "";
        while (true) {
            _.len = head.len - rest.len;
            if (rest.len == 0) { _.short_run = null; return error.Short; }
            if (rest[0] == '\r' || rest[0] == '\n') {
                const after = _.skipLineEnd(rest)?;
                return head.len - after.len;
            }
            if (_.response.headers.entries.len() >= max_headers) return error.TooManyHeaders;
            rest = _.parseFieldLine(rest)?;
        }
    }

    fn parseStatusLine(*_, head: []const u8): ([]const u8) ! Stop {
        const version = "HTTP/1.";
        if (head.len < 9) {
            const prefix_len = @min(head.len, version.len);
            if (std.mem.startsWith(u8, version, head[0..prefix_len])) {
                _.short_run = null;
                return error.Short;
            }
            return error.Malformed;
        }
        if (!std.mem.eql(u8, head[0..7], version) || !isAsciiDigit(head[7]) || head[8] != ' ') {
            return error.Malformed;
        }
        const rest = skipSpaces(head[9..]);
        if (rest.len < 4) {
            _.short_run = if (rest.len == 0) .Spaces else null;
            return error.Short;
        }
        const sep = rest[3];
        if (sep != ' ' && sep != '\r' && sep != '\n') return error.Malformed;
        if (rest[0] < '1' || rest[0] > '9' || !isAsciiDigit(rest[1]) || !isAsciiDigit(rest[2])) {
            return error.Malformed;
        }
        const line_len = CONTENT.prefixLen(head);
        const after_content = if (line_len <= head.len) head[line_len..] else "";
        const next = _.skipLineEnd(after_content)?;
        const text_offset = head.len - skipSpaces(rest[3..]).len;
        const text = if (text_offset <= line_len) head[text_offset..line_len] else "";

        _.response.minor_version = head[7] - '0';
        _.response.status_code = @as(u32, rest[0] - '0') * 100 + @as(u32, rest[1] - '0') * 10 + @as(u32, rest[2] - '0');
        _.response.status_text = makePointer(text_offset, text);
        return next;
    }

    fn parseFieldLine(*_, rest: []const u8): ([]const u8) ! Stop {
        const content_len = CONTENT.prefixLen(rest);
        const line = rest[0..content_len];
        const end = rest[content_len..];
        const tok_len = TOKEN.prefixLen(rest);
        if (tok_len > line.len) return error.Malformed;
        const name = line[0..tok_len];
        const after_name = line[tok_len..];
        if (after_name.len == 0) {
            if (end.len == 0) { _.short_run = .Token; return error.Short; }
            return error.Malformed;
        }
        if (name.len == 0 || after_name[0] != ':') return error.Malformed;
        const raw_value = after_name[1..];
        const next = _.skipLineEnd(end)?;

        if (_.response.headers.entries.capacity() == 0 && next.len > 0 && (next[0] == '\r' || next[0] == '\n')) {
            _.response.headers.entries.setCapacity(1);
        }
        const trimmed_start = trimAsciiStart(raw_value);
        const trimmed = trimAsciiEnd(trimmed_start);
        _.response.headers.entries.append(HeaderEntry{
            name: makePointer(_.len, name),
            value: makePointer(_.len + line.len - trimmed_start.len, trimmed),
        });
        return next;
    }

    fn skipLineEnd(*_, bytes: []const u8): ([]const u8) ! Stop {
        if (bytes.len >= 2 && bytes[0] == '\r' && bytes[1] == '\n') return bytes[2..];
        if (bytes.len >= 1 && bytes[0] == '\n') return bytes[1..];
        if (bytes.len == 0) { _.short_run = .Content; return error.Short; }
        if (bytes.len == 1 && bytes[0] == '\r') { _.short_run = null; return error.Short; }
        return error.Malformed;
    }
}

/// Parses a response head (RFC 9112 §4, §5) read by read.
pub struct ResponseParser {
    received: OwnedBuf<u8> = OwnedBuf<u8>.init(),
    lines: Lines = Lines{},
    open_run: Run? = null,
    interim_len: usize = 0,

    static fn init(): ResponseParser { return ResponseParser{}; }

    /// Once a head other than 100 and 102 to 199 is complete, returns it and the rest of `data_in`.
    fn feed(*_, data_in: []const u8, options: HeadOptions): (FeedOutput?) ! Http1Error {
        let data = data_in;
        while (true) {
            if (_.interim_len > options.max_interim_len) return error.HeadTooLong;
            const earlier = _.received.len();
            const max_len: usize = @intCast(options.max_len);
            const room: usize = if (max_len > earlier) max_len - earlier else 0;
            const window = if (room < data.len) data[0..room] else data;
            let head = window;
            if (earlier > 0) {
                _.received.extendFromSlice(window);
                head = _.received.slice();
            }

            let short_only = false;
            if (run := _.open_run) {
                _.open_run = null;
                if (run.covers(window)) { _.lines.short_run = run; short_only = true; }
            }
            const parsed: usize ! Stop = if (short_only) error.Short else _.lines.parse(head, options.max_headers);
            const len = parsed catch |e| {
                if (earlier == 0) _.received.extendFromSlice(window);
                if (e == error.Malformed) return error.MalformedHead;
                if (e == error.TooManyHeaders) return error.HeadTooLong;
                if (window.len < data.len) return error.HeadTooLong;
                _.open_run = _.lines.short_run;
                return null;
            };
            const consumed: usize = if (len > earlier) len - earlier else 0;
            data = if (consumed <= data.len) data[consumed..] else "";

            const status = _.lines.response.status_code;
            if (status != 100 && !(status >= 102 && status <= 199)) {
                let buf = OwnedBuf<u8>.withCapacity(len + options.spare_capacity);
                buf.extendFromSlice(head[0..@min(len, head.len)]);
                let response = _.lines.response.take();
                response.headers.buf = move buf;
                _.received.clear();
                _.lines.clear();
                _.open_run = null;
                _.interim_len = 0;
                return FeedOutput{ response: move response, rest: data };
            }
            _.interim_len += len;
            _.received.clear();
            _.lines.clear();
        }
    }

    fn receivedLen(): usize { return _.received.len(); }
    fn memoryCost(): usize { return _.received.capacity() + _.lines.response.headers.memoryCost(); }
}

fn makePointer(offset: usize, bytes: []const u8): StringPointer {
    return StringPointer{ offset: @intCast(offset), length: @intCast(bytes.len) };
}
fn isAsciiDigit(b: u8): bool { return b >= '0' && b <= '9'; }
fn isAsciiWs(b: u8): bool { return b == ' ' || b == '\t' || b == '\r' || b == '\n' || b == 0x0c; }
fn skipSpaces(bytes_in: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes_in.len && bytes_in[i] == ' ') : (i += 1) {}
    return bytes_in[i..];
}
fn trimAsciiStart(bytes: []const u8): []const u8 {
    let i: usize = 0;
    while (i < bytes.len && isAsciiWs(bytes[i])) : (i += 1) {}
    return bytes[i..];
}
fn trimAsciiEnd(bytes: []const u8): []const u8 {
    let end = bytes.len;
    while (end > 0 && isAsciiWs(bytes[end - 1])) : (end -= 1) {}
    return bytes[0..end];
}
