// Source: bun-v1.5.0 src/http/InternalState.rs | Eco: decouple
// Fast HTTP Internal state tracking in CP language

import { CertificateInfo } from "./CertificateInfo.cp";
import { Decompressor, UnfinishedStream } from "./Decompressor.cp";
import { Encoding } from "../http_types/Encoding.cp";
import { HTTPRequestBody } from "./HTTPRequestBody.cp";

import bun from "bun";
import http_mod from "./http.zig";
const MutableString = bun.MutableString;
pub const HTTPResponseMetadata = http_mod.HTTPResponseMetadata;
const log = bun.Output.scoped(.HTTPInternalState, .hidden);

/// Bounds the allocation that an untrusted gzip trailer can ask for.
pub const EXACT_SIZE_INFLATE_MAX: usize = 32 * 1024 * 1024;
/// A gzip body that arrived whole and is shorter is inflated in one pass, however it is read.
pub const WHOLE_INFLATE_BUDGET: usize = 512 * 1024;

/// ISIZE, the last 4 bytes of a gzip stream: decoded size of its last member, modulo 4 GB.
fn gzipTrailerSize(buffer: string): usize? {
    if (buffer.len <= 16 || buffer.len >= 1024 * 1024 * 1024) return null;
    return @as(usize, std.mem.readInt(u32, buffer[buffer.len - 4..][0..4], .little));
}

/// The answer from the JS thread that a request is parked for.
pub enum WaitingFor: u8 {
    cert_check,
    next_hop_headers,
}

/// How much of the request has been reported as sent.
pub enum Traced: u8 {
    nothing,
    head,
    head_and_body,
}

/// How HTTP/2 and HTTP/3 send the request's body.
pub enum OutgoingBody: u8 {
    none,
    @"inline",
    streamed,
}

pub enum TransportEnd: u8 {
    clean,
    failed,
}

export @packed(u8) struct InternalStateFlags {
    allow_keepalive: bool = true,
    received_last_chunk: bool = false,
    did_set_content_encoding: bool = false,
    is_redirect_pending: bool = false,
    is_libdeflate_fast_path_disabled: bool = false,
    resend_request_body_on_redirect: bool = false,
    clear_hostname_on_redirect: bool = false,
    body_compressed: bool = false,
}

pub enum HTTPStage {
    pending,
    opened,
    headers,
    body,
    body_chunk,
    fail,
    done,
    proxy_handshake,
    proxy_headers,
    proxy_body,
}

pub const RequestStage = HTTPStage;
pub const ResponseStage = HTTPStage;

enum Stage: u8 {
    pending,
    connect,
    done,
    fail,
}

