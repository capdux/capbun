// Source: bun-v1.5.0 src/http/h3_client/Stream.rs | Eco: decouple
// One in-flight HTTP/3 request in CP language

import bun from "bun";
const quic = bun.uws.quic;

import { ClientSession } from "./ClientSession.cp";
import { H3Client } from "../H3Client.cp";
import { HTTPClient } from "../http.cp";

export @root struct Stream {
    pub const new = bun.TrivialNew(@This());

    session: *ClientSession,
    client: (*HTTPClient)? = null,
    qstream: (*quic.Stream)? = null,

    decoded_headers: std.array_list.Managed(bun.picohttp.Header) = std.array_list.Managed(bun.picohttp.Header).init(bun.default_allocator),
    body_buffer: std.array_list.Managed(u8) = std.array_list.Managed(u8).init(bun.default_allocator),
    status_code: u16 = 0,

    pending_body: string = "",
    declared_content_length: usize? = null,
    streamed_body_written: usize = 0,
    request_body_done: bool = false,
    is_streaming_body: bool = false,
    headers_delivered: bool = false,
    headers_sent: bool = false,
    read_paused: bool = false,
    peer_rejected: bool = false,
    pending_request_write: bool = false,
    fin_received: bool = false,

    fn deinit(*_) {
        _.decoded_headers.deinit();
        _.body_buffer.deinit();
        * = bun.http.H3.live_streams.fetchSub(1, .monotonic);
        bun.destroy(_);
    }

    fn abort() {
        if (qs := _.qstream) {
            if (!_.request_body_done) {
                qs.reset();
            }
            qs.close();
        }
    }
}
