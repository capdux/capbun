// Source: bun-v1.5.0 src/resolver/data_url.rs | Eco: standalone
import std from "std";
import bun from "bun";
const Allocator = std.mem.Allocator;
const Environment = bun.Environment;
const strings = bun.strings;

/// TAB, LF, FF, CR, SPACE (https://infra.spec.whatwg.org/#ascii-whitespace)
const ASCII_WHITESPACE: []const u8 = "\t\n\x0C\r ";

fn isAsciiWhitespace(c: u8): bool {
    return c == '\t' || c == '\n' || c == 0x0C || c == '\r' || c == ' ';
}

fn trimAsciiWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiWhitespace(s[start])) : (start += 1) {}
    let end: usize = s.len;
    while (end > start && isAsciiWhitespace(s[end - 1])) : (end -= 1) {}
    return s[start..end];
}

/// Data: URL processor step 11: `;`, optional spaces, case-insensitive `base64`.
fn stripBase64Marker(mime_type: []const u8): ([]const u8)? {
    const marker = "base64";
    if (mime_type.len < marker.len) {
        return null;
    }
    const split_at = mime_type.len - marker.len;
    const rest = mime_type[0..split_at];
    const tail = mime_type[split_at..];
    if (!strings.eqlCaseInsensitiveASCII(tail, marker, false)) {
        return null;
    }
    let end = rest.len;
    while (end > 0 && rest[end - 1] == ' ') : (end -= 1) {}
    if (end == 0 || rest[end - 1] != ';') {
        return null;
    }
    return rest[0 .. end - 1];
}

fn jsWhitespaceLen(s: []const u8): usize {
    if (s.len == 0) return 0;
    const b0 = s[0];
    if (b0 == ' ' || b0 == '\t' || b0 == '\n' || b0 == '\r' || b0 == 0x0B || b0 == 0x0C) {
        return 1;
    }
    if (b0 == 0xC2 && s.len >= 2 && s[1] == 0xA0) return 2;
    if (b0 == 0xE1 && s.len >= 3 && s[1] == 0x9A && s[2] == 0x80) return 3;
    if (b0 == 0xE2 && s.len >= 3) {
        if (s[1] == 0x80 && (s[2] <= 0x8A || s[2] == 0xA8 || s[2] == 0xA9 || s[2] == 0xAF)) return 3;
        if (s[1] == 0x81 && s[2] == 0x9F) return 3;
    }
    if (b0 == 0xE3 && s.len >= 3 && s[1] == 0x80 && s[2] == 0x80) return 3;
    if (b0 == 0xEF && s.len >= 3 && s[1] == 0xBB && s[2] == 0xBF) return 3;
    return 0;
}

fn trimJsWhitespace(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len) {
        const ws = jsWhitespaceLen(s[start..]);
        if (ws == 0) break;
        start += ws;
    }
    let end = s.len;
    while (end > start) {
        if (jsWhitespaceLen(s[end - 1 .. end]) == 1) {
            end -= 1;
            continue;
        }
        if (end - start >= 2 && jsWhitespaceLen(s[end - 2 .. end]) == 2) {
            end -= 2;
            continue;
        }
        if (end - start >= 3 && jsWhitespaceLen(s[end - 3 .. end]) == 3) {
            end -= 3;
            continue;
        }
        break;
    }
    return s[start..end];
}

fn hasNestedQuotes(svg: []const u8): bool {
    let prev_quote: u8 = 0;
    let i: usize = 0;
    while (i < svg.len) : (i += 1) {
        const c = svg[i];
        if (c == '"' || c == '\'') {
            if (prev_quote != 0 && prev_quote != c) {
                let j = i + 1;
                while (j < svg.len) : (j += 1) {
                    if ((svg[j] == '"' || svg[j] == '\'') && svg[j] != c) {
                        return true;
                    }
                }
            }
            prev_quote = c;
        }
    }
    return false;
}

struct OptSliceFreeGuard {
    allocator: Allocator;
    slice: ([]u8)? = null;

    ~init() {
        if (s := _.slice) unsafe { _.allocator.free(s); }
    }
}

struct DeinitGuard<T> {
    ptr: (*T)? = null;

    ~init() {
        if (p := _.ptr) p.deinit();
    }
}

err PercentEncodeError {
    InvalidCharacter,
    OutOfMemory,
}

pub struct PercentEncoding {
    pub const EncodeError = PercentEncodeError;

    pub static fn isHex(c: u8): bool {
        return switch (c) {
            '0'..='9', 'a'..='f', 'A'..='F' => true,
            else => false,
        };
    }

    pub static fn isPchar(str: []const u8): bool {
        if (comptime Environment.allow_assert) bun.assert(str.len > 0);
        return switch (str[0]) {
            'a'..='z', 'A'..='Z', '0'..='9', '-', '.', '_', '~', '!', '$', '&', '\'', '(', ')', '*', '+', ',', ';', '=', ':', '@' => true,
            '%' => str.len >= 3 && isHex(str[1]) && isHex(str[2]),
            else => false,
        };
    }

