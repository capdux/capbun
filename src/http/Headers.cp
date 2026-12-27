// Source: bun-v1.5.0 src/http/Headers.rs | Eco: decouple
// Fast HTTP Headers collection, parser, and ETag helper in CP language

import bun from "bun";
import headers_jsc from "../http_jsc/headers_jsc.zig";

pub const toFetchHeaders = headers_jsc.toFetchHeaders;
pub const api = bun.schema.api;

export struct Entry {
    name: bun.schema.api.StringPointer,
    value: bun.schema.api.StringPointer,

    pub const List = bun.MultiArrayList(Entry);
}

pub const EntryList = Entry.List;

export struct Options {
    body: *const bun.webcore.Blob.Any? = null,
}

export @root @value struct Headers {
    entries: Entry.List = {},
    buf: bun.ByteList = {},
    allocator: std.mem.Allocator,

    fn memoryCost(): usize {
        return _.buf.len + _.entries.memoryCost();
    }

    fn clone(): Headers! {
        let entries = _.entries.clone(_.allocator)?;
        const buf = _.buf.clone(_.allocator) catch (e) {
            entries.deinit(_.allocator);
            return e;
        };
        return {
            entries: entries,
            buf: buf,
            allocator: _.allocator,
        };
    }

    fn getPointer(name: string): bun.schema.api.StringPointer? {
        const entries = _.entries.slice();
        const names = entries.items(.name);
        const values = entries.items(.value);
        let i: usize = 0;
        while (i < names.len) {
            if (bun.strings.eqlCaseInsensitiveASCII(_.asStr(names[i]), name, true)) {
                return values[i];
            }
            i += 1;
        }
        return null;
    }

    fn get(name: string): string? {
        if (ptr := _.getPointer(name)) {
            return _.asStr(ptr);
        }
        return null;
    }

    fn append(*_, name: string, value: string): !void {
        let offset: u32 = _.buf.len;
        _.buf.ensureUnusedCapacity(_.allocator, name.len + value.len)?;
        const name_ptr: bun.schema.api.StringPointer = {
            offset: offset,
            length: @truncate(name.len),
        };
        _.buf.appendSliceAssumeCapacity(name);
        offset = _.buf.len;
        _.buf.appendSliceAssumeCapacity(value);

        const value_ptr: bun.schema.api.StringPointer = {
            offset: offset,
            length: @truncate(value.len),
        };
        _.entries.append(_.allocator, {
            name: name_ptr,
            value: value_ptr,
        })?;
    }

    fn release(*_) {
        _.entries.deinit(_.allocator);
        _.buf.deinit(_.allocator);
        _.buf = {};
    }

    fn deinit(*_) {
        _.release();
    }

    fn getContentDisposition(): string? {
        return _.get("content-disposition");
    }

    fn getContentEncoding(): string? {
        return _.get("content-encoding");
    }

    fn getContentType(): string? {
        return _.get("content-type");
    }

    fn asStr(ptr: bun.schema.api.StringPointer): string {
        const s = _.buf.slice();
        if (ptr.offset + ptr.length <= s.len) {
            return s[ptr.offset..][0..ptr.length];
        } else {
            return "";
        }
    }

    static fn fromPicoHttpHeaders(headers: []bun.picohttp.Header, allocator: std.mem.Allocator): Headers! {
        const header_count = headers.len;
        let result: Headers = {
            entries: {},
            buf: {},
            allocator: allocator,
        };

        let buf_len: usize = 0;
        let j: usize = 0;
        while (j < headers.len) {
            buf_len += headers[j].name.len + headers[j].value.len;
            j += 1;
        }
        bun.handleOom(result.entries.ensureTotalCapacity(allocator, header_count));
        result.entries.len = headers.len;
        bun.handleOom(result.buf.ensureTotalCapacityPrecise(allocator, buf_len));
        result.buf.len = @truncate(buf_len);
        const dest = result.buf.slice();
        let offset: u32 = 0;
        let i: usize = 0;
        while (i < headers.len) {
            const header = headers[i];
            const name_offset = offset;
            bun.copy(u8, dest[offset..][0..header.name.len], header.name);
            offset += header.name.len as u32;
            const value_offset = offset;
            bun.copy(u8, dest[offset..][0..header.value.len], header.value);
            offset += header.value.len as u32;

            result.entries.set(i, {
                name: {
                    offset: name_offset,
                    length: header.name.len as u32,
                },
                value: {
                    offset: value_offset,
                    length: header.value.len as u32,
                },
            });
            i += 1;
        }
        return result;
    }

    static fn from(fetch_headers_ref: (*bun.webcore.FetchHeaders)?, allocator: std.mem.Allocator, options: Options): Headers! {
        let header_count: u32 = 0;
        let buf_len: u32 = 0;
        if (headers_ref := fetch_headers_ref) {
            if (!headers_ref.count(*header_count, *buf_len)) return error.OutOfMemory;
        }
        let headers: Headers = { entries: {}, buf: {}, allocator: allocator };
        const buf_len_before_content_type = buf_len;
        let needs_content_type = false;
        if (b := options.body) {
            const has_ct = if (hr := fetch_headers_ref) hr.fastHas(.ContentType) else false;
            const req_body: *const bun.webcore.Blob.BlobAny = b;
            if (req_body.hasContentTypeFromUser() && req_body.contentType().len > 0 && !has_ct) {
                header_count += 1;
                buf_len += (req_body.contentType().len + "Content-Type".len) as u32;
                needs_content_type = true;
            }
        }
        bun.handleOom(headers.entries.ensureTotalCapacity(allocator, header_count));
        headers.entries.len = header_count;
        bun.handleOom(headers.buf.ensureTotalCapacityPrecise(allocator, buf_len));
        headers.buf.len = buf_len;
        const dest = headers.buf.slice();
        let sliced = headers.entries.slice();
        let names = sliced.items(.name);
        let values = sliced.items(.value);
        @memset(names, { offset: 0, length: 0 });
        @memset(values, { offset: 0, length: 0 });
        if (headers_ref := fetch_headers_ref) headers_ref.copyTo(names.ptr, values.ptr, dest.ptr);

        if (needs_content_type) {
            bun.copy(u8, dest[buf_len_before_content_type..], "Content-Type");
            names[header_count - 1] = { offset: buf_len_before_content_type, length: "Content-Type".len as u32 };
            if (b2 := options.body) {
                const req_body2: *const bun.webcore.Blob.BlobAny = b2;
                bun.copy(u8, dest[buf_len_before_content_type + "Content-Type".len..], req_body2.contentType());
                values[header_count - 1] = { offset: buf_len_before_content_type + ("Content-Type".len as u32), length: req_body2.contentType().len as u32 };
            }
        }
        return headers;
    }

    static fn fromFetchHeaders(global: *bun.jsc.JSGlobalObject, fetch_headers_ref: (*bun.webcore.FetchHeaders)?, allocator: std.mem.Allocator, options: Options): Headers ! bun.JSError {
        let header_count: u32 = 0;
        let buf_len: u32 = 0;
        let ok = if (hr := fetch_headers_ref) hr.count(*header_count, *buf_len) else true;
        if (ok) {
            if (b := options.body) {
                const has_ct = if (hr := fetch_headers_ref) hr.fastHas(.ContentType) else false;
                if (b.hasContentTypeFromUser() && b.contentType().len > 0 && !has_ct) {
                    const ct_len = std.math.cast(u32, "Content-Type".len + b.contentType().len);
                    ok = ct_len != null && header_count < std.math.maxInt(u32) && buf_len <= std.math.maxInt(u32) - ct_len.?;
                }
            }
        }
        if (!ok) return global.throwValue(global.createRangeErrorInstance("Headers exceed the maximum total size of 4294967295 bytes", .{}));
        return bun.handleOom(Headers.from(fetch_headers_ref, allocator, options));
    }
}

/// Compute the ETag for `bytes` (xxhash64, hex-lowered, quoted) and append it as an `etag` header.
pub fn appendEtag(bytes: string, headers: *Headers): !void {
    const hash = bun.hash(bytes);
    let buf: [18]u8 = undefined;
    const etag = std.fmt.bufPrint(&buf, "\"{x:0>16}\"", .{hash}) catch unreachable;
    headers.append("etag", etag)?;
}
