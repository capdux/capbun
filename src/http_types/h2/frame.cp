// Source: bun-v1.5.0 src/http_types/h2/frame.rs
//! HTTP/2 frames (RFC 9113 §4 and §6): the header, the registries, and the checks a frame's own bytes decide.

import std from "std";
import bun from "bun";
import settings from "./settings.cp";

const Entries = settings.Entries;

pub const CONNECTION_PREFACE: []const u8 = "PRI * HTTP/2.0\r\n\r\nSM\r\n\r\n";
pub const FRAME_HEADER_SIZE: usize = 9;
pub const MAX_STREAM_ID: u32 = 0x7fff_ffff;

pub enum FrameType: u8 {
    Data = 0x0,
    Headers = 0x1,
    Priority = 0x2,
    RstStream = 0x3,
    Settings = 0x4,
    PushPromise = 0x5,
    Ping = 0x6,
    GoAway = 0x7,
    WindowUpdate = 0x8,
    Continuation = 0x9,
    /// RFC 7838 §4
    AltSvc = 0xa,
    /// RFC 8336 §2
    Origin = 0xc,

    /// `null` for a type outside the registry, which §4.1 says to ignore.
    static fn fromU8(value: u8): FrameType? {
        return switch (value) {
            0x0 => .Data,
            0x1 => .Headers,
            0x2 => .Priority,
            0x3 => .RstStream,
            0x4 => .Settings,
            0x5 => .PushPromise,
            0x6 => .Ping,
            0x7 => .GoAway,
            0x8 => .WindowUpdate,
            0x9 => .Continuation,
            0xa => .AltSvc,
            0xc => .Origin,
            else => null,
        };
    }

    fn toU8(): u8 {
        return @intFromEnum(_);
    }
}

/// Frame types reuse the same bits, so the names are per meaning.
pub struct Flags {
    static const ACK: u8 = 0x01;
    static const END_STREAM: u8 = 0x01;
    static const END_HEADERS: u8 = 0x04;
    static const PADDED: u8 = 0x08;
    static const PRIORITY: u8 = 0x20;
}

/// RFC 9113 §7. A newtype, so a code outside the registry survives the trip from the wire.
pub struct ErrorCode {
    code: u32,

    static const NO_ERROR = ErrorCode{ code: 0x0 };
    static const PROTOCOL_ERROR = ErrorCode{ code: 0x1 };
    static const INTERNAL_ERROR = ErrorCode{ code: 0x2 };
    static const FLOW_CONTROL_ERROR = ErrorCode{ code: 0x3 };
    static const STREAM_CLOSED = ErrorCode{ code: 0x5 };
    static const FRAME_SIZE_ERROR = ErrorCode{ code: 0x6 };
    static const REFUSED_STREAM = ErrorCode{ code: 0x7 };
    static const CANCEL = ErrorCode{ code: 0x8 };
    static const COMPRESSION_ERROR = ErrorCode{ code: 0x9 };
    static const ENHANCE_YOUR_CALM = ErrorCode{ code: 0xb };
    static const HTTP_1_1_REQUIRED = ErrorCode{ code: 0xd };

    static fn init(raw: u32): ErrorCode {
        return ErrorCode{ code: raw };
    }

    fn eql(other: ErrorCode): bool {
        return _.code == other.code;
    }
}

pub struct FrameHeader {
    /// 24 bits on the wire.
    length: u32,
    frame_type: u8,
    flags: u8,
    /// Without the reserved bit.
    stream_id: u32,

    static fn init(frame_type: FrameType, flags: u8, stream_id: u32, length: usize): FrameHeader {
        std.debug.assert(length <= 0xff_ffff);
        const clamped: usize = if (length > 0xff_ffff) 0xff_ffff else length;
        return FrameHeader{
            length: u32(clamped),
            frame_type: frame_type.toU8(),
            flags: flags,
            stream_id: stream_id,
        };
    }

