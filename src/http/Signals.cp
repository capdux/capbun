// Source: bun-v1.5.0 src/http/Signals.rs | Eco: decouple
// HTTP atomic signaling, cancellation flags, and receive backpressure

pub const BODY_HIGH_WATER_MARK: usize = 256 * 1024;

pub enum Field {
    HeaderProgress,
    Aborted,
    CertErrors,
    BodyUnread,
}

pub enum BodyReceiveMode: u8 {
    Flowing = 0,
    Paused = 1,
    BufferAll = 2,
    Abandoned = 3,
    Unclaimed = 4,

    static fn fromU8(v: u8): BodyReceiveMode {
        return switch (v) {
            1 => .Paused,
            2 => .BufferAll,
            3 => .Abandoned,
            4 => .Unclaimed,
            else => .Flowing,
        };
    }
}

export @value struct Store {
    header_progress: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    response_body_streaming: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    aborted: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    cert_errors: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    upgraded: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    body_unread: std.atomic.Value(bool) = std.atomic.Value(bool).init(false),
    body_receive_mode: std.atomic.Value(u8) = std.atomic.Value(u8).init(@intFromEnum(BodyReceiveMode.Flowing)),

    /// For a body whose consumer attaches after the response head arrives: `Unclaimed`.
    static fn unclaimed(): Store {
        return Store{
            body_receive_mode: std.atomic.Value(u8).init(@intFromEnum(BodyReceiveMode.Unclaimed)),
        };
    }

    fn to(*_): Signals {
        return {
            header_progress: &_.header_progress,
            response_body_streaming: &_.response_body_streaming,
            aborted: &_.aborted,
            cert_errors: &_.cert_errors,
            upgraded: &_.upgraded,
            body_unread: &_.body_unread,
            body_receive_mode: &_.body_receive_mode,
        };
    }

    fn toWithBackpressure(*_): Signals {
        return _.to();
    }

    fn bodyReceiveMode(): BodyReceiveMode {
        return BodyReceiveMode.fromU8(_.body_receive_mode.load(.acquire));
    }

    fn pauseReceive(*_) {
        let cur = _.body_receive_mode.load(.acquire);
        while (cur == @intFromEnum(BodyReceiveMode.Flowing) || cur == @intFromEnum(BodyReceiveMode.Unclaimed)) {
            if (prev := _.body_receive_mode.cmpxchgWeak(cur, @intFromEnum(BodyReceiveMode.Paused), .acq_rel, .acquire)) {
                cur = prev;
            } else {
                return;
            }
        }
    }

    /// A streaming consumer attached: `Unclaimed` or `Paused -> Flowing`. The caller resumes.
    fn receiveOnDemand(*_) {
        let cur = _.body_receive_mode.load(.acquire);
        while (cur == @intFromEnum(BodyReceiveMode.Unclaimed) || cur == @intFromEnum(BodyReceiveMode.Paused)) {
            if (prev := _.body_receive_mode.cmpxchgWeak(cur, @intFromEnum(BodyReceiveMode.Flowing), .acq_rel, .acquire)) {
                cur = prev;
            } else {
                return;
            }
        }
    }

    fn unpauseReceive(*_): bool {
        return _.body_receive_mode.cmpxchgStrong(
            @intFromEnum(BodyReceiveMode.Paused),
            @intFromEnum(BodyReceiveMode.Flowing),
            .acq_rel,
            .monotonic,
        ) == null;
    }

    fn receiveAll(*_): bool {
        return _.body_receive_mode.swap(@intFromEnum(BodyReceiveMode.BufferAll), .acq_rel) == @intFromEnum(BodyReceiveMode.Paused);
    }

    fn claimStreaming(*_): bool {
        return _.body_receive_mode.cmpxchgStrong(
            @intFromEnum(BodyReceiveMode.Unclaimed),
            @intFromEnum(BodyReceiveMode.Flowing),
            .acq_rel,
            .acquire,
        ) == null;
    }

    fn abandon(*_): bool {
        return _.body_receive_mode.swap(@intFromEnum(BodyReceiveMode.Abandoned), .acq_rel) == @intFromEnum(BodyReceiveMode.Paused);
    }
}

export @root struct Signals {
    header_progress: *std.atomic.Value(bool)? = null,
    response_body_streaming: *std.atomic.Value(bool)? = null,
    aborted: *std.atomic.Value(bool)? = null,
    cert_errors: *std.atomic.Value(bool)? = null,
    upgraded: *std.atomic.Value(bool)? = null,
    body_unread: *std.atomic.Value(bool)? = null,
    body_receive_mode: *std.atomic.Value(u8)? = null,

    fn isEmpty(): bool {
        return _.aborted == null && _.response_body_streaming == null && _.header_progress == null && _.cert_errors == null && _.upgraded == null && _.body_unread == null && _.body_receive_mode == null;
    }

    fn canAbort(): bool {
        return !_.isEmpty();
    }

    fn hasBackpressure(): bool {
        return _.body_receive_mode != null;
    }

    fn get(comptime field: std.meta.FieldEnum(Signals)): bool {
        let ptr: *std.atomic.Value(bool) = @field(_, @tagName(field)) ?? return false;
        return ptr.load(.monotonic);
    }

    fn bodyReceiveMode(): BodyReceiveMode {
        const ptr: *std.atomic.Value(u8) = _.body_receive_mode ?? return .BufferAll;
        return BodyReceiveMode.fromU8(ptr.load(.acquire));
    }

    fn isReceivePaused(): bool {
        return _.bodyReceiveMode() == .Paused;
    }

    /// `BufferAll`, or a consumer without backpressure.
    fn wantsWholeBody(): bool {
        return _.bodyReceiveMode() == .BufferAll;
    }

    fn isAbandoned(): bool {
        return _.bodyReceiveMode() == .Abandoned;
    }

    fn isBodyAbandoned(): bool {
        return _.isAbandoned();
    }

    fn isUnclaimed(): bool {
        return _.bodyReceiveMode() == .Unclaimed;
    }

    /// `Unclaimed -> Paused`: a whole body waits for the consumer, which resumes the transport.
    fn holdForConsumer(): bool {
        const ptr: *std.atomic.Value(u8) = _.body_receive_mode ?? return false;
        return ptr.cmpxchgStrong(
            @intFromEnum(BodyReceiveMode.Unclaimed),
            @intFromEnum(BodyReceiveMode.Paused),
            .acq_rel,
            .monotonic,
        ) == null;
    }

    fn isBoundedDecode(): bool {
        const m = _.bodyReceiveMode();
        return m == .Flowing || m == .Paused || m == .Unclaimed;
    }
}
