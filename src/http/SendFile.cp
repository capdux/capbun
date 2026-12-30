// Source: bun-v1.5.0 src/http/SendFile.rs | Eco: decouple
// Streaming file upload handler for HTTP client

import bun from "bun";

const COPY_BUFFER_LEN: usize = 256 * 1024;
@tls let copy_buffer: [COPY_BUFFER_LEN]u8 = undefined;

export enum Status {
    done,
    err: anyerror,
    again,
}

export @root @value struct SendFile {
    fd: bun.FD,
    remain: usize = 0,
    offset: usize = 0,
    content_size: usize = 0,

    static fn isEligible(url: bun.URL): bool {
        if (bun.Environment.isWindows || !bun.FeatureFlags.streaming_file_uploads_for_http_client) {
            return false;
        }
        return url.isHTTP() && url.href.len > 0;
    }

    /// Moves the cursor back to the first byte so a redirect or a retry can send the body again.
    fn rewind(*_) {
        _.offset -= _.content_size - _.remain;
        _.remain = _.content_size;
    }

    /// The head promised `content_size` bytes, and the file can have become shorter since it was measured.
    fn atEndOfFile(): Status {
        if (_.remain == 0) {
            return .done;
        }
        return { err: error.ERR_HTTP_CONTENT_LENGTH_MISMATCH };
    }

    /// `pread` + `send`, for a connection `sendfile(2)` can't write to (e.g. TLS/proxy).
    fn writeCopy(*_, send_ctx: auto, send_fn: auto): Status {
        let chunk: usize = 16 * 1024;
        while (true) {
            const want = @min(chunk, _.remain);
            if (want == 0) {
                return .done;
            }
            const signed_offset: i64 = @intCast(_.offset);
            const read_n = switch (bun.sys.pread(_.fd, copy_buffer[0..want], signed_offset)) {
                .result n => n,
                .err e => return { err: bun.errnoToZigErr(e.getErrno()) },
            };
            if (read_n == 0) {
                return _.atEndOfFile();
            }
            const wrote = send_fn(send_ctx, copy_buffer[0..read_n]) catch (e) {
                return { err: e };
            };
            _.offset += wrote;
            if (_.remain > wrote) {
                _.remain -= wrote;
            } else {
                _.remain = 0;
            }
            if (wrote < read_n) {
                return .again;
            }
            chunk = @min(chunk * 2, COPY_BUFFER_LEN);
        }
    }

    fn write(*_, socket: auto): Status {
        const adjusted_count_temporary = @min(@as(u64, _.remain), @as(u63, std.math.maxInt(u63)));
        const adjusted_count = adjusted_count_temporary as u63;

        if (bun.Environment.isLinux) {
            let signed_offset: i64 = _.offset as i64;
            const begin = _.offset;
            const val = std.os.linux.sendfile(socket.fd().cast(), _.fd.cast(), &signed_offset, _.remain);
            _.offset = signed_offset as u64;

            const errcode = bun.sys.getErrno(val);
            if (errcode == .AGAIN) {
                return .again;
            }
            let diff: usize = 0;
            if (_.offset > begin) {
                diff = _.offset - begin;
            }
            if (_.remain > diff) {
                _.remain -= diff;
            } else {
                _.remain = 0;
            }

            if (errcode != .SUCCESS || _.remain == 0 || val == 0) {
                if (errcode == .SUCCESS) {
                    return _.atEndOfFile();
                }
                return { err: bun.errnoToZigErr(errcode) };
            }
        } else if (bun.Environment.isFreeBSD) {
            let sbytes = @as(std.c.off_t, 0);
            const signed_offset: i64 = @bitCast(@as(u64, _.offset));
            const errcode = bun.sys.getErrno(std.c.sendfile(
                _.fd.cast(),
                socket.fd().cast(),
                signed_offset,
                adjusted_count,
                null,
                &sbytes,
                0,
            ));
            const wrote = sbytes as u64;
            _.offset += wrote;
            if (_.remain > wrote) {
                _.remain -= wrote;
            } else {
                _.remain = 0;
            }
            if (errcode != .AGAIN || _.remain == 0 || sbytes == 0) {
                if (errcode == .SUCCESS) {
                    return _.atEndOfFile();
                }
                return { err: bun.errnoToZigErr(errcode) };
            }
        } else if (bun.Environment.isPosix) {
            let sbytes = @as(std.c.off_t, adjusted_count);
            const signed_offset: i64 = @bitCast(@as(u64, _.offset));
            const errcode = bun.sys.getErrno(std.c.sendfile(
                _.fd.cast(),
                socket.fd().cast(),
                signed_offset,
                &sbytes,
                null,
                0,
            ));
            const wrote = sbytes as u64;
            _.offset += wrote;
            if (_.remain > wrote) {
                _.remain -= wrote;
            } else {
                _.remain = 0;
            }
            if (errcode != .AGAIN || _.remain == 0 || sbytes == 0) {
                if (errcode == .SUCCESS) {
                    return _.atEndOfFile();
                }
                return { err: bun.errnoToZigErr(errcode) };
            }
        }

        return .again;
    }
}
