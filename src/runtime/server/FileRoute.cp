// Source: bun-v1.5.0 src/runtime/server/FileRoute.rs | Eco: bun-only
import bun from "bun";
const jsc = bun.jsc;
const Headers = bun.http.Headers;
const AnyServer = jsc.API.AnyServer;
const Blob = jsc.WebCore.Blob;
const FileResponseStream = bun.api.server.FileResponseStream;
const HTTPStatusText = bun.api.server.HTTPStatusText;
const RangeRequest = bun.api.server.RangeRequest;
const ETag = bun.http.ETag;
const writeStatus = bun.api.server.writeStatus;
const uws = bun.uws;
const AnyResponse = uws.AnyResponse;

pub struct DerefGuard<T> {
    val: T,
    ~init() { _.val.deref(); }
}

pub struct FileRouteOnGuard {
    route: *FileRoute,
    fd: bun.FD,
    resp: AnyResponse,
    armed: bool = true,
    ~init() {
        if (_.armed) {
            const empty_loop: void = undefined;
            if (bun.Environment.isWindows) bun.Async.Closer.close(_.fd, bun.windows.libuv.Loop.get()) else bun.Async.Closer.close(_.fd, empty_loop);
            _.route.onResponseComplete(_.resp);
        }
    }
}

pub struct FileRouteInitOptions {
    server: AnyServer?,
    status_code: u16 = 200,
    headers: (*jsc.WebCore.FetchHeaders)? = null,
}

/// Advertises the server's HTTP/3 endpoint on its HTTP/1 and HTTP/2 responses (RFC 7838).
pub fn writeAltSvc(server: AnyServer?, resp: AnyResponse) {
    if (resp != .H3) {
        if (srv := server) {
            if (alt := srv.h3AltSvc()) resp.writeHeader("alt-svc", alt);
        }
    }
}

/// Writes the headers of a route's Response, plus the server's Alt-Svc header.
pub fn writeRouteHeaders(headers: *const Headers, server: AnyServer?, resp: AnyResponse) {
    const entries = headers.entries.slice();
    const names = entries.items(.name);
    const values = entries.items(.value);
    const buf = headers.buf.slice();
    let idx: usize = 0;
    for (name of names) {
        const value = values[idx];
        const key = name.slice(buf);
        if (!bun.strings.eqlCaseInsensitiveASCIIICheckLength(key, "content-length") &&
            !bun.strings.eqlCaseInsensitiveASCIIICheckLength(key, "transfer-encoding"))
        {
            resp.writeHeader(key, value.slice(buf));
        }
        idx += 1;
    }
    writeAltSvc(server, resp);
}

@root struct FileRoute {
    ref_count: RefCount,
    server: AnyServer? = null,
    blob: Blob,
    headers: Headers = Headers{ allocator: bun.default_allocator },
    status_code: u16,
    stat_hash: bun.fs.StatHash = {},
    has_last_modified_header: bool,
    has_content_length_header: bool,
    has_content_range_header: bool,
    connection_close: bool = false,

    static fn computeConnectionClose(headers: *const Headers): bool {
        if (v := headers.get("connection")) {
            return bun.http.HeaderValueIterator.connectionPersistence(v) == .close;
        }
        return false;
    }

    fn shouldClose(*_, resp: AnyResponse): bool {
        return resp.shouldCloseConnection() || _.connection_close;
    }

    pub const InitOptions = FileRouteInitOptions;

    fn lastModifiedDate(): bun.JSError!u64? {
        if (_.has_last_modified_header) {
            if (last_modified := _.headers.get("last-modified")) {
                let string_guard = DerefGuard<bun.String>{ val: bun.String.init(last_modified) };
                const date_f64 = bun.String.parseDate(&string_guard.val, bun.jsc.VirtualMachine.get().global)?;
                if (!std.math.isNan(date_f64) && std.math.isFinite(date_f64)) {
                    return @intFromFloat(date_f64);
                }
            }
        }
        if (_.stat_hash.last_modified_u64 > 0) return _.stat_hash.last_modified_u64;
        return null;
    }

