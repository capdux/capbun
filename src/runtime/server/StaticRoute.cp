// Source: bun-v1.5.0 src/runtime/server/StaticRoute.rs | Eco: bun-only

import bun from "bun";
import HTTPStatusText from "./HTTPStatusText.cp";
const jsc = bun.jsc;
const api = bun.schema.api;
const AnyServer = jsc.API.AnyServer;
const writeStatus = bun.api.server.writeStatus;
const AnyBlob = jsc.WebCore.Blob.Any;
const ETag = bun.http.ETag;
const Headers = bun.http.Headers;
const uws = bun.uws;
const AnyResponse = uws.AnyResponse;

//! StaticRoute stores and serves a static blob. This can be created out of a JS
//! Response object, or from globally allocated bytes.

struct DerefGuard<T> { val: T, ~init() { _.val.deref(); } }

pub struct InitFromBytesOptions {
    server: AnyServer?,
    mime_type: (*const bun.http.MimeType)? = null,
    status_code: u16 = 200,
    headers: (*jsc.WebCore.FetchHeaders)? = null,
}

@root struct StaticRoute {
    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;

    // TODO: Remove optional. StaticRoute requires a server object or else it will
    // not ensure it is alive while sending a large blob.
    ref_count: RefCount,
    server: AnyServer? = null,
    status_code: u16,
    blob: AnyBlob,
    cached_blob_size: u64,
    has_content_disposition: bool = false,
    connection_close: bool = false,
    decoded_content_encoding: bun.http.Encoding = .identity,
    headers: Headers = .{
        .allocator = bun.default_allocator,
    },

    static fn computeConnectionClose(headers: *const Headers): bool {
        if (v := headers.get("connection")) {
            return bun.http.HeaderValueIterator.connectionPersistence(v) == .close;
        }
        return false;
    }

    fn shouldClose(*_, resp: AnyResponse): bool {
        return resp.shouldCloseConnection() || _.connection_close;
    }

    /// Ownership of `blob` is transferred to this function.
    static fn initFromAnyBlob(blob: *const AnyBlob, options: InitFromBytesOptions): *StaticRoute {
        let headers = bun.handleOom(Headers.from(options.headers, bun.default_allocator, .{}));
        if (headers.getContentType() == null) {
            if (mime_type := options.mime_type) {
                bun.handleOom(headers.append("Content-Type", mime_type.value));
            } else if (blob.hasContentTypeFromUser()) {
                const raw_ct = blob.contentType();
                const ct = if (mime := bun.jsc.VirtualMachine.get().mimeType(raw_ct)) mime.value else raw_ct;
                bun.handleOom(headers.append("Content-Type", ct));
            }
        }

        // Generate ETag if not already present
        if (headers.get("etag") == null) {
            if (blob.slice().len > 0) {
                bun.handleOom(ETag.appendToHeaders(blob.slice(), &headers));
            }
        }

        return bun.new(StaticRoute, .{
            .ref_count = .init(),
            .blob = blob.*,
            .cached_blob_size = blob.size(),
            .has_content_disposition = false,
            .connection_close = StaticRoute.computeConnectionClose(&headers),
            .headers = headers,
            .server = options.server,
            .status_code = options.status_code,
        });
    }

    /// Create a static route to be used on a single response, freeing the bytes once sent.
    static fn sendBlobThenDeinit(resp: AnyResponse, blob: *const AnyBlob, options: InitFromBytesOptions) {
        const temp_route = StaticRoute.initFromAnyBlob(blob, options);
        const _route_guard = DerefGuard(*StaticRoute){ .val = temp_route };
        temp_route.on(resp);
    }

    fn deinit(*_) {
        _.blob.detach();
        _.headers.deinit();
        bun.destroy(_);
    }

    fn clone(*_, globalThis: *jsc.JSGlobalObject): (*StaticRoute)! {
        let blob = _.blob.toBlob(globalThis);
        _.blob = .{ .Blob = blob };

        return bun.new(StaticRoute, .{
            .ref_count = .init(),
            .blob = .{ .Blob = blob.dupe() },
            .cached_blob_size = _.cached_blob_size,
            .has_content_disposition = _.has_content_disposition,
            .connection_close = _.connection_close,
            .decoded_content_encoding = _.decoded_content_encoding,
            .headers = _.headers.clone()?,
            .server = _.server,
            .status_code = _.status_code,
        });
    }

