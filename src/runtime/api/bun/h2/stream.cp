// Source: bun-v1.5.0 src/runtime/api/bun/h2/stream.rs | Eco: standalone
//! HTTP/2 stream state machine (RFC 9113 §5.1). Pure.

pub enum State: u8 {
    Idle = 1,
    Open = 2,
    ReservedLocal = 3,
    ReservedRemote = 4,
    HalfClosedLocal = 5,
    HalfClosedRemote = 6,
    Closed = 7,
}

pub enum Event {
    SendHeaders,
    RecvHeaders,
    SendHeadersEndStream,
    RecvHeadersEndStream,
    SendEndStream,
    RecvEndStream,
    SendPushPromise,
    RecvPushPromise,
    SendRst,
    RecvRst,
}

pub err TransitionError {
    Protocol,
    StreamClosed,
}

/// Apply `ev` to `state`, returning the new state per §5.1, or an error the caller raises.
pub fn transition(state: State, ev: Event): State ! TransitionError {
    return switch (state) {
        .Idle => switch (ev) {
            .SendHeaders, .RecvHeaders => .Open,
            .SendHeadersEndStream => .HalfClosedLocal,
            .RecvHeadersEndStream => .HalfClosedRemote,
            .SendPushPromise => .ReservedLocal,
            .RecvPushPromise => .ReservedRemote,
            else => error.Protocol,
        },
        .ReservedLocal => switch (ev) {
            .SendHeaders => .HalfClosedRemote,
            .SendHeadersEndStream => .Closed,
            .SendRst, .RecvRst => .Closed,
            else => error.Protocol,
        },
        .ReservedRemote => switch (ev) {
            .RecvHeaders => .HalfClosedLocal,
            .RecvHeadersEndStream => .Closed,
            .SendRst, .RecvRst => .Closed,
            else => error.Protocol,
        },
        .Open => switch (ev) {
            .SendEndStream, .SendHeadersEndStream => .HalfClosedLocal,
            .RecvEndStream, .RecvHeadersEndStream => .HalfClosedRemote,
            .SendRst, .RecvRst => .Closed,
            .SendHeaders, .RecvHeaders => .Open,
            else => error.Protocol,
        },
        .HalfClosedLocal => switch (ev) {
            .RecvEndStream, .RecvHeadersEndStream => .Closed,
            .RecvHeaders => .HalfClosedLocal,
            .SendRst, .RecvRst => .Closed,
            else => error.Protocol,
        },
        .HalfClosedRemote => switch (ev) {
            .SendEndStream, .SendHeadersEndStream => .Closed,
            .SendHeaders => .HalfClosedRemote,
            .SendRst, .RecvRst => .Closed,
            .RecvEndStream, .RecvHeaders, .RecvHeadersEndStream => error.StreamClosed,
            else => error.Protocol,
        },
        .Closed => switch (ev) {
            .SendRst, .RecvRst => .Closed,
            else => error.StreamClosed,
        },
    };
}

pub fn canReceiveData(state: State): bool {
    return state == .Open || state == .HalfClosedLocal;
}

pub fn canSendData(state: State): bool {
    return state == .Open || state == .HalfClosedRemote;
}

/// Request methods that affect response body framing (bun-v1.5.0).
pub enum RequestMethod: u8 {
    Other = 0,
    Head = 1,
    Connect = 2,

    static fn fromMethod(value: []const u8): RequestMethod {
        if (value.len == 4 && value[0] == 'H' && value[1] == 'E' && value[2] == 'A' && value[3] == 'D') {
            return .Head;
        }
        if (value.len == 7 && value[0] == 'C' && value[1] == 'O' && value[2] == 'N' && value[3] == 'N' && value[4] == 'E' && value[5] == 'C' && value[6] == 'T') {
            return .Connect;
        }
        return .Other;
    }
}

pub enum ResetBy: u8 {
    Peer = 0,
    Us = 1,
}

pub enum PaddingStrategy: u8 {
    None = 0,
    Aligned = 1,
    Max = 2,

    fn paddingFor(frame_len: usize, max_len: usize): u8 {
        return switch (_) {
            .None => 0,
            .Aligned => blk: {
                const past = (frame_len + 9) % 8;
                if (past == 0) break :blk 0;
                const padded = @min(frame_len + (8 - past), max_len);
                const diff = if (padded > frame_len) padded - frame_len else 0;
                break :blk @as(u8, @intCast(@min(diff, 255)));
            },
            .Max => blk: {
                const diff = if (max_len > frame_len) max_len - frame_len else 0;
                break :blk @as(u8, @intCast(@min(diff, 255)));
            },
        };
    }
}

pub enum OpenedBy: u8 {
    Peer = 0,
    Us = 1,
}
