// Source: bun-v1.5.0 src/http_types/h2/stream.rs
//! The HTTP/2 stream state machine (RFC 9113 §5.1).

/// The values are nghttp2's `nghttp2_stream_proto_state`, which node:http2 reports as `stream.state.state`.
pub enum State: u8 {
    Idle = 1,
    Open = 2,
    ReservedLocal = 3,
    ReservedRemote = 4,
    HalfClosedLocal = 5,
    HalfClosedRemote = 6,
    Closed = 7,

    /// Returns true while the peer's half is open.
    fn canReceive(): bool {
        return _ == .Open || _ == .HalfClosedLocal;
    }

    /// Returns true while our half is open.
    fn canSend(): bool {
        return _ == .Open || _ == .HalfClosedRemote;
    }

    /// Returns the numeric nghttp2 protocol state code.
    fn toU8(): u8 {
        return @intFromEnum(_);
    }
}

/// `Send*` is a frame we wrote, `Recv*` one the peer sent. END_STREAM is its own event after the frame that carried it.
pub enum Event: u8 {
    SendHeaders,
    RecvHeaders,
    SendEndStream,
    RecvEndStream,
    SendPushPromise,
    RecvPushPromise,
    Reset,
}

/// Error returned when an HTTP/2 stream event is illegal in the current stream state.
pub err TransitionError {
    /// The state doesn't allow the frame.
    Protocol,
    /// The half the frame belongs to is already closed.
    StreamClosed,
}

/// Applies a single RFC 9113 §5.1 stream state transition.
/// Both `state` and `event` are passed by read-only value (`Copy` enums).
pub fn transition(state: State, event: Event): State!TransitionError {
    if (state == .Idle) {
        return switch (event) {
            .SendHeaders, .RecvHeaders => .Open,
            .SendPushPromise => .ReservedLocal,
            .RecvPushPromise => .ReservedRemote,
            else => error.Protocol,
        };
    }

    if (event == .Reset) {
        return .Closed;
    }

    return switch (state) {
        .Idle => unreachable,
        .ReservedLocal => switch (event) {
            .SendHeaders => .HalfClosedRemote,
            else => error.Protocol,
        },
        .ReservedRemote => switch (event) {
            .RecvHeaders => .HalfClosedLocal,
            else => error.Protocol,
        },
        .Open => switch (event) {
            .SendHeaders, .RecvHeaders => .Open,
            .SendEndStream => .HalfClosedLocal,
            .RecvEndStream => .HalfClosedRemote,
            .SendPushPromise, .RecvPushPromise => error.Protocol,
            .Reset => unreachable,
        },
        .HalfClosedLocal => switch (event) {
            .RecvHeaders => .HalfClosedLocal,
            .RecvEndStream => .Closed,
            .SendHeaders, .SendEndStream => error.StreamClosed,
            .SendPushPromise, .RecvPushPromise => error.Protocol,
            .Reset => unreachable,
        },
        .HalfClosedRemote => switch (event) {
            .SendHeaders => .HalfClosedRemote,
            .SendEndStream => .Closed,
            .RecvHeaders, .RecvEndStream => error.StreamClosed,
            .SendPushPromise, .RecvPushPromise => error.Protocol,
            .Reset => unreachable,
        },
        .Closed => switch (event) {
            .RecvHeaders, .RecvEndStream, .SendHeaders, .SendEndStream => error.StreamClosed,
            .SendPushPromise, .RecvPushPromise => error.Protocol,
            .Reset => unreachable,
        },
    };
}

/// Runs a sequence of events starting from `State.Idle`.
pub fn runEvents(events: []const Event): State!TransitionError {
    let state: State = .Idle;
    for (ev of events) {
        state = transition(state, ev)?;
    }
    return state;
}