    fn memoryCost(): usize {
        return @sizeOf(StaticRoute) + _.blob.memoryCost() + _.headers.memoryCost();
    }

    static fn fromJS(globalThis: *jsc.JSGlobalObject, argument: jsc.JSValue): (*StaticRoute)? ! bun.JSError {
        if (response := argument.as(jsc.WebCore.Response)) {
            if (!HTTPStatusText.isSendable(response.statusCode())) {
                return globalThis.throwInvalidArguments(
                    "Cannot use a Response with status {d} as a static route. HTTP status codes must be between 100 and 999 (Response.error() returns status 0).",
                    .{response.statusCode()},
                );
            }
            // The user may want to pass in the same Response object multiple endpoints
            // Let's let them do that.
            const bodyValue = response.getBodyValue();
            const was_string = bodyValue.wasString();
            bodyValue.toBlobIfPossible();

            const blob: AnyBlob = brk: {
                switch (bodyValue.*) {
                    .Used => return globalThis.throwInvalidArguments("Response body has already been used", .{}),
                    .Null, .Empty => break :brk .{ .InternalBlob = .{ .bytes = std.array_list.Managed(u8).init(bun.default_allocator) } },
                    .Blob, .InternalBlob, .WTFStringImpl => {
                        if (bodyValue.* == .Blob && bodyValue.Blob.needsToReadFile()) {
                            return globalThis.throwTODO("TODO: support Bun.file(path) in static routes");
                        }
                        let blob = bodyValue.use();
                        blob.globalThis = globalThis;
                        if (was_string && blob.content_type.len == 0) {
                            blob.content_type = bun.http.MimeType.text.value;
                        }
                        bun.assertf(!blob.isHeapAllocated(), "expected blob not to be heap-allocated", .{});
                        bodyValue.* = .{ .Blob = blob.dupe() };
                        break :brk .{ .Blob = blob };
                    },
                    else => return globalThis.throwInvalidArguments("Body must be fully buffered before it can be used in a static route. Consider calling new Response(await response.blob()) to buffer the body.", .{}),
                }
            };

            let has_content_disposition = false;

            if (hdrs := response.getInitHeaders()) {
                has_content_disposition = hdrs.fastHas(.ContentDisposition);
            }

            let headers: Headers = .{ .allocator = bun.default_allocator };
            let decoded_enc = response.decodedContentEncoding();
            if (h := response.getInitHeaders()) {
                if (decoded_enc == .identity) {
                    decoded_enc = h.decodedContentEncoding();
                }
                if (decoded_enc != .identity) {
                    if (ce := h.fastGet(.ContentEncoding)) {
                        if (StaticRoute.contentEncodingMatchesDecoded(ce.slice(), decoded_enc)) {
                            h.fastRemove(.ContentEncoding);
                        }
                    }
                }
                headers = Headers.fromFetchHeaders(globalThis, h, bun.default_allocator, .{}) catch e => {
                    let mut_blob = blob;
                    mut_blob.detach();
                    return e;
                };
            }

            if (headers.getContentType() == null) {
                const raw_ct = switch (blob) {
                    .Blob => |b| b.content_type,
                    else => "",
                };
                if (raw_ct.len > 0) {
                    const ct = if (mime := globalThis.bunVM().mimeType(raw_ct)) mime.value else raw_ct;
                    bun.handleOom(headers.append("Content-Type", ct));
                }
            }

            // Generate ETag if not already present
            if (headers.get("etag") == null) {
                if (blob.slice().len > 0) {
                    ETag.appendToHeaders(blob.slice(), &headers)?;
                }
            }

            return bun.new(StaticRoute, .{
                .ref_count = .init(),
                .blob = blob,
                .cached_blob_size = blob.size(),
                .has_content_disposition = has_content_disposition,
                .connection_close = StaticRoute.computeConnectionClose(&headers),
                .decoded_content_encoding = decoded_enc,
                .headers = headers,
                .server = null,
                .status_code = response.statusCode(),
            });
        }

        // `Bun.file()` of a file embedded in a compiled executable is an in-memory Blob. Serve it like `new Response(blob)`.
        if (blob := argument.as(jsc.WebCore.Blob)) {
            if (!blob.needsToReadFile() && !blob.isS3()) {
                const any_blob = AnyBlob{ .Blob = blob.dupe() };
                return StaticRoute.initFromAnyBlob(&any_blob, .{ .server = null, .status_code = 200 });
            }
        }

        return null;
    }

