// Source: bun-v1.5.0 src/http/h2_client/dispatch.rs | Eco: decouple
// HTTP/2 frame dispatcher in CP language

import { ClientSession } from "./ClientSession.cp";
import { Stream } from "./Stream.cp";
import * as wire from "../H2FrameParser.cp";
import { local_max_continuations, local_max_header_list_size, write_buffer_control_limit } from "../H2Client.cp";

import bun from "bun";
const strings = bun.strings;
const log = bun.Output.scoped(.h2_client, .hidden);

pub struct ClearRetainingCapacityGuard<T> {
    ptr: *T!,

    ~init() {
        unsafe {
            _.ptr.clearRetainingCapacity();
        }
    }
}

pub struct DeinitGuard<T> {
    ptr: *T!,

    ~init() {
        unsafe {
            _.ptr.deinit();
        }
    }
}

fn isIdleStream(session: *ClientSession, stream_id: u31): bool {
    return (stream_id & 1) == 0 || stream_id >= session.next_stream_id;
}

pub fn parseFrames(session: *ClientSession, buf: string): usize {
    let consumed: usize = 0;
    while (true) {
        const remaining = buf[consumed..];
        if (remaining.len < wire.FrameHeader.byteSize) {
            break;
        }
        let header: wire.FrameHeader = { flags: 0 };
        wire.FrameHeader.from(&header, remaining[0..wire.FrameHeader.byteSize], 0, true);
        header.streamIdentifier = wire.UInt31WithReserved.from(header.streamIdentifier).uint31;
        if (header.length > wire.DEFAULT_MAX_FRAME_SIZE) {
            session.fatal_error = error.HTTP2FrameSizeError;
            break;
        }
        const frame_len = wire.FrameHeader.byteSize + @as(usize, header.length);
        if (remaining.len < frame_len) {
            break;
        }
        dispatchFrame(session, header, remaining[wire.FrameHeader.byteSize..frame_len]);
        consumed += frame_len;
        if (session.fatal_error != null) {
            break;
        }
    }
    return consumed;
}