    static fn parse(raw: [FRAME_HEADER_SIZE]u8): FrameHeader {
        const len_val: u32 = (u32(raw[0]) << 16) | (u32(raw[1]) << 8) | u32(raw[2]);
        const sid_raw: [4]u8 = [raw[5], raw[6], raw[7], raw[8]];
        return FrameHeader{
            length: len_val,
            frame_type: raw[3],
            flags: raw[4],
            stream_id: readU31(sid_raw),
        };
    }

    fn toBytes(): [FRAME_HEADER_SIZE]u8 {
        const sid = _.stream_id & MAX_STREAM_ID;
        let out: [FRAME_HEADER_SIZE]u8 = [
            u8((_.length >> 16) & 0xff),
            u8((_.length >> 8) & 0xff),
            u8(_.length & 0xff),
            _.frame_type,
            _.flags,
            u8((sid >> 24) & 0xff),
            u8((sid >> 16) & 0xff),
            u8((sid >> 8) & 0xff),
            u8(sid & 0xff),
        ];
        return out;
    }

    fn has(flag: u8): bool {
        return (_.flags & flag) != 0;
    }
}

fn readU32(payload: []const u8, at: usize): u32 {
    return (u32(payload[at]) << 24) |
        (u32(payload[at + 1]) << 16) |
        (u32(payload[at + 2]) << 8) |
        u32(payload[at + 3]);
}

fn readU31(raw: [4]u8): u32 {
    const val: u32 = (u32(raw[0]) << 24) |
        (u32(raw[1]) << 16) |
        (u32(raw[2]) << 8) |
        u32(raw[3]);
    return val & MAX_STREAM_ID;
}

/// A frame its receiver has to answer with GOAWAY or RST_STREAM.
pub struct FrameError {
    code: ErrorCode,
    /// The stream to reset, or 0 for a connection error.
    stream_id: u32,
    reason: []const u8,

    static fn connection(code: ErrorCode, reason: []const u8): FrameError {
        return FrameError{
            code: code,
            stream_id: 0,
            reason: reason,
        };
    }
}

/// Half-open byte range `[start, end)`.
pub struct ByteRange {
    start: usize,
    end: usize,
}

pub union(enum) RangeResult {
    ok: ByteRange,
    frame_err: FrameError,
}

pub union(enum) SliceResult {
    ok: []const u8,
    frame_err: FrameError,
}

/// Header paired with a borrowed payload slice (partial or complete).
pub struct FramePayload {
    header: FrameHeader,
    payload: []const u8,
}

pub union(enum) NextFrame {
    /// The frame header is incomplete.
    need_header: void,
    /// `payload` is the part of the payload that has arrived.
    partial: FramePayload,
    complete: FramePayload,
}

pub union(enum) NextFrameResult {
    ok: NextFrame,
    frame_err: FrameError,
}

/// Splits the first frame off `input`. A length over `max_frame_size` is refused before its payload arrives (§4.2).
pub fn nextFrame(input: []const u8, max_frame_size: u32): NextFrameResult {
    if (input.len < FRAME_HEADER_SIZE) {
        return NextFrameResult{ ok: NextFrame{ need_header: {} } };
    }
    const raw: [FRAME_HEADER_SIZE]u8 = [
        input[0], input[1], input[2],
        input[3], input[4],
        input[5], input[6], input[7], input[8],
    ];
    const header = FrameHeader.parse(raw);
    if (header.length > max_frame_size) {
        return NextFrameResult{
            frame_err: FrameError.connection(
                ErrorCode.FRAME_SIZE_ERROR,
                "frame exceeds SETTINGS_MAX_FRAME_SIZE",
            ),
        };
    }
    const rest = input[FRAME_HEADER_SIZE..];
    const need: usize = usize(header.length);
    if (rest.len >= need) {
        return NextFrameResult{
            ok: NextFrame{
                complete: FramePayload{
                    header: header,
                    payload: rest[0..need],
                },
            },
        };
    }
    return NextFrameResult{
        ok: NextFrame{
            partial: FramePayload{
                header: header,
                payload: rest,
            },
        },
    };
}

/// Owned byte buffer with deterministic RAII cleanup (`~init()`), isolating raw
/// allocator calls inside `unsafe {}` so callers remain 100% Safe CP.
pub struct FrameBuffer {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,

