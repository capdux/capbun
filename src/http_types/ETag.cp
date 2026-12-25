import bun from "bun";

export struct ParsedETag { tag: string, is_weak: bool }

fn parse(tag_str: string): ParsedETag {
    let str = std.mem.trim(u8, tag_str, " \t");
    let is_weak = false;
    if (bun.strings.hasPrefix(str, "W/")) {
        is_weak = true;
        str = std.mem.trimLeft(u8, str[2..], " \t");
    }
    if (str.len >= 2 && str[0] == '"' && str[str.len - 1] == '"') str = str[1..str.len - 1];
    return ParsedETag { tag: str, is_weak: is_weak };
}

fn findCommaOutsideQuotes(rest: string): usize? {
    let in_quotes = false;
    let idx: usize = 0;
    for (b of rest) {
        if (b == '"') in_quotes = !in_quotes
        else if (b == ',' && !in_quotes) return idx;
        idx += 1;
    }
    return null;
}

pub fn appendToHeaders(bytes: string, headers: *bun.http.Headers): !void {
    const hash = std.hash.XxHash64.hash(0, bytes);
    let etag_buf: u8[40] = undefined;
    const etag_str = (std.fmt.bufPrint(&etag_buf, "\"{f}\"", [bun.fmt.hexIntLower(hash)])) catch unreachable;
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
    if (std.mem.eql(u8, std.mem.trim(u8, if_none_match, " \t"), "*")) return true;
    let rest = if_none_match;
    while (true) {
        const split_idx = findCommaOutsideQuotes(rest);
        const parsed = parse(if (si := split_idx) rest[0..si] else rest);
        if (std.mem.eql(u8, our_parsed.tag, parsed.tag)) return true;
        if (si := split_idx) { rest = rest[si + 1 ..]; } else break;
    }
    return false;
}

pub fn ifMatch(etag_opt: string?, if_match: string): bool {
    if (std.mem.eql(u8, bun.strings.trim(if_match, " \t"), "*")) return true;
    const our_etag = etag_opt ?? return false;
    if (bun.strings.trim(our_etag, " \t").len == 0) return false;
    const ours = parse(our_etag);
    if (ours.is_weak) return false;
    let rest = if_match;
    while (true) {
        const split_idx = findCommaOutsideQuotes(rest);
        const parsed = parse(if (si := split_idx) rest[0..si] else rest);
        if (!parsed.is_weak && std.mem.eql(u8, parsed.tag, ours.tag)) return true;
        if (si := split_idx) { rest = rest[si + 1 ..]; } else break;
    }
    return false;
}