pub fn dispatchFrame(session: *ClientSession, header: wire.FrameHeader, payload: string) {
    log("frame type={d} len={d} flags={d} stream={d}", [header.type, header.length, header.flags, header.streamIdentifier]);

    if (session.expecting_continuation != 0 && header.type != @intFromEnum(wire.FrameType.HTTP_FRAME_CONTINUATION)) {
        session.fatal_error = error.HTTP2ProtocolError;
        return;
    }
    if (!session.settings_received && header.type != @intFromEnum(wire.FrameType.HTTP_FRAME_SETTINGS)) {
        session.fatal_error = error.HTTP2ProtocolError;
        return;
    }

    switch (header.type as wire.FrameType) {
        .HTTP_FRAME_SETTINGS => {
            if (header.streamIdentifier != 0) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            if ((header.flags & @intFromEnum(wire.SettingsFlags.ACK)) != 0) {
                if (header.length != 0) {
                    session.fatal_error = error.HTTP2FrameSizeError;
                }
                return;
            }
            if ((header.length % wire.SettingsPayloadUnit.byteSize) != 0) {
                session.fatal_error = error.HTTP2FrameSizeError;
                return;
            }
            let i: usize = 0;
            while (i + wire.SettingsPayloadUnit.byteSize <= payload.len) {
                let unit: wire.SettingsPayloadUnit = undefined;
                wire.SettingsPayloadUnit.from(&unit, payload[i..(i + wire.SettingsPayloadUnit.byteSize)], 0, true);
                switch (unit.type as wire.SettingsType) {
                    .SETTINGS_MAX_FRAME_SIZE => {
                        if (unit.value < wire.DEFAULT_MAX_FRAME_SIZE || unit.value > wire.MAX_FRAME_SIZE) {
                            session.fatal_error = error.HTTP2ProtocolError;
                            return;
                        }
                        session.remote_max_frame_size = @truncate(unit.value);
                    },
                    .SETTINGS_MAX_CONCURRENT_STREAMS => {
                        session.remote_max_concurrent_streams = unit.value;
                    },
                    .SETTINGS_ENABLE_PUSH => {
                        if (unit.value > 1) {
                            session.fatal_error = error.HTTP2ProtocolError;
                            return;
                        }
                    },
                    .SETTINGS_HEADER_TABLE_SIZE => {
                        const capped = @min(unit.value, 4096);
                        session.pending_hpack_enc_capacity = @min(session.pending_hpack_enc_capacity ?? capped, capped);
                        session.pending_hpack_enc_final = capped;
                    },
                    .SETTINGS_INITIAL_WINDOW_SIZE => {
                        if (unit.value > wire.MAX_WINDOW_SIZE) {
                            session.fatal_error = error.HTTP2FlowControlError;
                            return;
                        }
                        const delta = @as(i64, unit.value) - @as(i64, session.remote_initial_window_size);
                        session.remote_initial_window_size = unit.value;
                        for (let s of session.streams.values()) {
                            const next = @as(i64, s.send_window) + delta;
                            if (next > wire.MAX_WINDOW_SIZE) {
                                session.fatal_error = error.HTTP2FlowControlError;
                                return;
                            }
                            s.send_window = @intCast(next);
                        }
                    },
                    else => {
                        if (unit.type == 0x8 && unit.value > 1) {
                            session.fatal_error = error.HTTP2ProtocolError;
                            return;
                        }
                    }
                }
                i += wire.SettingsPayloadUnit.byteSize;
            }
            if (session.write_buffer.size() >= write_buffer_control_limit) {
                session.fatal_error = error.HTTP2EnhanceYourCalm;
                return;
            }
            session.writeFrame(.HTTP_FRAME_SETTINGS, @intFromEnum(wire.SettingsFlags.ACK), 0, "");
            session.settings_received = true;
        },
        .HTTP_FRAME_WINDOW_UPDATE => {
            if (header.length != 4) {
                session.fatal_error = error.HTTP2FrameSizeError;
                return;
            }
            const inc: i32 = @intCast(wire.UInt31WithReserved.fromBytes(payload[0..4]).uint31);
            if (header.streamIdentifier == 0) {
                if (inc == 0) {
                    session.fatal_error = error.HTTP2ProtocolError;
                    return;
                }
                const next = @as(i64, session.conn_send_window) + inc;
                if (next > wire.MAX_WINDOW_SIZE) {
                    session.fatal_error = error.HTTP2FlowControlError;
                    return;
                }
                session.conn_send_window = @intCast(next);
                session.stream_progressed = true;
            } else if (stream := session.streams.get(@truncate(header.streamIdentifier & 0x7fffffff))) {
                if (inc == 0) {
                    stream.rst(.PROTOCOL_ERROR);
                    stream.fatal_error = error.HTTP2ProtocolError;
                    return;
                }
                const next = @as(i64, stream.send_window) + inc;
                if (next > wire.MAX_WINDOW_SIZE) {
                    stream.rst(.FLOW_CONTROL_ERROR);
                    stream.fatal_error = error.HTTP2FlowControlError;
                    return;
                }
                stream.send_window = @intCast(next);
                session.stream_progressed = true;
            } else {
                const sid: u31 = @intCast(header.streamIdentifier);
                if (isIdleStream(session, sid)) {
                    session.fatal_error = error.HTTP2ProtocolError;
                    return;
                }
            }
        },
        .HTTP_FRAME_PING => {
            if (header.length != 8) {
                session.fatal_error = error.HTTP2FrameSizeError;
                return;
            }
            if (header.streamIdentifier != 0) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            if ((header.flags & @intFromEnum(wire.PingFrameFlags.ACK)) == 0) {
                if (session.write_buffer.size() >= write_buffer_control_limit) {
                    session.fatal_error = error.HTTP2EnhanceYourCalm;
                    return;
                }
                session.writeFrame(.HTTP_FRAME_PING, @intFromEnum(wire.PingFrameFlags.ACK), 0, payload[0..8]);
            } else {
                session.awaiting_ping_ack = false;
                session.stream_progressed = true;
                return;
            }
        },
        .HTTP_FRAME_PRIORITY => {
            if (header.streamIdentifier == 0) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            if (header.length != wire.StreamPriority.byteSize) {
                session.fatal_error = error.HTTP2FrameSizeError;
                return;
            }
        },
        .HTTP_FRAME_HEADERS => {
            session.continuation_count = 0;
            let fragment = payload;
            const stream_id: u31 = @intCast(header.streamIdentifier);
            if (stream := session.streams.get(stream_id)) {
                session.stream_progressed = true;
                session.liveness_ping_used = false;
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.PADDED)) != 0) {
                    if (stripped := stripPadding(fragment)) {
                        fragment = stripped;
                    } else {
                        session.fatal_error = error.HTTP2ProtocolError;
                        return;
                    }
                }
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.PRIORITY)) != 0) {
                    if (fragment.len < wire.StreamPriority.byteSize) {
                        session.fatal_error = error.HTTP2FrameSizeError;
                        return;
                    }
                    fragment = fragment[wire.StreamPriority.byteSize..];
                }
                if (fragment.len > local_max_header_list_size) {
                    session.fatal_error = error.HTTP2HeaderListTooLarge;
                    return;
                }
                if (stream.remoteClosed()) {
                    stream.rst(.PROTOCOL_ERROR);
                    stream.fatal_error = stream.fatal_error ?? error.HTTP2ProtocolError;
                    return;
                }
                stream.header_block.clearRetainingCapacity();
                bun.handleOom(stream.header_block.appendSlice(fragment));
                stream.headers_end_stream = (header.flags & @intFromEnum(wire.HeadersFrameFlags.END_STREAM)) != 0;
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.END_HEADERS)) != 0) {
                    if (stream.headers_end_stream) {
                        stream.recvEndStream();
                    }
                    decodeHeaderBlock(session, stream);
                } else {
                    session.expecting_continuation = stream.id;
                }
            } else {
                if (stream_id == 0 || isIdleStream(session, stream_id)) {
                    session.fatal_error = error.HTTP2ProtocolError;
                    return;
                }
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.PADDED)) != 0) {
                    if (stripped := stripPadding(fragment)) {
                        fragment = stripped;
                    } else {
                        session.fatal_error = error.HTTP2ProtocolError;
                        return;
                    }
                }
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.PRIORITY)) != 0) {
                    if (fragment.len < wire.StreamPriority.byteSize) {
                        session.fatal_error = error.HTTP2FrameSizeError;
                        return;
                    }
                    fragment = fragment[wire.StreamPriority.byteSize..];
                }
                if (fragment.len > local_max_header_list_size) {
                    session.fatal_error = error.HTTP2HeaderListTooLarge;
                    return;
                }
                session.liveness_ping_used = false;
                session.orphan_header_block.clearRetainingCapacity();
                bun.handleOom(session.orphan_header_block.appendSlice(fragment));
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.END_HEADERS)) != 0) {
                    decodeDiscardOrphan(session);
                } else {
                    session.expecting_continuation = stream_id;
                }
            }
        },
        .HTTP_FRAME_CONTINUATION => {
            if (session.expecting_continuation == 0 || header.streamIdentifier != session.expecting_continuation) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            session.continuation_count += 1;
            if (session.continuation_count > local_max_continuations) {
                session.fatal_error = error.HTTP2EnhanceYourCalm;
                return;
            }
            if (stream := session.streams.get(session.expecting_continuation)) {
                if (stream.header_block.items.len + payload.len > local_max_header_list_size) {
                    session.fatal_error = error.HTTP2HeaderListTooLarge;
                    return;
                }
                bun.handleOom(stream.header_block.appendSlice(payload));
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.END_HEADERS)) != 0) {
                    session.expecting_continuation = 0;
                    if (stream.headers_end_stream) {
                        stream.recvEndStream();
                    }
                    decodeHeaderBlock(session, stream);
                }
            } else {
                if (session.orphan_header_block.items.len + payload.len > local_max_header_list_size) {
                    session.fatal_error = error.HTTP2HeaderListTooLarge;
                    return;
                }
                bun.handleOom(session.orphan_header_block.appendSlice(payload));
                if ((header.flags & @intFromEnum(wire.HeadersFrameFlags.END_HEADERS)) != 0) {
                    session.expecting_continuation = 0;
                    decodeDiscardOrphan(session);
                }
            }
        },
        .HTTP_FRAME_DATA => {
            session.conn_unacked_bytes += header.length;
            const stream_id: u31 = @intCast(header.streamIdentifier);
            if (stream_id == 0 || isIdleStream(session, stream_id)) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            session.liveness_ping_used = false;
            let fragment = payload;
            if ((header.flags & @intFromEnum(wire.DataFrameFlags.PADDED)) != 0) {
                if (stripped := stripPadding(fragment)) {
                    fragment = stripped;
                } else {
                    session.fatal_error = error.HTTP2ProtocolError;
                    return;
                }
            }
            if (stream := session.streams.get(stream_id)) {
                session.stream_progressed = true;
                if (stream.status_code == 0) {
                    stream.rst(.PROTOCOL_ERROR);
                    stream.fatal_error = error.HTTP2ProtocolError;
                    return;
                }
                if (stream.remoteClosed()) {
                    stream.rst(.PROTOCOL_ERROR);
                    stream.fatal_error = stream.fatal_error ?? error.HTTP2ProtocolError;
                    return;
                }
                stream.unacked_bytes += header.length;
                if (stream.unacked_bytes > bun.http.H2.local_initial_window_size) {
                    stream.rst(.FLOW_CONTROL_ERROR);
                    stream.fatal_error = error.HTTP2FlowControlError;
                    return;
                }
                if (session.conn_unacked_bytes > bun.http.H2.local_initial_window_size) {
                    session.fatal_error = error.HTTP2FlowControlError;
                    return;
                }
                if ((header.flags & @intFromEnum(wire.DataFrameFlags.END_STREAM)) != 0) {
                    stream.recvEndStream();
                }
                stream.data_bytes_received += fragment.len;
                if (fragment.len > 0) {
                    bun.handleOom(stream.body_buffer.appendSlice(fragment));
                }
            } else {
                return;
            }
        },
        .HTTP_FRAME_RST_STREAM => {
            if (header.length != 4) {
                session.fatal_error = error.HTTP2FrameSizeError;
                return;
            }
            const stream_id: u31 = @intCast(header.streamIdentifier);
            if (stream_id == 0 || isIdleStream(session, stream_id)) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            if (stream := session.streams.get(stream_id)) {
                if (stream.state == .closed || stream.rst_done) return;
                const had_response = stream.remoteClosed();
                stream.rst_done = true;
                stream.state = .closed;
                const code: u32 = wire.u32FromBytes(payload[0..4]);
                stream.http1_required = code == @intFromEnum(wire.ErrorCode.HTTP_1_1_REQUIRED);
                if (code == @intFromEnum(wire.ErrorCode.NO_ERROR)) {
                    if (had_response) {
                        stream.fatal_error = null;
                    } else {
                        stream.fatal_error = error.HTTP2StreamReset;
                    }
                } else if (code == @intFromEnum(wire.ErrorCode.REFUSED_STREAM)) {
                    stream.fatal_error = error.HTTP2RefusedStream;
                } else {
                    stream.fatal_error = error.HTTP2StreamReset;
                }
            }
        },
        .HTTP_FRAME_GOAWAY => {
            if (header.streamIdentifier != 0) {
                session.fatal_error = error.HTTP2ProtocolError;
                return;
            }
            if (header.length < 8) {
                session.fatal_error = error.HTTP2FrameSizeError;
                return;
            }
            session.goaway_received = true;
            session.goaway_last_stream_id = wire.UInt31WithReserved.fromBytes(payload[0..4]).uint31;
            const code: u32 = wire.u32FromBytes(payload[4..8]);
            const graceful = code == @intFromEnum(wire.ErrorCode.NO_ERROR);
            const http1_required = code == @intFromEnum(wire.ErrorCode.HTTP_1_1_REQUIRED);
            let it = session.streams.iterator();
            while (e := it.next()) {
                let s = e.value_ptr.*;
                if (s.id > session.goaway_last_stream_id) {
                    s.http1_required = s.http1_required || http1_required;
                    if (graceful) {
                        s.fatal_error = error.HTTP2RefusedStream;
                    } else {
                        s.fatal_error = error.HTTP2GoAway;
                    }
                } else if (!graceful && !s.remoteClosed()) {
                    let is_idempotent = false;
                    if (c := s.client) {
                        is_idempotent = c.custom_method.len == 0 && c.method.isIdempotent();
                    }
                    s.http1_required = s.http1_required || (http1_required && is_idempotent);
                    s.fatal_error = error.HTTP2GoAway;
                }
            }
        },
        .HTTP_FRAME_PUSH_PROMISE => {
            session.fatal_error = error.HTTP2ProtocolError;
        },
        else => {}
    }
}