    static fn init(): FrameBuffer {
        return FrameBuffer{ ptr: undefined, len_val: 0, cap_val: 0 };
    }

    static fn withCapacity(initial_cap: usize): FrameBuffer {
        let buf = FrameBuffer.init();
        if (initial_cap > 0) {
            buf.ensureCapacity(initial_cap);
        }
        return move buf;
    }

    static fn fromSlice(data: []const u8): FrameBuffer {
        if (data.len == 0) {
            return FrameBuffer.init();
        }
        let buf = FrameBuffer.withCapacity(data.len);
        buf.extendFromSlice(data);
        return move buf;
    }

    fn len(): usize {
        return _.len_val;
    }

    fn capacity(): usize {
        return _.cap_val;
    }

    fn isEmpty(): bool {
        return _.len_val == 0;
    }

    fn slice(): []const u8 {
        if (_.len_val == 0) {
            let empty: [0]u8 = undefined;
            return empty[0..0];
        }
        return unsafe { _.ptr[0.._.len_val] };
    }

    fn clear(*_) {
        _.len_val = 0;
    }

    /// Fallible capacity reservation; returns `false` on overflow or allocation failure.
    fn tryReserve(*_, additional: usize): bool {
        const needed = std.math.add(usize, _.len_val, additional) catch return false;
        if (needed <= _.cap_val) return true;
        let new_cap: usize = if (_.cap_val == 0) 16 else _.cap_val;
        while (new_cap < needed) {
            const doubled = std.math.mul(usize, new_cap, 2) catch needed;
            new_cap = if (doubled < needed) needed else doubled;
            if (new_cap == needed) break;
        }
        unsafe {
            if (_.cap_val == 0) {
                const mem = bun.default_allocator.alloc(u8, new_cap) catch return false;
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            } else {
                const old_slice = _.ptr[0.._.cap_val];
                const mem = bun.default_allocator.realloc(old_slice, new_cap) catch return false;
                _.ptr = mem.ptr;
                _.cap_val = mem.len;
            }
        }
        return true;
    }

    fn ensureCapacity(*_, needed: usize) {
        if (needed <= _.cap_val) return;
        const additional = needed - _.len_val;
        if (!_.tryReserve(additional)) {
            bun.outOfMemory();
        }
    }

    fn extendFromSlice(*_, data: []const u8) {
        if (data.len == 0) return;
        const needed = _.len_val + data.len;
        if (needed > _.cap_val) {
            _.ensureCapacity(needed);
        }
        unsafe {
            @memcpy(_.ptr[_.len_val..needed], data);
        }
        _.len_val = needed;
    }

    /// Removes the first `count` bytes in place, shifting the remaining bytes to index 0.
    fn drainPrefix(*_, count: usize) {
        std.debug.assert(count <= _.len_val);
        if (count == 0) return;
        const rem = _.len_val - count;
        if (rem > 0) {
            unsafe {
                std.mem.copyForwards(u8, _.ptr[0..rem], _.ptr[count.._.len_val]);
            }
        }
        _.len_val = rem;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe {
                bun.default_allocator.free(_.ptr[0.._.cap_val]);
            }
            _.cap_val = 0;
            _.len_val = 0;
        }
    }
}

/// What a connection keeps of its read buffer after the first `parsed` bytes.
/// Consumes `buffer` by ownership (`move`). A mostly spent buffer is dropped for a copy of the rest.
/// A mostly unparsed one is kept, so a frame that comes in many reads isn't copied at each.
pub fn unparsedRest(move buffer: FrameBuffer, parsed: usize): FrameBuffer {
    std.debug.assert(parsed <= buffer.len());
    const remaining = buffer.len() - parsed;
    if (remaining * 2 < buffer.capacity()) {
        const rest_slice = buffer.slice()[parsed..];
        let fresh = FrameBuffer.fromSlice(rest_slice);
        drop(buffer);
        return move fresh;
    }
    let kept = move buffer;
    kept.drainPrefix(parsed);
    return move kept;
}

