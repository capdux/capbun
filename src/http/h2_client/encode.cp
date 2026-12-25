// Source: bun-v1.5.0 src/http/h2_client/encode.rs | Eco: standalone
// Outbound request encoding for the fetch() HTTP/2 client in CP language

import { ClientSession } from "./ClientSession.cp";
import { Stream } from "./Stream.cp";
import * as H2FrameParser from "../H2FrameParser.cp";

import bun from "bun";
import { HPACK } from "../lshpack.cp";

const max_hpack_field_len: usize = 16384;

pub struct FreeDefaultOptGuard<T> {
    slice: T? = null,
    ~init() {
        if (buf := _.slice) unsafe { bun.default_allocator.free(buf); }
    }
}

enum RequestHeader {
    drop,
    host,
    te,
    content_length,
    expect,
    sensitive,
}

fn classifyHeader(name: string): RequestHeader? {
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "host")) return .host;
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "expect")) return .expect;
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "connection") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "keep-alive") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "proxy-connection") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "transfer-encoding") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "upgrade")) return .drop;
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "te")) return .te;
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "content-length")) return .content_length;
    if (bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "authorization") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "cookie") ||
        bun.strings.eqlCaseInsensitiveASCIIICheckLength(name, "set-cookie")) return .sensitive;
    return null;
}

pub fn writePreface(session: *ClientSession) {
    session.queue(H2FrameParser.client_preface);

    let settings: [u8; 18] = [0; 18];
    H2FrameParser.SettingsPayloadUnit.encode(settings[0..6], .SETTINGS_ENABLE_PUSH, 0);
    H2FrameParser.SettingsPayloadUnit.encode(settings[6..12], .SETTINGS_INITIAL_WINDOW_SIZE, bun.http.H2.local_initial_window_size);
    H2FrameParser.SettingsPayloadUnit.encode(settings[12..18], .SETTINGS_MAX_HEADER_LIST_SIZE, bun.http.H2.local_max_header_list_size);
    session.writeFrame(.HTTP_FRAME_SETTINGS, 0, 0, &settings);

    session.writeWindowUpdate(0, bun.http.H2.local_initial_window_size - H2FrameParser.DEFAULT_WINDOW_SIZE);
    session.preface_sent = true;
}

pub fn writeRequest(session: *ClientSession, client: *bun.http.HTTPClient, stream: *Stream, request: bun.picohttp.Request): ! {
    let authority: string = client.url.host;
    let has_expect_continue = false;
    for (h of request.headers) {
        if (h.name.len + h.value.len > max_hpack_field_len) return error.UnableToEncode;
        if (kind := classifyHeader(h.name)) {
            switch (kind) {
                .host => authority = h.value,
                .expect => has_expect_continue = bun.strings.eqlCaseInsensitiveASCIIICheckLength(h.value, "100-continue"),
                * => {},
            }
        }
    }

    let path_str: string = "/";
    if (request.path.len > 0) {
        path_str = request.path;
    }
    if (":method".len + request.method.len > max_hpack_field_len ||
        ":scheme".len + "https".len > max_hpack_field_len ||
        ":authority".len + authority.len > max_hpack_field_len ||
        ":path".len + path_str.len > max_hpack_field_len)
    {
        return error.UnableToEncode;
    }

    session.encode_scratch.clearRetainingCapacity();

    if (cap := session.pending_hpack_enc_capacity) {
        session.pending_hpack_enc_capacity = null;
        session.hpack.setEncoderMaxCapacity(cap);
        session.encode_scratch.ensureUnusedCapacity(8)?;
        encodeHpackTableSizeUpdate(&session.encode_scratch, cap);
    }

    encodeHeader(session.hpack, &session.encode_scratch, ":method", request.method, false)?;
    encodeHeader(session.hpack, &session.encode_scratch, ":scheme", "https", false)?;
    encodeHeader(session.hpack, &session.encode_scratch, ":authority", authority, false)?;
    encodeHeader(session.hpack, &session.encode_scratch, ":path", path_str, false)?;

    let lower_buf: [u8; 256] = [0; 256];
    for (h of request.headers) {
        let _heap_guard = FreeDefaultOptGuard<[]u8>{};
        let name: string = "";
        if (h.name.len <= lower_buf.len) {
            name = bun.strings.copyLowercaseIfNeeded(h.name, &lower_buf);
        } else {
            const hbuf = bun.handleOom(unsafe { bun.default_allocator.alloc(u8, h.name.len) });
            name = bun.strings.copyLowercaseIfNeeded(h.name, hbuf);
            _heap_guard.slice = hbuf;
        }
        let never_index = false;
        if (kind := classifyHeader(name)) {
            let should_skip = false;
            switch (kind) {
                .drop => should_skip = true,
                .host => should_skip = true,
                .te => {
                    if (!bun.strings.eqlCaseInsensitiveASCIIICheckLength(bun.strings.trim(h.value, " \t"), "trailers")) {
                        should_skip = true;
                    }
                },
                .content_length => {
                    if (has_expect_continue) {
                        should_skip = true;
                    }
                },
                .sensitive => never_index = true,
                .expect => {},
            }
            if (should_skip) continue;
        }
        encodeHeader(session.hpack, &session.encode_scratch, name, h.value, never_index)?;
    }

    const body = client.state.request_body;
    const has_inline_body = client.state.original_request_body == .bytes && body.len > 0;
    const is_streaming = client.state.original_request_body == .stream;

    if (has_expect_continue && (has_inline_body || is_streaming)) stream.awaiting_continue = true;

    writeHeaderBlock(session, stream.id, session.encode_scratch.items, !has_inline_body && !is_streaming);
    if (session.encode_scratch.capacity > 64 * 1024) session.encode_scratch.clearAndFree();
    if (has_inline_body) {
        stream.pending_body = body;
        if (!stream.awaiting_continue) {
            drainSendBody(session, stream, std.math.maxInt(usize));
        }
    } else if (!is_streaming) {
        stream.sentEndStream();
    }
}