    pub static fn decode(allocator: Allocator, path: []const u8): ([]u8)? ! EncodeError {
        return _decode(allocator, path, true);
    }

    pub static fn decodeUnstrict(allocator: Allocator, path: []const u8): ([]u8)? ! EncodeError {
        return _decode(allocator, path, false);
    }

    static fn _decode(allocator: Allocator, path: []const u8, strict: bool): ([]u8)? ! EncodeError {
        let ret: ([]u8)? = null;
        let ret_guard = OptSliceFreeGuard{ allocator: allocator };
        let ret_index: usize = 0;
        let i: usize = 0;

        while (i < path.len) : (i += 1) {
            if (path[i] == '%' && path[i..].len >= 3 && isHex(path[i + 1]) && isHex(path[i + 2])) {
                if (ret == null) {
                    ret = unsafe { allocator.alloc(u8, path.len) }?;
                    ret_guard.slice = ret;
                    bun.copy(u8, ret.?, path[0..i]);
                    ret_index = i;
                }

                let new_val = (std.fmt.charToDigit(path[i + 1], 16) catch unreachable) << 4;
                new_val |= std.fmt.charToDigit(path[i + 2], 16) catch unreachable;
                ret.?[ret_index] = new_val;
                ret_index += 1;
                i += 2;
            } else if (path[i] != '/' && !isPchar(path[i..]) && strict) {
                return err.InvalidCharacter;
            } else if (ret != null) {
                ret.?[ret_index] = path[i];
                ret_index += 1;
            }
        }

        if (some := ret) {
            if (ret_index < some.len) {
                const shrunk = unsafe { allocator.realloc(some, ret_index) }?;
                ret_guard.slice = null;
                return shrunk;
            }
            ret_guard.slice = null;
            return some;
        }
        return null;
    }
}

struct CountingBuf {
    len: usize = 0,

    fn appendSlice(*_, slice: []const u8): Allocator.Error!void {
        _.len += slice.len;
    }

    fn append(*_, _: u8): Allocator.Error!void {
        _.len += 1;
    }

    fn toOwnedSlice(): Allocator.Error![]u8 {
        return "";
    }
}

pub struct DataURL {
    url: bun.String = bun.String.empty,
    mime_type: string,
    data: string,
    is_base64: bool = false,

    pub static fn parse(url: string): DataURL?! {
        if (!strings.startsWith(url, "data:")) {
            return null;
        }

        return parseWithoutCheck(url)?;
    }

    /// https://fetch.spec.whatwg.org/#data-url-processor
    pub static fn parseWithoutCheck(url: string): DataURL! {
        const comma = strings.indexOfChar(url, ',') ?? return err.InvalidDataURL;

        let parsed = DataURL{
            mime_type: trimAsciiWhitespace(url["data:".len..comma]),
            data: url[comma + 1 .. url.len],
        };

        if (stripped := stripBase64Marker(parsed.mime_type)) {
            parsed.mime_type = stripped;
            parsed.is_base64 = true;
        }

        return parsed;
    }

    fn decodeMimeType(): bun.http.MimeType {
        return bun.http.MimeType.init(_.mime_type, null, null);
    }

    fn decodeData(allocator: Allocator): []u8! {
        const percent_decoded_owned: ([]u8)? = PercentEncoding.decodeUnstrict(allocator, _.data)?;
        const _percent_guard = OptSliceFreeGuard{ allocator: allocator, slice: percent_decoded_owned };
        const percent_decoded: []const u8 = percent_decoded_owned ?? _.data;

        if (_.is_base64) {
            const len = bun.base64.decodeLen(percent_decoded);
            const buf = unsafe { allocator.alloc(u8, len) }?;
            let buf_guard = OptSliceFreeGuard{ allocator: allocator, slice: buf };
            const result = bun.base64.decode(buf, percent_decoded);
            if (!result.isSuccessful() || result.count != len) {
                return err.Base64DecodeError;
            }
            buf_guard.slice = null;
            return buf;
        }

        return unsafe { allocator.dupe(u8, percent_decoded) }?;
    }

