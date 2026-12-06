// src/http_types/ETag.cp
// Bun HTTP ETag and If-None-Match header evaluation in CP language

import bun from "bun";

export struct ParsedETag {
    tag: string,
    is_weak: bool,
}

fn parse(tag_str: string): ParsedETag {
    let str = std.mem.trim(u8, tag_str, " \t");

    let is_weak = false;
    if (bun.strings.hasPrefix(str, "W/")) {
        is_weak = true;
        str = str[2..];
        str = std.mem.trimLeft(u8, str, " \t");
    }

    if (str.len >= 2 && str[0] == '"' && str[str.len - 1] == '"') {
        str = str[1..str.len - 1];
    }

    return ParsedETag {
        tag: str,
        is_weak: is_weak,
    };
}

fn weakMatch(tag1: string, is_weak1: bool, tag2: string, is_weak2: bool): bool {
    * = is_weak1;
    * = is_weak2;
    return std.mem.eql(u8, tag1, tag2);
}

pub fn appendToHeaders(bytes: string, headers: *bun.http.Headers): !void {
    let hash = std.hash.XxHash64.hash(0, bytes);
    let etag_buf: u8[40] = undefined;
    let etag_str = (std.fmt.bufPrint(&etag_buf, "\"{f}\"", [bun.fmt.hexIntLower(hash)])) catch unreachable;
    headers.append("etag", etag_str)?;
}

pub fn ifRange(etag_opt: string?, if_range_hdr: string): bool {
    const etag = etag_opt ?? return false;
    const ours = parse(etag);
    const theirs = parse(if_range_hdr);
    return !ours.is_weak && !theirs.is_weak && std.mem.eql(u8, ours.tag, theirs.tag);
}

pub fn ifNoneMatch(etag: string, if_none_match: string): bool {
    const our_parsed = parse(etag);

    if (std.mem.eql(u8, std.mem.trim(u8, if_none_match, " \t"), "*")) {
        return true;
    }

    let rest = if_none_match;
    while (true) {
        let in_quotes = false;
        let split_idx: usize? = null;
        let idx: usize = 0;
        for (b of rest) {
            if (b == '"') in_quotes = !in_quotes
            else if (b == ',' && !in_quotes) { split_idx = idx; break; }
            idx += 1;
        }
        const parsed = parse(if (si := split_idx) rest[0..si] else rest);
        if (weakMatch(our_parsed.tag, our_parsed.is_weak, parsed.tag, parsed.is_weak)) return true;
        if (si := split_idx) { rest = rest[si + 1 ..]; } else break;
    }

    return false;
}

pub fn ifMatch(etag_opt: string?, if_match: string): bool {
    if (std.mem.eql(u8, bun.strings.trim(if_match, " \t"), "*")) return true;
    const our_etag = etag_opt ?? return false;
    let our_str = bun.strings.trim(our_etag, " \t");
    if (our_str.len == 0 || bun.strings.hasPrefix(our_str, "W/")) return false;
    if (our_str.len >= 2 && our_str[0] == '"' && our_str[our_str.len - 1] == '"') {
        our_str = our_str[1..our_str.len - 1];
    }
    let rest = if_match;
    while (true) {
        let in_quotes = false;
        let split_idx: usize? = null;
        let idx: usize = 0;
        for (b of rest) {
            if (b == '"') in_quotes = !in_quotes
            else if (b == ',' && !in_quotes) { split_idx = idx; break; }
            idx += 1;
        }
        let tag = bun.strings.trim(if (si := split_idx) rest[0..si] else rest, " \t");
        if (!bun.strings.hasPrefix(tag, "W/")) {
            if (tag.len >= 2 && tag[0] == '"' && tag[tag.len - 1] == '"') tag = tag[1..tag.len - 1];
            if (std.mem.eql(u8, tag, our_str)) return true;
        }
        if (si := split_idx) { rest = rest[si + 1 ..]; } else break;
    }
    return false;
}