    static fn initFromBlob(blob: Blob, opts: InitOptions): *FileRoute {
        const headers = bun.handleOom(Headers.from(opts.headers, bun.default_allocator, .{ .body = &.{ .Blob = blob } }));
        return bun.new(FileRoute, FileRoute{
            ref_count: .init(),
            server: opts.server,
            blob: blob,
            headers: headers,
            has_last_modified_header: headers.get("last-modified") != null,
            has_content_length_header: headers.get("content-length") != null,
            has_content_range_header: headers.get("content-range") != null,
            connection_close: FileRoute.computeConnectionClose(&headers),
            status_code: opts.status_code,
        });
    }

    fn deinit(*_) {
        _.blob.deinit();
        _.headers.deinit();
        bun.destroy(_);
    }

    fn memoryCost(): usize {
        return @sizeOf(FileRoute) + _.headers.memoryCost() + _.blob.reported_estimated_size;
    }

    static fn fromJS(globalThis: *jsc.JSGlobalObject, argument: jsc.JSValue): bun.JSError!(*FileRoute)? {
        if (response := argument.as(jsc.WebCore.Response)) {
            const bodyValue = response.getBodyValue();
            const readable = response.getBodyReadableStream(globalThis);
            bodyValue.toBlobIfPossibleWithStream(readable, globalThis);
            if (bodyValue.* != .Locked) {
                if (r := readable) {
                    let mut_r = r;
                    mut_r.forceDetach(globalThis);
                }
            }
            if (bodyValue.* == .Blob && bodyValue.Blob.needsToReadFile()) {
                if (bodyValue.Blob.store.?.data.file.pathlike == .fd) {
                    return globalThis.throwTODO("Support serving files from a file descriptor. Please pass a path instead.");
                }
                let blob = bodyValue.use();
                blob.globalThis = globalThis;
                bun.assertf(!blob.isHeapAllocated(), "expected blob not to be heap-allocated", .{});
                bodyValue.* = .{ .Blob = blob.dupe() };
                const headers = Headers.fromFetchHeaders(globalThis, response.getInitHeaders(), bun.default_allocator, .{ .body = &.{ .Blob = blob } }) catch e => {
                    blob.deinit();
                    return e;
                };
                return bun.new(FileRoute, FileRoute{
                    ref_count: .init(),
                    server: null,
                    blob: blob,
                    headers: headers,
                    has_last_modified_header: headers.get("last-modified") != null,
                    has_content_length_header: headers.get("content-length") != null,
                    has_content_range_header: headers.get("content-range") != null,
                    connection_close: FileRoute.computeConnectionClose(&headers),
                    status_code: response.statusCode(),
                });
            }
        }
        if (blob := argument.as(Blob)) {
            if (blob.needsToReadFile()) {
                let b = blob.dupe();
                b.globalThis = globalThis;
                bun.assertf(!b.isHeapAllocated(), "expected blob not to be heap-allocated", .{});
                return bun.new(FileRoute, FileRoute{
                    ref_count: .init(),
                    server: null,
                    blob: b,
                    headers: Headers.fromFetchHeaders(globalThis, null, bun.default_allocator, .{ .body = &.{ .Blob = b } })?,
                    has_content_length_header: false,
                    has_last_modified_header: false,
                    has_content_range_header: false,
                    status_code: 200,
                });
            }
        }
        return null;
    }

    fn writeHeaders(*_, resp: AnyResponse) {
        writeRouteHeaders(&_.headers, _.server, resp);
        if (!_.has_last_modified_header) {
            if (last_modified := _.stat_hash.lastModified()) {
                resp.writeHeader("last-modified", last_modified);
            }
        }
    }

    static fn writeStatusCode(status_code: u16, resp: AnyResponse) {
        switch (resp) {
            .SSL => |r| writeStatus(true, r, status_code),
            .TCP => |r| writeStatus(false, r, status_code),
            .H3 => |r| {
                let b: [16]u8 = undefined;
                r.writeStatus(std.fmt.bufPrint(&b, "{d}", .{status_code}) catch unreachable);
            },
            .H2 => |r| {
                let b: [16]u8 = undefined;
                r.writeStatus(std.fmt.bufPrint(&b, "{d}", .{status_code}) catch unreachable);
            },
        }
    }

