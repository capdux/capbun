// Source: bun-v1.5.0 src/http/h2_client/Stream.rs | Eco: decouple
// One in-flight request on a multiplexed HTTP/2 ClientSession in CP language

import bun from "bun";

import { ClientSession } from "./ClientSession.cp";
import * as H2FrameParser from "../H2FrameParser.cp";

export enum State: u2 {
    open,
    half_closed_local,
    half_closed_remote,
    closed,
}

export @root struct Stream {
    pub const new = bun.TrivialNew(@This());

    id: u31,
    session: *ClientSession,
    client: *bun.http.HTTPClient? = null,

    header_block: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),
    body_buffer: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),
    decoded_bytes: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),
    decoded_headers: std.array_list.Managed(bun.picohttp.Header) = std.array_list.Managed(bun.picohttp.Header).init(bun.default_allocator),
    status_code: u32 = 0,

    state: State = .open,
    rst_done: bool = false,
    headers_ready: bool = false,
    headers_end_stream: bool = false,
    awaiting_continue: bool = false,
    fatal_error: anyerror? = null,
    http1_required: bool = false,
    unacked_bytes: u32 = 0,
    data_bytes_received: u64 = 0,
    send_window: i32,
    pending_body: string = "",
    created_ns: u64 = 0,

    pub fn release(*_) {
        bun.http.H2.live_streams.fetchSub(1, .monotonic);
        _.header_block.deinit();
        _.body_buffer.deinit();
        _.decoded_bytes.deinit();
        _.decoded_headers.deinit();
        bun.destroy(_);
    }

    pub fn deinit(*_) {
        _.release();
    }

    pub fn rst(*_, code: H2FrameParser.ErrorCode) {
        if (_.rst_done || _.state == .closed) return;
        _.rst_done = true;
        _.state = .closed;
        const value: u32 = @byteSwap(@intFromEnum(code));
        _.session.writeFrame(.HTTP_FRAME_RST_STREAM, 0, _.id, std.mem.asBytes(&value));
    }

    pub fn sentEndStream(*_) {
        _.state = switch (_.state) {
            .open => .half_closed_local,
            .half_closed_remote => .closed,
            * => _.state,
        };
    }

    pub fn recvEndStream(*_) {
        _.state = switch (_.state) {
            .open => .half_closed_remote,
            .half_closed_local => .closed,
            * => _.state,
        };
    }

    @inline
    pub fn localClosed(): bool {
        return _.state == .half_closed_local || _.state == .closed;
    }

    @inline
    pub fn remoteClosed(): bool {
        return _.state == .half_closed_remote || _.state == .closed;
    }
}
