// Source: bun-v1.5.0 src/http_types/h2/settings.rs
//! HTTP/2 SETTINGS (RFC 9113 §6.5).

import std from "std";
import frame from "./frame.cp";

const ErrorCode = frame.ErrorCode;
const FrameError = frame.FrameError;

/// RFC 9113 §6.9 maximum flow-control window size (`flow_control::MAX_WINDOW_SIZE`).
const MAX_WINDOW_SIZE: u32 = 0x7fff_ffff;

pub const ENTRY_SIZE: usize = 6;
pub const DEFAULT_MAX_FRAME_SIZE: u32 = 16_384;
pub const MAX_MAX_FRAME_SIZE: u32 = 0xff_ffff;

pub enum SettingId: u16 {
    HeaderTableSize = 0x1,
    EnablePush = 0x2,
    MaxConcurrentStreams = 0x3,
    InitialWindowSize = 0x4,
    MaxFrameSize = 0x5,
    MaxHeaderListSize = 0x6,
    /// RFC 8441 §3
    EnableConnectProtocol = 0x8,
    /// RFC 9218 §2.1
    NoRfc7540Priorities = 0x9,

    /// `null` for an id outside the registry, which §6.5.2 says to ignore.
    static fn fromU16(value: u16): SettingId? {
        return switch (value) {
            0x1 => .HeaderTableSize,
            0x2 => .EnablePush,
            0x3 => .MaxConcurrentStreams,
            0x4 => .InitialWindowSize,
            0x5 => .MaxFrameSize,
            0x6 => .MaxHeaderListSize,
            0x8 => .EnableConnectProtocol,
            0x9 => .NoRfc7540Priorities,
            else => null,
        };
    }

    fn toU16(): u16 {
        return @intFromEnum(_);
    }
}

/// One endpoint's settings. The defaults are Node's `getDefaultSettings()`.
pub struct Settings {
    header_table_size: u32 = 4_096,
    enable_push: bool = true,
    max_concurrent_streams: u32 = std.math.maxInt(u32),
    initial_window_size: u32 = 65_535,
    max_frame_size: u32 = DEFAULT_MAX_FRAME_SIZE,
    max_header_list_size: u32 = 65_535,
    enable_connect_protocol: bool = false,

    static fn default(): Settings {
        return Settings{
            header_table_size: 4_096,
            enable_push: true,
            max_concurrent_streams: std.math.maxInt(u32),
            initial_window_size: 65_535,
            max_frame_size: DEFAULT_MAX_FRAME_SIZE,
            max_header_list_size: 65_535,
            enable_connect_protocol: false,
        };
    }

    /// Applies a validated setting entry in-place via exclusive mutable borrow `*_`.
    fn apply(*_, id: SettingId, value: u32) {
        switch (id) {
            .HeaderTableSize => _.header_table_size = value,
            .EnablePush => _.enable_push = value != 0,
            .MaxConcurrentStreams => _.max_concurrent_streams = value,
            .InitialWindowSize => _.initial_window_size = value,
            .MaxFrameSize => _.max_frame_size = value,
            .MaxHeaderListSize => _.max_header_list_size = value,
            .EnableConnectProtocol => _.enable_connect_protocol = value != 0,
            .NoRfc7540Priorities => {},
        }
    }
}

/// The connection error for a value outside its range (§6.5.2).
fn rangeError(id: u16, value: u32): ErrorCode? {
    const setting_id = SettingId.fromU16(id) ?? return null;
    return switch (setting_id) {
        .EnablePush, .EnableConnectProtocol, .NoRfc7540Priorities => if (value > 1) ErrorCode.PROTOCOL_ERROR else null,
        .InitialWindowSize => if (value > MAX_WINDOW_SIZE) ErrorCode.FLOW_CONTROL_ERROR else null,
        .MaxFrameSize => if (value < DEFAULT_MAX_FRAME_SIZE || value > MAX_MAX_FRAME_SIZE) ErrorCode.PROTOCOL_ERROR else null,
        else => null,
    };
}

/// Encodes a `(id, value)` SETTINGS entry into its 6-byte big-endian wire representation.
pub fn entry(id: u16, value: u32): [ENTRY_SIZE]u8 {
    let out: [ENTRY_SIZE]u8 = [
        u8((id >> 8) & 0xff),
        u8(id & 0xff),
        u8((value >> 24) & 0xff),
        u8((value >> 16) & 0xff),
        u8((value >> 8) & 0xff),
        u8(value & 0xff),
    ];
    return out;
}

/// Decoded `(id, value)` pair yielded by `Entries.next`.
pub struct SettingEntry {
    id: u16,
    value: u32,
}

/// Result of parsing a SETTINGS payload.
pub union(enum) EntriesParseResult {
    ok: Entries,
    frame_err: FrameError,
}

/// The `(id, value)` entries of a SETTINGS payload, in wire order. Every value is in range.
/// Borrows the underlying frame payload slice without allocation.
pub struct Entries {
    raw: []const u8,
    offset: usize = 0,

    /// Validates payload alignment (multiple of 6), entry count cap, and per-setting ranges.
    static fn parse(payload: []const u8, max_entries: usize): EntriesParseResult {
        if (payload.len % ENTRY_SIZE != 0) {
            return EntriesParseResult{
                frame_err: FrameError.connection(
                    ErrorCode.FRAME_SIZE_ERROR,
                    "SETTINGS length is not a multiple of 6",
                ),
            };
        }
        const count = payload.len / ENTRY_SIZE;
        if (count > max_entries) {
            return EntriesParseResult{
                frame_err: FrameError.connection(
                    ErrorCode.ENHANCE_YOUR_CALM,
                    "SETTINGS: too many settings entries",
                ),
            };
        }
        const entries = Entries{ raw: payload, offset: 0 };
        let unchecked = entries;
        while (item := unchecked.next()) {
            if (code := rangeError(item.id, item.value)) {
                return EntriesParseResult{
                    frame_err: FrameError.connection(code, "SETTINGS value out of range"),
                };
            }
        }
        return EntriesParseResult{ ok: entries };
    }

    /// Returns the number of remaining entries.
    fn remaining(): usize {
        return (_.raw.len - _.offset) / ENTRY_SIZE;
    }

    /// Advances the cursor via exclusive mutable borrow `*_` and decodes the next `(id, value)`.
    fn next(*_): SettingEntry? {
        if (_.offset + ENTRY_SIZE > _.raw.len) {
            return null;
        }
        const base = _.offset;
        _.offset = base + ENTRY_SIZE;
        const id: u16 = (u16(_.raw[base]) << 8) | u16(_.raw[base + 1]);
        const value: u32 = (u32(_.raw[base + 2]) << 24) |
            (u32(_.raw[base + 3]) << 16) |
            (u32(_.raw[base + 4]) << 8) |
            u32(_.raw[base + 5]);
        return SettingEntry{ id: id, value: value };
    }
}