pub fn decodeDiscardOrphan(session: *ClientSession) {
    const _orphan_guard = ClearRetainingCapacityGuard<@TypeOf(session.orphan_header_block)>{
        ptr: unsafe { &session.orphan_header_block },
    };
    * = &_orphan_guard;
    let offset: usize = 0;
    while (offset < session.orphan_header_block.items.len) {
        const result = session.hpack.decode(session.orphan_header_block.items[offset..]) catch {
            session.fatal_error = error.HTTP2CompressionError;
            return;
        };
        offset += result.next;
    }
}

pub fn decodeHeaderBlock(session: *ClientSession, stream: *Stream) {
    const _header_guard = ClearRetainingCapacityGuard<@TypeOf(stream.header_block)>{
        ptr: unsafe { &stream.header_block },
    };
    * = &_header_guard;

    let status: u32 = 0;
    let bounds = std.array_list.Managed([3]u32).init(bun.default_allocator);
    const _bounds_guard = DeinitGuard<std.array_list.Managed([3]u32)>{
        ptr: unsafe { &bounds },
    };
    * = &_bounds_guard;
    const start_len = stream.decoded_bytes.items.len;
    let seen_regular = false;
    let seen_status = false;
    let malformed = false;

    let offset: usize = 0;
    while (offset < stream.header_block.items.len) {
        const result = session.hpack.decode(stream.header_block.items[offset..]) catch {
            session.fatal_error = error.HTTP2CompressionError;
            return;
        };
        offset += result.next;
        if (result.name.len > 0 && result.name[0] == ':') {
            if (stream.status_code != 0 || seen_regular || seen_status || !strings.eqlComptime(result.name, ":status")) {
                malformed = true;
                continue;
            }
            seen_status = true;
            if (result.value.len == 3) {
                status = std.fmt.parseInt(u32, result.value, 10) catch 0;
            } else {
                status = 0;
            }
            if (status < 100 || status > 999) {
                malformed = true;
            }
            continue;
        }
        seen_regular = true;
        if (stream.status_code != 0 || malformed) {
            continue;
        }
        if (isMalformedResponseField(result.name) || isMalformedResponseValue(result.value)) {
            malformed = true;
            continue;
        }
        if (stream.decoded_bytes.items.len + result.name.len + result.value.len > local_max_header_list_size) {
            session.fatal_error = error.HTTP2HeaderListTooLarge;
            return;
        }
        const name_start: u32 = @intCast(stream.decoded_bytes.items.len);
        bun.handleOom(stream.decoded_bytes.appendSlice(result.name));
        const value_start: u32 = @intCast(stream.decoded_bytes.items.len);
        bun.handleOom(stream.decoded_bytes.appendSlice(result.value));
        bun.handleOom(bounds.append([name_start, value_start, @intCast(stream.decoded_bytes.items.len)]));
    }

    if (malformed) {
        stream.decoded_bytes.items.len = start_len;
        stream.rst(.PROTOCOL_ERROR);
        stream.fatal_error = error.HTTP2ProtocolError;
        return;
    }

    if (stream.status_code != 0) {
        if (!stream.headers_end_stream) {
            stream.fatal_error = error.HTTP2ProtocolError;
        }
        return;
    }

    if (status == 0) {
        stream.decoded_bytes.items.len = start_len;
        stream.fatal_error = error.HTTP2ProtocolError;
        return;
    }
    if (status >= 100 && status < 200) {
        stream.decoded_bytes.items.len = start_len;
        if (status == 101) {
            stream.rst(.PROTOCOL_ERROR);
            stream.fatal_error = error.HTTP2ProtocolError;
            return;
        }
        if (status == 100) {
            stream.awaiting_continue = false;
        }
        if (stream.remoteClosed()) {
            stream.fatal_error = error.HTTP2ProtocolError;
        }
        return;
    }

    stream.status_code = status;
    stream.headers_ready = true;
    if (stream.awaiting_continue) {
        stream.awaiting_continue = false;
        session.writeFrame(.HTTP_FRAME_DATA, @intFromEnum(wire.DataFrameFlags.END_STREAM), stream.id, "");
        stream.sentEndStream();
    }
    const bytes = stream.decoded_bytes.items;
    bun.handleOom(stream.decoded_headers.ensureTotalCapacityPrecise(bounds.items.len));
    for (b of bounds.items) {
        const trimmed_val = bun.strings.trim(bytes[b[1]..b[2]], " \t");
        stream.decoded_headers.appendAssumeCapacity({ name: bytes[b[0]..b[1]], value: trimmed_val });
    }
}

