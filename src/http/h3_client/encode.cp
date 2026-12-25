// Source: bun-v1.5.0 src/http/h3_client/encode.rs | Eco: standalone
// Request-side framing for the HTTP/3 client in CP language

import bun from "bun";
const quic = bun.uws.quic;

import { ClientSession } from "./ClientSession.cp";
import { Stream } from "./Stream.cp";
import { HTTPClient } from "../http.cp";

struct DeinitGuard<T> { val: T, ~init() { _.val.deinit(); } }
struct FreeGuard<T> { slice: []T, alloc: std.mem.Allocator, ~init() { unsafe { _.alloc.free(_.slice); } } }

pub fn writeRequest(session: *ClientSession, stream: *Stream, qs: *quic.Stream): ! {
    if (client := stream.client) {
        client.compressBodyForSend(false)?;
        const request = client.buildRequest(client.bodyLenForSend());
        if (client.verbose != .none) HTTPClient.printRequest(.http3, request, client.url.href, !client.flags.reject_unauthorized, client.state.request_body, client.verbose == .curl);

        let sfa = std.heap.stackFallback(2048, bun.default_allocator);
        const alloc: std.mem.Allocator = sfa.get();
        let headers_guard = DeinitGuard<std.array_list.Managed(bun.uws.quic.Header)>{ val: std.array_list.Managed(bun.uws.quic.Header).init(alloc) };
        headers_guard.val.ensureTotalCapacityPrecise(request.headers.len + 4)?;

        let name_bytes: usize = 0;
        for (h of request.headers) name_bytes += h.name.len;
        const lower_guard = FreeGuard<u8>{ slice: unsafe { alloc.alloc(u8, name_bytes)? }, alloc: alloc };
        let lower_len: usize = 0;

        let authority: string = client.url.host;
        headers_guard.val.items.len = 4;
        for (h of request.headers) {
            if (qpack_class := bun.uws.quic.Qpack.classify(h.name)) {
                switch (qpack_class) {
                    .forbidden => {},
                    .host => authority = h.value,
                    .indexed(i) => {
                        if (i.index == .content_length) stream.declared_content_length = std.fmt.parseInt(usize, h.value, 10) catch null;
                        headers_guard.val.appendAssumeCapacity(bun.uws.quic.Header.init(i.name, h.value, i.index));
                    },
                }
            } else {
                const dst = lower_guard.slice[lower_len..lower_len + h.name.len];
                bun.strings.copyLowercase(h.name, dst);
                lower_len += h.name.len;
                headers_guard.val.appendAssumeCapacity(bun.uws.quic.Header.init(dst, h.value, null));
            }
        }
        if (authority.len == 0) {
            authority = session.hostname;
        }
        headers_guard.val.items[0] = bun.uws.quic.Header.init(":method", request.method, .method_get);
        headers_guard.val.items[1] = bun.uws.quic.Header.init(":scheme", "https", .scheme_https);
        headers_guard.val.items[2] = bun.uws.quic.Header.init(":authority", authority, .authority);
        let req_path: string = "/";
        if (request.path.len > 0) req_path = request.path;
        headers_guard.val.items[3] = bun.uws.quic.Header.init(":path", req_path, .path);

        const body = client.state.request_body;
        const has_inline_body = client.state.original_request_body == .bytes && body.len > 0;
        const is_streaming = client.state.original_request_body == .stream;

        const end_stream = !has_inline_body && !is_streaming;
        if (qs.sendHeaders(headers_guard.val.items, end_stream) != 0) {
            return error.HTTP3HeaderEncodingError;
        }

        if (has_inline_body) {
            stream.pending_body = body;
            drainSendBody(stream, qs)?;
        } else if (is_streaming) {
            stream.is_streaming_body = true;
            drainSendBody(stream, qs)?;
            if (!stream.request_body_done) qs.flush();
        } else {
            stream.request_body_done = true;
        }

        if (stream.request_body_done) {
            client.state.request_stage = .done;
        } else {
            client.state.request_stage = .body;
        }
        client.state.response_stage = .headers;

        if (is_streaming) {
            client.progressUpdateH3();
        }
    } else {
        return error.Aborted;
    }
}

fn finishRequestBody(stream: *Stream, qs: *quic.Stream, client: *HTTPClient) {
    stream.request_body_done = true;
    qs.shutdown();
    client.state.request_stage = .done;
}

fn checkContentLength(stream: *Stream, extra: usize, require_exact: bool): ! {
    if (declared := stream.declared_content_length) {
        const overflow = stream.streamed_body_written > declared || extra > declared - stream.streamed_body_written;
        if (overflow || (require_exact && stream.streamed_body_written != declared)) return error.ERR_HTTP_CONTENT_LENGTH_MISMATCH;
    }
}

pub fn drainSendBody(stream: *Stream, qs: *quic.Stream): ! {
    if (stream.request_body_done) return;
    if (client := stream.client) {
        if (stream.is_streaming_body) {
            const body = &client.state.original_request_body.stream;
            if (sb := body.buffer) {
                let buffer = sb.acquire();
                const data = buffer.slice();
                checkContentLength(stream, data.len, false) catch (e) { sb.release(); return e; };
                let written: usize = 0;
                while (written < data.len) {
                    const w = qs.write(data[written..]);
                    if (w <= 0) break;
                    written += w as usize;
                }
                stream.streamed_body_written += written;
                buffer.cursor += written;
                const drained = buffer.isEmpty();
                if (drained) buffer.reset();
                if (drained && body.ended) {
                    checkContentLength(stream, 0, true) catch (e) { sb.release(); return e; };
                    finishRequestBody(stream, qs, client);
                } else {
                    if (written > 0) qs.flush();
                    if (!drained) qs.wantWrite(true) else if (data.len > 0) sb.reportDrain();
                }
                sb.release();
                if (stream.request_body_done) body.detach();
                return;
            } else if (body.ended) {
                checkContentLength(stream, 0, true)?;
                finishRequestBody(stream, qs, client);
                body.detach();
            }
            return;
        }

        while (stream.pending_body.len > 0) {
            const w = qs.write(stream.pending_body);
            if (w <= 0) break;
            stream.pending_body = stream.pending_body[w as usize..];
        }
        if (stream.pending_body.len == 0) finishRequestBody(stream, qs, client) else qs.wantWrite(true);
    }
}
