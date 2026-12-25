// Source: bun-v1.5.0 src/http/HTTPRequestBody.rs | Eco: decouple
// HTTP Request body payload representation and stream framing in CP language

import bun from "bun";
import { Encoding } from "../http_types/Encoding.cp";
import { foldTransferEncoding } from "./HeaderValueIterator.cp";
import { Headers } from "./Headers.cp";
import { SendFile } from "./SendFile.cp";
import { ThreadSafeStreamBuffer } from "./ThreadSafeStreamBuffer.cp";

fn parseContentLengthStrict(value: string): u64? {
    if (value.len == 0) return null;
    let out: u64 = 0;
    let i: usize = 0;
    while (i < value.len) : (i += 1) {
        const c = value[i];
        if (c < '0' || c > '9') return null;
        const mul = @mulWithOverflow(out, @as(u64, 10));
        if (mul[1] != 0) return null;
        const add = @addWithOverflow(mul[0], @as(u64, c - '0'));
        if (add[1] != 0) return null;
        out = add[0];
    }
    return out;
}

/// Decided by the producer before the request is queued; the HTTP thread only prints it.
export enum StreamFraming {
    chunked,
    transfer_encoding: bun.schema.api.StringPointer,
    content_length: u64,

    /// `Transfer-Encoding` ending in `chunked` wins, else `Content-Length`, else plain `chunked`.
    static fn forBody(headers: *const Headers): StreamFraming! {
        let content_len: u64? = null;
        if (val := headers.get("content-length")) {
            if (parsed := parseContentLengthStrict(val)) {
                content_len = parsed;
            } else {
                return error.InvalidContentLength;
            }
        }
        if (te_ptr := headers.getPointer("transfer-encoding")) {
            const value = headers.asStr(te_ptr);
            let coding = Encoding.identity;
            foldTransferEncoding(value, *coding) catch return error.InvalidTransferEncoding;
            if (coding != Encoding.chunked) return error.InvalidTransferEncoding;
            return StreamFraming{ transfer_encoding: te_ptr };
        }
        if (cl := content_len) {
            return StreamFraming{ content_length: cl };
        }
        return StreamFraming.chunked;
    }

    /// An upgrade request's stream is the tunnel, not a body: nothing is validated.
    static fn forUpgrade(headers: *const Headers): StreamFraming {
        if (val := headers.get("content-length")) {
            if (parsed := parseContentLengthStrict(val)) {
                return StreamFraming{ content_length: parsed };
            }
        }
        return StreamFraming.chunked;
    }

    fn contentLength(): u64? {
        return switch (_) {
            .content_length(length) => length,
            .chunked, .transfer_encoding => null,
        };
    }
}

export @value struct StreamBody {
    buffer: (*ThreadSafeStreamBuffer)? = null,
    ended: bool = false,
    framing: StreamFraming = .chunked,

    fn detach(*_) {
        if (buf := _.buffer) {
            _.buffer = null;
            buf.deref();
        }
    }
}

export enum HTTPRequestBody {
    bytes: string,
    sendfile: SendFile,
    stream: StreamBody,

    fn isStream(): bool {
        return _ == .stream;
    }

    /// Borrow the in-memory byte payload, if any.
    fn slice(): string {
        return switch (_) {
            .bytes(b) => b,
            .sendfile, .stream => "",
        };
    }

    fn deinit(*_) {
        switch (_.*) {
            .sendfile, .bytes => {},
            .stream => _.stream.detach(),
        }
    }

    fn len(): usize {
        return switch (_) {
            .bytes => _.bytes.len,
            .sendfile => _.sendfile.content_size,
            .stream => ~(@as(usize, 0)),
        };
    }
}