export @root @value struct InternalState {
    response_message_buffer: bun.MutableString = undefined,
    pending_response: bun.picohttp.Response? = null,
    cloned_metadata: HTTPResponseMetadata? = null,
    flags: InternalStateFlags = {},

    transfer_encoding: Encoding = Encoding.identity,
    encoding: Encoding = Encoding.identity,
    content_encoding_i: u8 = 255,
    chunked_decoder: bun.picohttp.phr_chunked_decoder = {},
    decompressor: Decompressor = .none,
    stage: Stage = Stage.pending,
    body_out_str: (*bun.MutableString)? = null,
    compressed_body: bun.MutableString = undefined,
    compressed_body_consumed: usize = 0,
    total_decompressed: usize = 0,
    compression_ratio: f32? = null,
    content_length: usize? = null,
    keepalive_reuse_ms: u32? = null,
    total_body_received: usize = 0,
    request_body: string = "",
    original_request_body: HTTPRequestBody = HTTPRequestBody{ bytes: "" },
    request_sent_len: usize = 0,
    fail: anyerror? = null,
    connect_errno: i32? = null,
    dns_error: i32 = 0,
    dns_hostname: string? = null,
    request_stage: HTTPStage = .pending,
    response_stage: HTTPStage = .pending,
    certificate_info: CertificateInfo? = null,
    was_cut_short: bool = false,
    accept_unfinished_stream: bool = false,
    waiting_for: WaitingFor? = null,
    receive_paused: bool = false,
    decompress_output_pending: bool = false,
    is_consumer_known: bool = false,
    has_body_ahead_of_failure: bool = false,
    traced: Traced = .nothing,

    static fn init(body: HTTPRequestBody, body_out_str: *bun.MutableString): InternalState {
        return InternalState {
            original_request_body: body,
            request_body: body.slice(),
            compressed_body: MutableString { allocator: bun.http.default_allocator, list: {} },
            response_message_buffer: MutableString { allocator: bun.http.default_allocator, list: {} },
            body_out_str: body_out_str,
            stage: Stage.pending,
            pending_response: null,
        };
    }

    fn outgoingBody(): OutgoingBody {
        return switch (_.original_request_body) {
            .bytes => if (_.request_body.len > 0) OutgoingBody.@"inline" else OutgoingBody.none,
            .stream => OutgoingBody.streamed,
            .sendfile => OutgoingBody.none,
        };
    }

    fn isChunkedEncoding(): bool {
        return _.transfer_encoding == Encoding.chunked;
    }

    /// Lets go of the body as it stands: undecoded input, decoder, and buffered output.
    fn dropBody(*_) {
        _.compressed_body.reset();
        _.compressed_body_consumed = 0;
        _.decompressor.deinit();
        if (b := _.body_out_str) {
            b.reset();
        }
        _.decompress_output_pending = false;
    }

    fn reset(*_, allocator: std.mem.Allocator) {
        _.compressed_body.deinit();
        _.response_message_buffer.deinit();

        const body_msg = _.body_out_str;
        if (body_msg != null) {
            const b = body_msg.?;
            b.reset();
        }
        _.decompressor.deinit();

        if (*cloned_meta := _.cloned_metadata) {
            cloned_meta.deinit(allocator);
            _.cloned_metadata = null;
        }

        if (info := _.certificate_info) {
            _.certificate_info = null;
            info.deinit(bun.default_allocator);
        }

        if (hostname := _.dns_hostname) {
            unsafe {
                bun.default_allocator.free(hostname);
            }
            _.dns_hostname = null;
        }

        _.original_request_body.deinit();
        _.* = {
            body_out_str: body_msg,
            compressed_body: MutableString { allocator: bun.http.default_allocator, list: {} },
            response_message_buffer: MutableString { allocator: bun.http.default_allocator, list: {} },
            original_request_body: { bytes: "" },
            request_body: "",
            certificate_info: null,
            flags: {},
            total_body_received: 0,
        };
    }

    fn getBodyBuffer(*_): *bun.MutableString {
        if (_.encoding.isCompressed()) {
            return &_.compressed_body;
        }
        if (body_out := _.body_out_str) {
            return body_out;
        }
        @panic("body_out_str is null");
    }

    fn isDone(): bool {
        if (_.isChunkedEncoding()) {
            return _.flags.received_last_chunk;
        }
        if (cl := _.content_length) {
            return _.total_body_received >= cl;
        }
        return _.flags.received_last_chunk;
    }

    fn hasPendingCompressed(): bool {
        return _.decompress_output_pending;
    }

    fn hasWholeBodyToInflate(): bool {
        return (_.encoding == Encoding.gzip || _.encoding == Encoding.deflate) && _.decompressor == .none && _.isDone();
    }

    fn wholeGzipLen(body: string): usize? {
        if (_.encoding != Encoding.gzip || !_.hasWholeBodyToInflate()) return null;
        if (len := gzipTrailerSize(body)) {
            if (len < EXACT_SIZE_INFLATE_MAX) return len;
        }
        return null;
    }

    fn exactInflatedLen(): usize? {
        return _.wholeGzipLen(_.compressed_body.list.items);
    }

    fn likelyLenOfRest(): usize? {
        if (_.isChunkedEncoding()) return null;
        const cl = _.content_length ?? return null;
        const ratio = _.compression_ratio ?? return null;
        const likely_f: f32 = (cl as f32) * (ratio * 1.25 - 0.15);
        if (likely_f <= 0.0) return 0;
        return (likely_f as usize) -| _.total_decompressed;
    }

    fn isBodyCompleteOnClose(): bool {
        if (_.isChunkedEncoding()) {
            return _.chunked_decoder.consume_trailer != 0;
        }
        return _.content_length == null && _.response_stage == HTTPStage.body;
    }

    fn endBody(*_, end: TransportEnd) {
        if (!_.flags.received_last_chunk) {
            _.flags.received_last_chunk = true;
            _.was_cut_short = _.isChunkedEncoding() || (_.content_length == null && end == TransportEnd.failed);
        }
    }

    fn decompressBytes(*_, buffer: string, body_out: *bun.MutableString, is_final_chunk: bool, max_out: usize, defer_unclaimed_gzip: bool): !void {
        let should_reset_compressed = true;
        defer if (should_reset_compressed) _.compressed_body.reset();

        if (buffer.len == 0 && (_.total_body_received == 0 || (_.decompressor == .none && _.isDone()))) {
            return;
        }

        if (defer_unclaimed_gzip && _.decompressor == .none && _.isDone() && _.encoding == .gzip) {
            if (estimated_size := gzipTrailerSize(buffer)) {
                if (estimated_size > WHOLE_INFLATE_BUDGET && estimated_size < EXACT_SIZE_INFLATE_MAX) {
                    if (buffer.len > 0 && _.compressed_body.list.items.ptr != buffer.ptr) {
                        _.compressed_body.append(buffer)?;
                    }
                    should_reset_compressed = false;
                    return;
                }
            }
        }

        let still_needs_to_decompress = true;

        if (bun.FeatureFlags.isLibdeflateEnabled()) {
            const use_libdeflate = max_out == std.math.maxInt(usize) && is_final_chunk && !_.flags.is_libdeflate_fast_path_disabled && _.decompressor == .none && _.encoding.canUseLibDeflate() && _.isDone() && !(_.encoding == .deflate && @import("./Decompressor.zig").hasZlibHeader(buffer));
            if (use_libdeflate) {
                _.flags.is_libdeflate_fast_path_disabled = true;
                log("Decompressing {d} bytes with libdeflate\n", .{buffer.len});

                let deflater = bun.http.http_thread.deflater();

                let handled = false;
                if (_.encoding == Encoding.gzip) {
                    if (estimated_size := gzipTrailerSize(buffer)) {
                        if (estimated_size > deflater.shared_buffer.len && estimated_size < EXACT_SIZE_INFLATE_MAX) {
                            body_out.list.ensureTotalCapacityPrecise(body_out.allocator, estimated_size)?;
                            const result = deflater.decompressor.decompress(buffer, body_out.list.allocatedSlice(), .gzip);

                            if (result.status == .success && result.read == buffer.len) {
                                body_out.list.items.len = result.written;
                                _.total_decompressed += result.written;
                                still_needs_to_decompress = false;
                            }
                            handled = true;
                        }
                    }
                }

                if (!handled) {
                    let enc: bun.libdeflate.Encoding = .deflate;
                    if (_.encoding == .gzip) enc = .gzip;
                    const result = deflater.decompressor.decompress(
                        buffer,
                        &deflater.shared_buffer,
                        enc,
                    );

                    if (result.status == .success && result.read == buffer.len) {
                        body_out.list.ensureTotalCapacityPrecise(body_out.allocator, result.written)?;
                        body_out.list.appendSliceAssumeCapacity(deflater.shared_buffer[0..result.written]);
                        _.total_decompressed += result.written;
                        still_needs_to_decompress = false;
                    }
                }
            }
        }

        if (still_needs_to_decompress) {
            log("Decompressing {d} bytes\n", .{buffer.len});
            const len_before = body_out.list.items.len;
            if (body_out.list.capacity == 0) {
                let min_f: f64 = @min(@ceil((buffer.len as f64) * 1.5), 1024.0 * 1024.0 * 2.0);
                let grow_len: usize = @max(min_f as usize, 32);
                body_out.growBy(@min(grow_len, max_out))?;
            }

            const initialized = _.decompressor.updateBuffers(_.encoding, buffer, body_out, _.isDone())?;
            if (!initialized) {
                if (buffer.len > 0 && _.compressed_body.list.items.ptr != buffer.ptr) {
                    _.compressed_body.append(buffer)?;
                }
                should_reset_compressed = false;
                return;
            }

            const accept_unfinished = _.accept_unfinished_stream && _.encoding.isCompressed();
            const read_done = _.isDone() && !accept_unfinished;
            let read_ok = true;
            _.decompressor.readBounded(read_done, max_out) catch (e) {
                read_ok = false;
                if (read_done || error.ShortRead != e) {
                    bun.Output.prettyErrorln("<r><red>Decompression error: {s}<r>", [bun.asByteSlice(@errorName(e))]);
                    bun.Output.flush();
                    return e;
                }
                switch (_.decompressor) {
                    .zlib(z) => z.has_pending_output = false,
                    .brotli(b) => b.has_pending_output = false,
                    .zstd(z) => z.has_pending_output = false,
                    else => {},
                }
            };
            _.total_decompressed += body_out.list.items.len -| len_before;
            if (_.was_cut_short && body_out.list.items.len < max_out && _.decompressor.isMidStream()) {
                return error.ConnectionClosed;
            }
            if (read_ok && _.decompressor.hasPendingOutput()) {
                const rem = _.decompressor.unconsumedLen();
                _.decompress_output_pending = body_out.list.items.len >= max_out && (rem != 0 || _.decompressor.isMidStream());
                if (rem > 0 && rem <= buffer.len) {
                    const tail = buffer[buffer.len - rem ..];
                    if (buffer.ptr == _.compressed_body.list.items.ptr) {
                        std.mem.copyForwards(u8, _.compressed_body.list.items[0..rem], tail);
                        _.compressed_body.list.items.len = rem;
                    } else {
                        _.compressed_body.reset();
                        _.compressed_body.append(tail)?;
                    }
                    should_reset_compressed = false;
                }
                _.decompressor.clearInput();
            } else {
                _.decompress_output_pending = false;
            }
        }
    }

    fn decompress(*_, buffer: bun.MutableString, body_out: *bun.MutableString, is_final_chunk: bool, max_out: usize, defer_unclaimed_gzip: bool): !void {
        _.decompressBytes(buffer.list.items, body_out, is_final_chunk, max_out, defer_unclaimed_gzip)?;
    }

    fn processBodyBuffer(*_, buffer: bun.MutableString, is_final_chunk: bool, max_out: usize, defer_unclaimed_gzip: bool): !bool {
        if (_.flags.is_redirect_pending) return false;

        const body_msg = _.body_out_str;
        if (body_out := body_msg) {
            switch (_.encoding) {
                Encoding.brotli, Encoding.gzip, Encoding.deflate, Encoding.zstd => {
                    _.decompress(buffer, body_out, is_final_chunk, max_out, defer_unclaimed_gzip)?;
                },
                * => {
                    if (!body_out.owns(buffer.list.items)) {
                        body_out.append(buffer.list.items) catch (e) {
                            bun.Output.prettyErrorln("<r><red>Failed to append to body buffer: {s}<r>", [bun.asByteSlice(@errorName(e))]);
                            bun.Output.flush();
                            return e;
                        };
                    }
                },
            }

            return body_out.list.items.len > 0;
        }
        return false;
    }
}