    fn onHEADRequest(*_, req: uws.AnyRequest, resp: AnyResponse) {
        bun.debugAssert(_.server != null);
        _.on(req, resp, .HEAD);
    }

    fn onRequest(*_, req: uws.AnyRequest, resp: AnyResponse) {
        _.on(req, resp, bun.http.Method.find(req.method()) ?? .GET);
    }

    fn on(*_, req: uws.AnyRequest, resp: AnyResponse, method: bun.http.Method) {
        bun.debugAssert(_.server != null);
        _.ref();
        if (server := _.server) {
            server.onPendingRequest();
            resp.timeout(server.config().idleTimeout);
        }
        const path_opt = _.blob.store.?.getPath();
        if (path_opt == null) {
            req.setYield(true);
            _.onResponseComplete(resp);
            return;
        }
        const path = path_opt.?;
        const open_flags = bun.O.RDONLY | bun.O.CLOEXEC | bun.O.NONBLOCK;
        const fd_result = brk: {
            if (bun.Environment.isWindows) {
                let path_buffer: bun.PathBuffer = undefined;
                @memcpy(path_buffer[0..path.len], path);
                path_buffer[path.len] = 0;
                break :brk bun.sys.open(path_buffer[0..path.len :0], open_flags, 0);
            }
            break :brk bun.sys.openA(path, open_flags, 0);
        };
        if (fd_result == .err) {
            req.setYield(true);
            _.onResponseComplete(resp);
            return;
        }
        const fd = fd_result.result;
        let fd_guard = FileRouteOnGuard{ route: _, fd: fd, resp: resp };

        const input_if_modified_since_date: u64? = req.dateForHeader("if-modified-since") catch return;
        let can_serve_file: bool = false;
        let offset: u64 = 0;
        let size: u64 = 0;
        let file_type: bun.io.FileType = undefined;
        let pollable: bool = false;
        switch (bun.sys.fstat(fd)) {
            .result => |stat| {
                const stat_size: u64 = @intCast(@max(stat.size, 0));
                const _offset: u64 = @min(@as(u64, _.blob.offset), stat_size);
                const _size: u64 = @min(@as(u64, _.blob.size), stat_size - _offset);
                if (!bun.S.ISDIR(@intCast(stat.mode))) {
                    _.stat_hash.hash(stat, path);
                    can_serve_file = true;
                    offset = _offset;
                    size = _size;
                    if (bun.S.ISFIFO(@intCast(stat.mode)) || bun.S.ISCHR(@intCast(stat.mode))) {
                        file_type = .pipe;
                        pollable = true;
                    } else if (bun.S.ISSOCK(@intCast(stat.mode))) {
                        file_type = .socket;
                        pollable = true;
                    } else {
                        file_type = .file;
                        pollable = false;
                    }
                }
            },
            .err => {},
        }
        if (!can_serve_file) {
            req.setYield(true);
            return;
        }

        const etag_raw = _.headers.get("etag");
        const etag: string? = if (etag_raw != null && etag_raw.?.len > 0) etag_raw else null;
        const range_lmd: u64? = if (req.header("if-range") != null) (_.lastModifiedDate() catch return) else null;
        const range: RangeRequest.Result = if ((method == .GET || method == .HEAD) && file_type == .file && _.status_code == 200 && !_.has_content_range_header)
            RangeRequest.fromRequest(req, size, etag, range_lmd)
        else
            .none;

        const status_code: u16 = brk: {
            if (_.status_code == 200) {
                if (im := req.header("if-match")) {
                    if (im.len > 0 && !ETag.ifMatch(etag, im)) break :brk 412;
                } else if (ius := (req.dateForHeader("if-unmodified-since") catch return)) {
                    if (actual_lmd := (_.lastModifiedDate() catch return)) {
                        if (@divFloor(actual_lmd, 1000) > @divFloor(ius, 1000)) break :brk 412;
                    }
                }
                if (method == .HEAD || method == .GET) {
                    if (inm := req.header("if-none-match")) {
                        if (inm.len > 0) {
                            const matched = if (e := etag) ETag.ifNoneMatch(e, inm) else std.mem.eql(u8, bun.strings.trim(inm, " \t"), "*");
                            if (matched) break :brk 304;
                        }
                    } else if (requested_if_modified_since := input_if_modified_since_date) {
                        if (actual_last_modified_at := (_.lastModifiedDate() catch return)) {
                            if (actual_last_modified_at / 1000 <= requested_if_modified_since / 1000) break :brk 304;
                        }
                    }
                }
            }
            if (range == .unsatisfiable) break :brk 416;
            if (range == .satisfiable) break :brk 206;
            break :brk _.status_code;
        };

        req.setYield(false);
        FileRoute.writeStatusCode(status_code, resp);
        resp.writeMark();
        _.writeHeaders(resp);

        if (status_code == 412) {
            if (!resp.state().hasWrittenContentLengthHeader()) {
                resp.writeHeaderInt("content-length", 0);
                resp.markWroteContentLengthHeader();
            }
            resp.endWithoutBody(_.shouldClose(resp));
            return;
        }
        if (HTTPStatusText.isNullBody(status_code)) {
            if (status_code == 205 && !_.has_content_length_header) {
                resp.writeHeaderInt("content-length", 0);
                resp.markWroteContentLengthHeader();
            }
            resp.endWithoutBody(_.shouldClose(resp));
            return;
        }

        let body_offset: u64 = 0;
        let body_len: u64? = null;
        switch (range) {
            .satisfiable => |r| {
                let crbuf: [96]u8 = undefined;
                resp.writeHeader("content-range", std.fmt.bufPrint(&crbuf, "bytes {d}-{d}/{d}", .{ r.start, r.end, size }) catch unreachable);
                resp.writeHeader("accept-ranges", "bytes");
                body_offset = offset + r.start;
                body_len = r.end - r.start + 1;
            },
            .unsatisfiable => {
                let crbuf: [64]u8 = undefined;
                resp.writeHeader("content-range", std.fmt.bufPrint(&crbuf, "bytes */{d}", .{size}) catch unreachable);
                resp.writeHeader("accept-ranges", "bytes");
                resp.end("", _.shouldClose(resp));
                return;
            },
            .none => {
                if (file_type == .file) {
                    body_offset = offset;
                    body_len = size;
                } else {
                    body_offset = 0;
                    body_len = null;
                }
            },
        }

        if (len := body_len) {
            if (!resp.state().hasWrittenContentLengthHeader()) {
                resp.writeHeaderInt("content-length", len);
                resp.markWroteContentLengthHeader();
            }
        }
        if (method == .HEAD) {
            resp.endWithoutBody(_.shouldClose(resp));
            return;
        }
        if (body_len != null && body_len.? == 0) {
            resp.end("", _.shouldClose(resp));
            return;
        }

        fd_guard.armed = false;
        FileResponseStream.start(.{
            .fd = fd,
            .auto_close = true,
            .resp = resp,
            .vm = _.server.?.vm(),
            .file_type = file_type,
            .pollable = pollable,
            .offset = body_offset,
            .length = body_len,
            .idle_timeout = _.server.?.config().idleTimeout,
            .close_connection = _.connection_close,
            .ctx = _,
            .on_complete = onStreamComplete,
            .on_error = onStreamError,
        });
    }

    static fn onStreamComplete(ctx: *!, resp: AnyResponse) {
        const route: *FileRoute = unsafe { @ptrCast(@alignCast(ctx)) };
        route.onResponseComplete(resp);
    }

    static fn onStreamError(ctx: *!, resp: AnyResponse, _: bun.sys.Error) {
        const route: *FileRoute = unsafe { @ptrCast(@alignCast(ctx)) };
        route.onResponseComplete(resp);
    }

    fn onResponseComplete(*_, resp: AnyResponse) {
        resp.clearAborted();
        resp.clearOnWritable();
        resp.clearTimeout();
        if (server := _.server) server.onStaticRequestComplete();
        _.deref();
    }

    const RefCount = bun.ptr.RefCount(@This(), "ref_count", deinit, .{});
    pub const ref = RefCount.ref;
    pub const deref = RefCount.deref;
}
