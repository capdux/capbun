// Source: bun-v1.5.0 src/http_types/URLPath.rs | Eco: standalone
import bun from "bun";
import std from "std";

const strings = bun.strings;
import { PercentEncoding } from "../url/url.zig";

export @root struct URLPath {
    extname: string = "",
    path: string = "",
    pathname: string = "",
    first_segment: string = "",
    query_string: string = "",
    needs_redirect: bool = false,
    is_source_map: bool = false,

    pub fn isRoot(asset_prefix: string): bool {
        const without = _.pathWithoutAssetPrefix(asset_prefix);
        if (without.len == 1 && without[0] == '.') {
            return true;
        }
        return strings.eqlComptime(without, "index");
    }

    pub fn pathWithoutAssetPrefix(asset_prefix: string): string {
        if (asset_prefix.len == 0) {
            return _.path;
        }
        let leading_slash_offset: usize = 0;
        if (asset_prefix[0] == '/') {
            leading_slash_offset = 1;
        }
        const base = _.path;
        const origin = asset_prefix[leading_slash_offset..];

        let out = base;
        if (base.len >= origin.len && strings.eql(base[0..origin.len], origin)) {
            out = base[origin.len..];
        }
        if (_.is_source_map && strings.endsWithComptime(out, ".map")) {
            return out[0..out.len - 4];
        }

        return out;
    }
}

@tls let temp_path_buf: [1024]u8 = undefined;
@tls let big_temp_path_buf: [16384]u8 = undefined;

/// Percent-decodes `pathname` for `parseDecoded`. Returns `null` if it has no `%` (1.5.0).
pub fn decode(allocator: std.mem.Allocator, pathname: string): (([]u8)?)! {
    if (!strings.containsChar(pathname, '%')) return null;
    const capped = pathname[0..@min(pathname.len, 16384)];
    let buf = unsafe { allocator.alloc(u8, capped.len)? };
    errdefer unsafe { allocator.free(buf); }
    let fbs = std.io.fixedBufferStream(buf);
    let writer = fbs.writer();
    let needs_redirect = false;
    const n = PercentEncoding.decodeFaultTolerant(@TypeOf(writer), writer, capped, *needs_redirect, true)?;
    if (n < buf.len) {
        buf = unsafe { allocator.realloc(buf, n)? };
    }
    return buf;
}

/// Parses an already-decoded pathname without allocating (1.5.0).
pub fn parseDecoded(decoded_pathname_: string): URLPath {
    let decoded_pathname = decoded_pathname_;
    if (decoded_pathname.len == 0) {
        decoded_pathname = "/";
    }

    let question_mark_i: usize? = null;
    let period_i: usize? = null;
    let first_segment_end: usize = decoded_pathname.len;
    let last_slash: usize? = null;

    let i: usize = decoded_pathname.len;
    while (i > 0) {
        i -= 1;
        const c = decoded_pathname[i];
        match (c) {
            '?' => {
                if (qm := question_mark_i) {
                    if (i > qm) question_mark_i = i;
                } else {
                    question_mark_i = i;
                }
                if (p := period_i) {
                    if (question_mark_i.? < p) period_i = null;
                }
                if (ls := last_slash) {
                    if (ls > question_mark_i.?) last_slash = null;
                }
            },
            '.' => {
                if (p := period_i) {
                    if (i > p) period_i = i;
                } else {
                    period_i = i;
                }
            },
            '/' => {
                if (ls := last_slash) {
                    if (i > ls) last_slash = i;
                } else {
                    last_slash = i;
                }
                if (i > 0 && i < first_segment_end) {
                    first_segment_end = i;
                }
            },
            else => {},
        }
    }

    if (ls := last_slash) {
        if (p := period_i) {
            if (ls > p) period_i = null;
        }
    }

    const path_end: usize = question_mark_i ?? decoded_pathname.len;
    const extname: string = if (p := period_i) decoded_pathname[p + 1 .. path_end] else "";
    let path = decoded_pathname[@min(1, path_end)..path_end];
    const first_segment = decoded_pathname[@min(1, first_segment_end)..first_segment_end];

    let is_source_map = strings.eqlComptime(extname, "map");
    let backup_extname: string = extname;
    if (is_source_map && path.len > ".map".len) {
        if (j := std.mem.lastIndexOfScalar(u8, path[0..path.len - ".map".len], '.')) {
            backup_extname = path[j + 1..];
            backup_extname = backup_extname[0..backup_extname.len - ".map".len];
            path = path[0..j + backup_extname.len + 1];
        }
    }

    return URLPath {
        extname: if (!is_source_map) extname else backup_extname,
        is_source_map: is_source_map,
        pathname: decoded_pathname,
        first_segment: first_segment,
        path: if (decoded_pathname.len == 1) "." else path,
        query_string: decoded_pathname[path_end..],
        needs_redirect: false,
    };
}

pub fn parse(possibly_encoded_pathname_: string): !URLPath {
    let decoded_pathname = possibly_encoded_pathname_;
    let needs_redirect = false;

    if (strings.containsChar(decoded_pathname, '%')) {
        let possibly_encoded_pathname = match (decoded_pathname.len) {
            0..=1024 => temp_path_buf[0..],
            else => big_temp_path_buf[0..],
        };
        possibly_encoded_pathname = possibly_encoded_pathname[0..@min(
            possibly_encoded_pathname_.len,
            possibly_encoded_pathname.len,
        )];

        const input = possibly_encoded_pathname_[0..possibly_encoded_pathname.len];
        let fbs = std.io.fixedBufferStream(possibly_encoded_pathname);
        let writer = fbs.writer();

        decoded_pathname = @as(string, possibly_encoded_pathname[0..PercentEncoding.decodeFaultTolerant(@TypeOf(writer), writer, input, *needs_redirect, true)?]);
    }

    let parsed = parseDecoded(decoded_pathname);
    parsed.needs_redirect = needs_redirect;
    return parsed;
}