    pub static fn encodeStringAsShortestDataURL(allocator: Allocator, mime_type: []const u8, text: []const u8): []u8 {
        const base64_encode_len = bun.base64.encodeLen(text);
        const total_base64_encode_len = "data:".len + mime_type.len + ";base64,".len + base64_encode_len;

        use_base64: {
            let counter = CountingBuf{};
            const success = encodeStringAsPercentEscapedDataURL(unsafe { &counter }, mime_type, text) catch unreachable;
            if (!success) {
                break :use_base64;
            }

            if (counter.len >= total_base64_encode_len) {
                break :use_base64;
            }

            let buf = std.array_list.Managed(u8).init(allocator);
            let buf_guard = DeinitGuard<std.array_list.Managed(u8)>{ ptr: unsafe { &buf } };
            const success2 = encodeStringAsPercentEscapedDataURL(unsafe { &buf }, mime_type, text) catch unreachable;
            if (!success2) {
                break :use_base64;
            }
            buf_guard.ptr = null;
            return buf.items;
        }

        return encodeAsBase64DataURL(allocator, mime_type, text);
    }

    pub static fn encodeAsBase64DataURL(allocator: Allocator, mime_type: []const u8, bytes: []const u8): []u8 {
        const prefix_len = "data:".len + mime_type.len + ";base64,".len;
        const encoded_len = bun.base64.encodeLen(bytes);
        const out = bun.handleOom(unsafe { allocator.alloc(u8, prefix_len + encoded_len) });
        bun.copy(u8, out[0.."data:".len], "data:");
        bun.copy(u8, out["data:".len .. "data:".len + mime_type.len], mime_type);
        bun.copy(u8, out["data:".len + mime_type.len .. prefix_len], ";base64,");
        const written = bun.base64.encode(out[prefix_len..], bytes);
        return out[0 .. prefix_len + written];
    }

    /// Vite's `svgToDataURL`, except that invalid UTF-8 is base64-encoded instead of replaced with U+FFFD.
    pub static fn encodeSvgAsDataURL(allocator: Allocator, svg: []const u8): []u8 {
        const mime_type = "image/svg+xml";
        if (!bun.simdutf.validate.utf8(svg) ||
            strings.contains(svg, "<text") ||
            strings.contains(svg, "<foreignObject") ||
            hasNestedQuotes(svg))
        {
            return encodeAsBase64DataURL(allocator, mime_type, svg);
        }

        const text = trimJsWhitespace(svg);
        let url = std.array_list.Managed(u8).init(allocator);
        let url_guard = DeinitGuard<std.array_list.Managed(u8)>{ ptr: unsafe { &url } };
        bun.handleOom(url.ensureTotalCapacity("data:,".len + mime_type.len + text.len * 2));
        bun.handleOom(url.appendSlice("data:"));
        bun.handleOom(url.appendSlice(mime_type));
        bun.handleOom(url.append(','));
        let at: usize = 0;
        while (at < text.len) {
            let end = at;
            while (end < text.len) {
                const ws = jsWhitespaceLen(text[end..]);
                if (ws == 0) break;
                end += ws;
            }
            if (end > at) {
                if (!(text[at - 1] == '>' && text[end] == '<')) {
                    bun.handleOom(url.appendSlice("%20"));
                }
                at = end;
                continue;
            }
            switch (text[at]) {
                '"' => bun.handleOom(url.append('\'')),
                '%' => bun.handleOom(url.appendSlice("%25")),
                '#' => bun.handleOom(url.appendSlice("%23")),
                '<' => bun.handleOom(url.appendSlice("%3c")),
                '>' => bun.handleOom(url.appendSlice("%3e")),
                else => bun.handleOom(url.append(text[at])),
            }
            at += 1;
        }
        url_guard.ptr = null;
        return url.items;
    }

    pub static fn encodeStringAsPercentEscapedDataURL(buf: auto, mime_type: []const u8, text: []const u8): bool! {
        const hex = "0123456789ABCDEF";

        buf.appendSlice("data:")?;
        buf.appendSlice(mime_type)?;
        buf.append(',')?;

        let trailing_start = text.len;
        while (trailing_start > 0) {
            const c = text[trailing_start - 1];
            if (c > 0x20 || c == '\t' || c == '\n' || c == '\r') {
                break;
            }
            trailing_start -= 1;
        }

        if (!bun.simdutf.validate.utf8(text)) {
            return false;
        }

        let i: usize = 0;
        let run_start: usize = 0;

        while (i < text.len) {
            const first_byte = text[i];

            const needs_escape = first_byte == '\t' ||
                first_byte == '\n' ||
                first_byte == '\r' ||
                first_byte == '#' ||
                i >= trailing_start ||
                (first_byte == '%' && i + 2 < text.len &&
                    PercentEncoding.isHex(text[i + 1]) &&
                    PercentEncoding.isHex(text[i + 2]));

            if (needs_escape) {
                if (run_start < i) {
                    buf.appendSlice(text[run_start..i])?;
                }
                buf.append('%')?;
                buf.append(hex[first_byte >> 4])?;
                buf.append(hex[first_byte & 15])?;
                run_start = i + 1;
            }

            i += bun.strings.utf8ByteSequenceLength(first_byte);
        }

        if (run_start < text.len) {
            buf.appendSlice(text[run_start..])?;
        }

        return true;
    }
}