/// The payload range between the Pad Length octet and the padding (§6.1). `pad_length` is the payload's first octet.
pub fn unpaddedRange(header: FrameHeader, pad_length: u8?): RangeResult {
    const length: usize = usize(header.length);
    if (!header.has(Flags.PADDED)) {
        return RangeResult{ ok: ByteRange{ start: 0, end: length } };
    }
    if (pad := pad_length) {
        const pad_usize: usize = usize(pad);
        if (pad_usize < length) {
            return RangeResult{ ok: ByteRange{ start: 1, end: length - pad_usize } };
        }
    }
    return RangeResult{
        frame_err: FrameError.connection(
            ErrorCode.PROTOCOL_ERROR,
            "padding exceeds the frame payload",
        ),
    };
}

fn unpadded(header: FrameHeader, payload: []const u8): SliceResult {
    const first_byte: u8? = if (payload.len > 0) payload[0] else null;
    return switch (unpaddedRange(header, first_byte)) {
        .ok r => SliceResult{ ok: payload[r.start..r.end] },
        .frame_err e => SliceResult{ frame_err: e },
    };
}

pub struct DataFrame {
    data: []const u8,
    end_stream: bool,
}

pub struct HeadersFrame {
    fragment: []const u8,
    end_stream: bool,
    end_headers: bool,
}

pub struct PushPromiseFrame {
    promised_id: u32,
    fragment: []const u8,
    end_headers: bool,
}

pub struct PingFrame {
    ack: bool,
    payload: [8]u8,
}

pub struct GoAwayFrame {
    last_stream_id: u32,
    code: ErrorCode,
    debug: []const u8,
}

pub struct ContinuationFrame {
    fragment: []const u8,
    end_headers: bool,
}

/// One complete inbound frame that passed every check its own bytes decide.
pub union(enum) Frame {
    data: DataFrame,
    headers: HeadersFrame,
    priority: void,
    rst_stream: ErrorCode,
    settings: Entries,
    settings_ack: void,
    push_promise: PushPromiseFrame,
    ping: PingFrame,
    go_away: GoAwayFrame,
    /// `increment` is never 0.
    window_update: u32,
    continuation: ContinuationFrame,
    /// An extension frame. Its payload is unchecked.
    alt_svc: void,
    /// An extension frame. Its payload is unchecked.
    origin: void,
    unknown: void,

    /// `payload` is all `header.length` octets. `max_settings` caps the entries of one SETTINGS frame.
    static fn parse(header: FrameHeader, payload: []const u8, max_settings: usize): FrameParseResult {
        return parseFrame(header, payload, max_settings);
    }
}

pub union(enum) FrameParseResult {
    ok: Frame,
    frame_err: FrameError,
}