pub fn stripPadding(payload: string): string? {
    if (payload.len < 1) {
        return null;
    }
    const pad: usize = payload[0];
    if (pad >= payload.len) {
        return null;
    }
    return payload[1..(payload.len - pad)];
}

pub fn isMalformedResponseField(name: string): bool {
    if (name.len == 0) {
        return true;
    }
    for (c of name) {
        switch (c) {
            'a'..='z', '0'..='9', '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => {},
            * => return true,
        }
    }
    return strings.eqlComptime(name, "connection") ||
        strings.eqlComptime(name, "keep-alive") ||
        strings.eqlComptime(name, "proxy-connection") ||
        strings.eqlComptime(name, "te") ||
        strings.eqlComptime(name, "transfer-encoding") ||
        strings.eqlComptime(name, "upgrade");
}

pub fn isMalformedResponseValue(value: string): bool {
    for (c of value) {
        if (c == 0 || c == '\r' || c == '\n') {
            return true;
        }
    }
    return false;
}

pub fn errorCodeFor(err: anyerror): wire.ErrorCode {
    if (err == error.HTTP2ProtocolError) {
        return .PROTOCOL_ERROR;
    }
    if (err == error.HTTP2FrameSizeError) {
        return .FRAME_SIZE_ERROR;
    }
    if (err == error.HTTP2FlowControlError) {
        return .FLOW_CONTROL_ERROR;
    }
    if (err == error.HTTP2CompressionError) {
        return .COMPRESSION_ERROR;
    }
    if (err == error.HTTP2HeaderListTooLarge || err == error.HTTP2EnhanceYourCalm) {
        return .ENHANCE_YOUR_CALM;
    }
    return .INTERNAL_ERROR;
}