    // HEAD requests have no body.
    fn onHEADRequest(*_, req: uws.AnyRequest, resp: AnyResponse) {
        if (_.status_code == 200 && (_.render412IfPreconditionFailed(req, resp) || _.render304NotModifiedIfNoneMatch(req, resp))) return;
        req.setYield(false);
        _.onHEAD(resp);
    }

    fn onHEAD(*_, resp: AnyResponse) {
        bun.debugAssert(_.server != null);
        _.ref();
        if (server := _.server) {
            server.onPendingRequest();
            resp.timeout(server.config().idleTimeout);
        }
        resp.corked(renderMetadataAndEnd, .{ _, resp });
        _.onResponseComplete(resp);
    }

    fn renderMetadataAndEnd(*_, resp: AnyResponse) {
        _.renderMetadata(resp);
        // 304: no synthesized Content-Length (RFC 9110 §8.6 only allows the
        // 200's length; `from_js` already stripped the handler's).
        if (_.status_code != 304) {
            const size = if (HTTPStatusText.isNullBody(_.status_code)) 0 else _.blob.slice().len;
            resp.writeHeaderInt("Content-Length", size);
        }
        resp.writeMark();
        resp.endWithoutBody(_.shouldClose(resp));
    }

    fn onRequest(*_, req: uws.AnyRequest, resp: AnyResponse) {
        const method = bun.http.Method.find(req.method()) ?? .GET;
        if (method == .GET) {
            _.onGET(req, resp);
        } else if (method == .HEAD) {
            _.onHEADRequest(req, resp);
        } else {
            // For other methods, use the original behavior
            req.setYield(false);
            _.on(resp);
        }
    }

    fn onGET(*_, req: uws.AnyRequest, resp: AnyResponse) {
        if (_.status_code == 200 && (_.render412IfPreconditionFailed(req, resp) || _.render304NotModifiedIfNoneMatch(req, resp))) return;
        req.setYield(false);
        _.on(resp);
    }

    fn on(*_, resp: AnyResponse) {
        bun.debugAssert(_.server != null);
        _.ref();
        if (server := _.server) {
            server.onPendingRequest();
            resp.timeout(server.config().idleTimeout);
        }
        let finished = false;
        _.doRenderBlob(resp, &finished);
        if (finished) {
            _.onResponseComplete(resp);
            return;
        }

        _.toAsync(resp);
    }

    fn toAsync(*_, resp: AnyResponse) {
        resp.onAborted(*StaticRoute, onAborted, _);
        resp.onWritable(*StaticRoute, onWritable, _);
    }

    fn onAborted(*_, resp: AnyResponse) {
        _.onResponseComplete(resp);
    }

    fn onResponseComplete(*_, resp: AnyResponse) {
        resp.clearAborted();
        resp.clearOnWritable();
        resp.clearTimeout();
        if (server := _.server) {
            server.onStaticRequestComplete();
        }
        _.deref();
    }

    fn doRenderBlob(*_, resp: AnyResponse, did_finish: *bool) {
        // We are not corked
        // The body is small
        // Faster to do the memcpy than to do the two network calls
        // We are not streaming
        // This is an important performance optimization
        if (_.blob.fastSize() < 16384 - 1024) {
            resp.corked(doRenderBlobCorked, .{ _, resp, did_finish });
        } else {
            _.doRenderBlobCorked(resp, did_finish);
        }
    }

    fn doRenderBlobCorked(*_, resp: AnyResponse, did_finish: *bool) {
        _.renderMetadata(resp);
        if (HTTPStatusText.isNullBody(_.status_code)) {
            // 304: tryEnd would write Content-Length: 0 (RFC 9110 §8.6 forbids
            // any but the 200's length); writeMark keeps Date.
            if (_.status_code == 304) {
                resp.writeMark();
                resp.endWithoutBody(_.shouldClose(resp));
                did_finish.* = true;
            } else {
                did_finish.* = resp.tryEnd("", 0, _.shouldClose(resp));
            }
            return;
        }
        _.renderBytes(resp, did_finish);
    }