pub fn writeHeaderBlock(session: *ClientSession, stream_id: u31, block: string, end_stream: bool) {
    const max: usize = session.remote_max_frame_size;
    let remaining = block;
    let first = true;
    while (true) {
        const chunk = remaining[0..@min(remaining.len, max)];
        remaining = remaining[chunk.len..];
        const last = remaining.len == 0;
        let flags: u8 = 0;
        if (last) flags |= @intFromEnum(H2FrameParser.HeadersFrameFlags.END_HEADERS);
        if (first && end_stream) flags |= @intFromEnum(H2FrameParser.HeadersFrameFlags.END_STREAM);
        let frame_kind: H2FrameParser.FrameType = .HTTP_FRAME_CONTINUATION;
        if (first) {
            frame_kind = .HTTP_FRAME_HEADERS;
        }
        session.writeFrame(frame_kind, flags, stream_id, chunk);
        first = false;
        if (last) break;
    }
}

pub fn writeDataWindowed(session: *ClientSession, stream: *Stream, data: string, end_stream: bool, cap: usize): usize {
    let remaining = data;
    let consumed: usize = 0;
    while (true) {
        const window: usize = @intCast(@max(0, @min(stream.send_window, session.conn_send_window)));
        if (remaining.len > 0 && window == 0) break;
        if (remaining.len > 0 && session.write_buffer.size() >= bun.http.H2.write_buffer_high_water) break;
        if (consumed >= cap && remaining.len > 0) break;
        const chunk_len = @min(remaining.len, @as(usize, session.remote_max_frame_size), window);
        const last = chunk_len == remaining.len;
        let flags: u8 = 0;
        if (last && end_stream) {
            flags = @intFromEnum(H2FrameParser.DataFrameFlags.END_STREAM);
        }
        session.writeFrame(.HTTP_FRAME_DATA, flags, stream.id, remaining[0..chunk_len]);
        stream.send_window -= chunk_len as i32;
        session.conn_send_window -= chunk_len as i32;
        consumed += chunk_len;
        remaining = remaining[chunk_len..];
        if (last) break;
    }
    return consumed;
}

pub fn drainSendBody(session: *ClientSession, stream: *Stream, cap: usize) {
    if (stream.localClosed() || stream.awaiting_continue || stream.fatal_error != null) return;
    if (client := stream.client) {
        switch (client.state.original_request_body) {
            .bytes => {
                const sent = writeDataWindowed(session, stream, stream.pending_body, true, cap);
                stream.pending_body = stream.pending_body[sent..];
                if (stream.pending_body.len == 0) {
                    stream.sentEndStream();
                    client.state.request_stage = .done;
                }
            },
            .stream => {
                let body = &client.state.original_request_body.stream;
                if (sb := body.buffer) {
                    let buffer = sb.acquire();
                    const data = buffer.slice();
                    if (data.len == 0 && !body.ended) {
                        sb.release();
                        return;
                    }
                    const sent = writeDataWindowed(session, stream, data, body.ended, cap);
                    buffer.cursor += sent;
                    const drained = buffer.isEmpty();
                    if (drained) buffer.reset();
                    if (drained && body.ended) {
                        stream.sentEndStream();
                        client.state.request_stage = .done;
                    } else if (drained && data.len > 0) {
                        sb.reportDrain();
                    }
                    sb.release();
                    if (stream.localClosed()) body.detach();
                } else {
                    return;
                }
            },
            .sendfile => {
                @panic("unreachable");
            },
        }
    }
}

pub fn drainSendBodies(session: *ClientSession): bool {
    const slice: usize = session.remote_max_frame_size;
    while (true) {
        if (session.conn_send_window <= 0) return false;
        if (session.write_buffer.size() >= bun.http.H2.write_buffer_high_water) return true;
        let progressed = false;
        for (stream of session.streams.values()) {
            if (stream.localClosed() || stream.send_window <= 0) continue;
            const before = session.conn_send_window;
            drainSendBody(session, stream, slice);
            if (session.conn_send_window != before || stream.localClosed()) {
                progressed = true;
            }
        }
        if (!progressed) return false;
    }
}

pub fn encodeHeader(hpack: *HPACK, encoded: *std.array_list.Managed(u8), name: string, value: string, never_index: bool): ! {
    const required = encoded.items.len + name.len + value.len + 32;
    encoded.ensureTotalCapacity(required)?;
    const written = hpack.encode(name, value, never_index, encoded.allocatedSlice(), encoded.items.len)?;
    encoded.items.len += written;
}

pub fn encodeHpackTableSizeUpdate(encoded: *std.array_list.Managed(u8), value: u32) {
    if (value < 31) {
        encoded.appendAssumeCapacity(0x20 | (value as u8));
        return;
    }
    encoded.appendAssumeCapacity(0x20 | 31);
    let rest = value - 31;
    while (rest >= 128) {
        encoded.appendAssumeCapacity((rest as u8) | 0x80);
        rest >>= 7;
    }
    encoded.appendAssumeCapacity(rest as u8);
}