/// Parses and validates a complete inbound frame payload against its header (§4, §6).
pub fn parseFrame(header: FrameHeader, payload: []const u8, max_settings: usize): FrameParseResult {
    std.debug.assert(payload.len == usize(header.length));
    const frame_type = FrameType.fromU8(header.frame_type) ?? {
        return FrameParseResult{ ok: Frame{ unknown: {} } };
    };
    const on_connection = header.stream_id == 0;
    const misplaced = switch (frame_type) {
        .Settings, .Ping, .GoAway => !on_connection,
        .Data, .Headers, .Priority, .RstStream, .PushPromise, .Continuation => on_connection,
        .WindowUpdate, .AltSvc, .Origin => false,
    };
    if (misplaced) {
        return FrameParseResult{
            frame_err: FrameError.connection(
                ErrorCode.PROTOCOL_ERROR,
                "frame on the wrong kind of stream",
            ),
        };
    }
    const wrong_length = switch (frame_type) {
        .Priority => payload.len != 5,
        .RstStream, .WindowUpdate => payload.len != 4,
        .Ping => payload.len != 8,
        .GoAway => payload.len < 8,
        .Settings => header.has(Flags.ACK) && payload.len != 0,
        else => false,
    };
    if (wrong_length) {
        return FrameParseResult{
            frame_err: FrameError.connection(
                ErrorCode.FRAME_SIZE_ERROR,
                "frame has the wrong length for its type",
            ),
        };
    }
    const end_stream = header.has(Flags.END_STREAM);
    const end_headers = header.has(Flags.END_HEADERS);
    switch (frame_type) {
        .Data => return switch (unpadded(header, payload)) {
            .ok data => FrameParseResult{
                ok: Frame{ data: DataFrame{ data: data, end_stream: end_stream } },
            },
            .frame_err e => FrameParseResult{ frame_err: e },
        },
        .Headers => {
            let fragment: []const u8 = "";
            switch (unpadded(header, payload)) {
                .ok s => fragment = s,
                .frame_err e => return FrameParseResult{ frame_err: e },
            }
            if (header.has(Flags.PRIORITY)) {
                if (fragment.len < 5) {
                    return FrameParseResult{
                        frame_err: FrameError.connection(
                            ErrorCode.FRAME_SIZE_ERROR,
                            "HEADERS priority fields are truncated",
                        ),
                    };
                }
                fragment = fragment[5..];
            }
            return FrameParseResult{
                ok: Frame{
                    headers: HeadersFrame{
                        fragment: fragment,
                        end_stream: end_stream,
                        end_headers: end_headers,
                    },
                },
            };
        },
        .Priority => return FrameParseResult{ ok: Frame{ priority: {} } },
        .RstStream => return FrameParseResult{
            ok: Frame{ rst_stream: ErrorCode.init(readU32(payload, 0)) },
        },
        .Settings => {
            if (header.has(Flags.ACK)) {
                return FrameParseResult{ ok: Frame{ settings_ack: {} } };
            }
            return switch (Entries.parse(payload, max_settings)) {
                .ok entries => FrameParseResult{ ok: Frame{ settings: entries } },
                .frame_err e => FrameParseResult{ frame_err: e },
            };
        },
        .PushPromise => {
            let body: []const u8 = "";
            switch (unpadded(header, payload)) {
                .ok s => body = s,
                .frame_err e => return FrameParseResult{ frame_err: e },
            }
            if (body.len < 4) {
                return FrameParseResult{
                    frame_err: FrameError.connection(
                        ErrorCode.FRAME_SIZE_ERROR,
                        "PUSH_PROMISE has no promised stream id",
                    ),
                };
            }
            const id_raw: [4]u8 = [body[0], body[1], body[2], body[3]];
            return FrameParseResult{
                ok: Frame{
                    push_promise: PushPromiseFrame{
                        promised_id: readU31(id_raw),
                        fragment: body[4..],
                        end_headers: end_headers,
                    },
                },
            };
        },
        .Ping => {
            let opaque_bytes: [8]u8 = [
                payload[0], payload[1], payload[2], payload[3],
                payload[4], payload[5], payload[6], payload[7],
            ];
            return FrameParseResult{
                ok: Frame{
                    ping: PingFrame{
                        ack: header.has(Flags.ACK),
                        payload: opaque_bytes,
                    },
                },
            };
        },
        .GoAway => return FrameParseResult{
            ok: Frame{
                go_away: GoAwayFrame{
                    last_stream_id: readU32(payload, 0) & MAX_STREAM_ID,
                    code: ErrorCode.init(readU32(payload, 4)),
                    debug: payload[8..],
                },
            },
        },
        .WindowUpdate => {
            const increment = readU32(payload, 0) & MAX_STREAM_ID;
            if (increment == 0) {
                return FrameParseResult{
                    frame_err: FrameError{
                        code: ErrorCode.PROTOCOL_ERROR,
                        stream_id: header.stream_id,
                        reason: "WINDOW_UPDATE with 0 increment",
                    },
                };
            }
            return FrameParseResult{ ok: Frame{ window_update: increment } };
        },
        .Continuation => return FrameParseResult{
            ok: Frame{
                continuation: ContinuationFrame{
                    fragment: payload,
                    end_headers: end_headers,
                },
            },
        },
        .AltSvc => return FrameParseResult{ ok: Frame{ alt_svc: {} } },
        .Origin => return FrameParseResult{ ok: Frame{ origin: {} } },
    }
}