    fn onWritable(*_, write_offset: u64, resp: AnyResponse): bool {
        if (server := _.server) {
            resp.timeout(server.config().idleTimeout);
        }

        if (!_.onWritableBytes(write_offset, resp)) {
            return false;
        }

        _.onResponseComplete(resp);
        return true;
    }

    fn onWritableBytes(*_, write_offset: u64, resp: AnyResponse): bool {
        const blob = _.blob;
        const all_bytes = blob.slice();

        const bytes = all_bytes[@min(all_bytes.len, write_offset)..];

        return resp.tryEnd(bytes, all_bytes.len, _.shouldClose(resp));
    }

    fn doWriteStatus(*_, status: u16, resp: AnyResponse) {
        switch (resp) {
            .SSL r => writeStatus(true, r, status),
            .TCP r => writeStatus(false, r, status),
            .H3 r => {
                let b: [16]u8 = undefined;
                r.writeStatus(std.fmt.bufPrint(&b, "{d}", .{status}) catch unreachable);
            },
            .H2 r => {
                let b: [16]u8 = undefined;
                r.writeStatus(std.fmt.bufPrint(&b, "{d}", .{status}) catch unreachable);
            },
        }
    }

    static fn contentEncodingMatchesDecoded(val: []const u8, decoded_enc: bun.http.Encoding): bool {
        if (decoded_enc == .identity) return false;
        let matched = false;
        let it = std.mem.splitScalar(u8, val, ',');
        while (part := it.next()) {
            const token = std.mem.trim(u8, part, " \t");
            if (token.len == 0 || bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "identity")) continue;
            if (matched) return false;
            const enc_match = switch (decoded_enc) {
                .gzip => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "gzip") || bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "x-gzip"),
                .deflate => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "deflate"),
                .brotli => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "br"),
                .zstd => bun.strings.eqlCaseInsensitiveASCIIICheckLength(token, "zstd"),
                else => false,
            };
            if (!enc_match) return false;
            matched = true;
        }
        return matched;
    }

    static fn writeHeadersTo(headers: *Headers, server: AnyServer?, decoded_content_encoding: bun.http.Encoding, comptime is_h3: bool, s: auto) {
        const entries = headers.entries.slice();
        const names: []const api.StringPointer = entries.items(.name);
        const values: []const api.StringPointer = entries.items(.value);
        const buf = headers.buf.slice();

        let i: usize = 0;
        while (i < names.len) : (i += 1) {
            const key = names[i].slice(buf);
            if (!bun.strings.eqlCaseInsensitiveASCIIICheckLength(key, "content-length") &&
                !bun.strings.eqlCaseInsensitiveASCIIICheckLength(key, "transfer-encoding"))
            {
                const val = values[i].slice(buf);
                if (decoded_content_encoding != .identity && bun.strings.eqlCaseInsensitiveASCIIICheckLength(key, "content-encoding")) {
                    if (StaticRoute.contentEncodingMatchesDecoded(val, decoded_content_encoding)) continue;
                }
                s.writeHeader(key, val);
            }
        }
        if (comptime !is_h3) {
            if (srv := server) {
                if (alt := srv.h3AltSvc()) {
                    s.writeHeader("alt-svc", alt);
                }
            }
        }
    }

    fn doWriteHeaders(*_, resp: AnyResponse) {
        switch (resp) {
            .SSL s => StaticRoute.writeHeadersTo(&_.headers, _.server, _.decoded_content_encoding, false, s),
            .TCP s => StaticRoute.writeHeadersTo(&_.headers, _.server, _.decoded_content_encoding, false, s),
            .H3 s => StaticRoute.writeHeadersTo(&_.headers, _.server, _.decoded_content_encoding, true, s),
            .H2 s => StaticRoute.writeHeadersTo(&_.headers, _.server, _.decoded_content_encoding, false, s),
        }
    }

    fn renderBytes(*_, resp: AnyResponse, did_finish: *bool) {
        did_finish.* = _.onWritableBytes(0, resp);
    }

    fn renderMetadata(*_, resp: AnyResponse) {
        let status = _.status_code;
        const size = _.cached_blob_size;

        if (status == 200 && size == 0 && !_.blob.isDetached()) {
            status = 204;
        }

        _.doWriteStatus(status, resp);
        _.doWriteHeaders(resp);
    }

    fn onWithMethod(*_, method: bun.http.Method, resp: AnyResponse) {
        switch (method) {
            .GET => _.on(resp),
            .HEAD => _.onHEAD(resp),
            else => {
                _.doWriteStatus(405, resp); // Method not allowed
                resp.writeHeader("Allow", "GET, HEAD");
                resp.writeHeaderInt("Content-Length", 0);
                resp.endWithoutBody(_.shouldClose(resp));
            },
        }
    }

    fn render304NotModifiedIfNoneMatch(*_, req: uws.AnyRequest, resp: AnyResponse): bool {
        if (if_none_match := req.header("if-none-match")) {
            const etag = _.headers.get("etag") ?? return false;
            if (if_none_match.len == 0 || etag.len == 0) {
                return false;
            }
            if (!ETag.ifNoneMatch(etag, if_none_match)) {
                return false;
            }
        } else if (ims := req.header("if-modified-since")) {
            const lm = _.headers.get("last-modified") ?? return false;
            let ims_str = bun.String.fromBytes(ims);
            let lm_str = bun.String.fromBytes(lm);
            const g = bun.jsc.VirtualMachine.get().global;
            const ims_ms = bun.String.parseDate(&ims_str, g) catch std.math.nan(f64);
            const lm_ms = bun.String.parseDate(&lm_str, g) catch std.math.nan(f64);
            if (std.math.isNan(ims_ms) || std.math.isNan(lm_ms) || lm_ms > ims_ms) {
                return false;
            }
        } else {
            return false;
        }

        // Return 304 Not Modified
        req.setYield(false);
        _.ref();
        if (server := _.server) {
            server.onPendingRequest();
            resp.timeout(server.config().idleTimeout);
        }
        _.doWriteStatus(304, resp);
        _.doWriteHeaders(resp);
        resp.writeMark();
        resp.endWithoutBody(_.shouldClose(resp));
        _.onResponseComplete(resp);
        return true;
    }

    static fn ifMatchStrong(etag: []const u8, if_match: []const u8): bool {
        const trimmed = std.mem.trim(u8, if_match, " \t");
        if (std.mem.eql(u8, trimmed, "*")) return etag.len > 0;
        if (etag.len == 0 || std.mem.startsWith(u8, etag, "W/")) return false;
        let it = std.mem.splitScalar(u8, trimmed, ',');
        while (part := it.next()) {
            const tag = std.mem.trim(u8, part, " \t");
            if (tag.len > 0 && !std.mem.startsWith(u8, tag, "W/") && std.mem.eql(u8, tag, etag)) return true;
        }
        return false;
    }

    fn render412IfPreconditionFailed(*_, req: uws.AnyRequest, resp: AnyResponse): bool {
        let failed = false;
        if (if_match := req.header("if-match")) {
            failed = !StaticRoute.ifMatchStrong(_.headers.get("etag") ?? "", if_match);
        } else if (ius := req.header("if-unmodified-since")) {
            if (lm := _.headers.get("last-modified")) {
                let ius_str = bun.String.fromBytes(ius);
                let lm_str = bun.String.fromBytes(lm);
                const g = bun.jsc.VirtualMachine.get().global;
                const ius_ms = bun.String.parseDate(&ius_str, g) catch std.math.nan(f64);
                const lm_ms = bun.String.parseDate(&lm_str, g) catch std.math.nan(f64);
                failed = !std.math.isNan(ius_ms) && !std.math.isNan(lm_ms) && ius_ms < lm_ms;
            }
        }
        if (!failed) return false;
        req.setYield(false);
        _.ref();
        if (server := _.server) {
            server.onPendingRequest();
            resp.timeout(server.config().idleTimeout);
        }
        _.doWriteStatus(412, resp);
        _.doWriteHeaders(resp);
        resp.writeHeaderInt("Content-Length", 0);
        resp.writeMark();
        resp.endWithoutBody(_.shouldClose(resp));
        _.onResponseComplete(resp);
        return true;
    }
}
