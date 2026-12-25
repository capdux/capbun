// Source: bun-v1.5.0 src/http_types/h2/flow_control.rs
//! HTTP/2 flow-control windows (RFC 9113 §6.9), per connection and per stream.

import std from "std";

pub const DEFAULT_WINDOW_SIZE: u32 = 65_535;
pub const MAX_WINDOW_SIZE: u32 = 0x7fff_ffff;

/// RFC 9113 §7 FLOW_CONTROL_ERROR wire code (0x3).
pub const FLOW_CONTROL_ERROR_CODE: u32 = 0x3;

pub err FlowControlError {
    FlowControlError,
}

/// How much DATA we may still send. Negative after the peer lowers SETTINGS_INITIAL_WINDOW_SIZE (§6.9.2).
pub struct SendWindow {
    window: i64,

    static fn init(initial: u32): SendWindow {
        return SendWindow{ window: @as(i64, initial) };
    }

    @inline fn available(): usize {
        if (_.window <= 0) return 0;
        return @intCast(_.window);
    }

    @inline fn consume(*_, octets: usize) {
        _.window -= @as(i64, @intCast(octets));
    }

    /// Applies a WINDOW_UPDATE. A window past 2^31-1 is a FLOW_CONTROL_ERROR and stays as it was (§6.9.1).
    fn increase(*_, increment: u32)! {
        _.shift(@as(i64, increment))?;
    }

    /// Applies a change of the peer's SETTINGS_INITIAL_WINDOW_SIZE, under the same limit (§6.9.2).
    fn shift(*_, delta: i64)! {
        const next = _.window + delta;
        if (next > @as(i64, MAX_WINDOW_SIZE)) {
            return error.FlowControlError;
        }
        _.window = next;
    }

    @inline fn raw(): i64 {
        return _.window;
    }
}

/// How much DATA the peer may still send: the advertised size and what it has used of it.
pub struct RecvWindow {
    size_val: i64,
    consumed: i64,

    static fn init(initial: u32): RecvWindow {
        return RecvWindow{
            size_val: @as(i64, initial),
            consumed: 0,
        };
    }

    /// The advertised size.
    @inline fn size(): i64 {
        return _.size_val;
    }

    @inline fn onData(*_, octets: usize) {
        _.consumed += @as(i64, @intCast(octets));
    }

    /// Returns true if the peer overran the window. `floor` is a larger size it may still go by (§6.5.3).
    @inline fn isOverflowed(floor: u32): bool {
        const limit = @max(_.size_val, @as(i64, floor));
        return _.consumed > limit;
    }

    /// Returns true once half the window is used.
    @inline fn needsUpdate(): bool {
        return _.consumed > 0 && _.consumed >= @divTrunc(_.size_val, 2);
    }

    /// The increment of the next WINDOW_UPDATE, or 0. Gives those octets back to the peer.
    fn takeUpdate(*_): u32 {
        const max_i64 = @as(i64, MAX_WINDOW_SIZE);
        const clamped = if (_.consumed <= 0) @as(i64, 0) else @min(_.consumed, max_i64);
        _.consumed -= clamped;
        return @intCast(clamped);
    }

    @inline fn grow(*_, delta: i64) {
        _.size_val += delta;
    }
}

/// Self-check suite mirroring RFC 9113 §6.9 unit tests.
pub fn runSelfTests() {
    // send_window_stops_at_the_maximum
    {
        let window = SendWindow.init(MAX_WINDOW_SIZE);
        let overflow_err = false;
        window.increase(1) catch { overflow_err = true; };
        std.debug.assert(overflow_err);
        std.debug.assert(window.available() == @as(usize, MAX_WINDOW_SIZE));
        window.consume(1);
        window.increase(1) catch unreachable;
    }
    // send_window_goes_negative_and_recovers
    {
        let window = SendWindow.init(100);
        window.consume(80);
        window.shift(-50) catch unreachable;
        std.debug.assert(window.available() == 0);
        window.increase(40) catch unreachable;
        std.debug.assert(window.available() == 10);
    }
    // recv_window_replenishes_at_half
    {
        let window = RecvWindow.init(100);
        window.onData(49);
        std.debug.assert(!window.needsUpdate());
        window.onData(11);
        std.debug.assert(window.needsUpdate());
        std.debug.assert(window.takeUpdate() == 60);
        std.debug.assert(window.takeUpdate() == 0);
    }
    // recv_window_overflow_honors_the_floor
    {
        let window = RecvWindow.init(10);
        window.onData(11);
        std.debug.assert(window.isOverflowed(0));
        std.debug.assert(!window.isOverflowed(65_535));
    }
}
