// Source: bun-v1.5.0 src/aot/load/bundled_commonjs.rs | Eco: standalone

pub struct ByteRange {
    start: usize,
    end: usize,
}

const HEAD: [12][]const u8 = [
    "(",
    "function",
    "(",
    "exports",
    ",",
    "require",
    ",",
    "module",
    ",",
    "__filename",
    ",",
    "__dirname",
];

fn is_ascii_ws(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0C;
}

fn trim_ascii_start(slice: []const u8): []const u8 {
    let i: usize = 0;
    while (i < slice.len && is_ascii_ws(slice[i])) : (i += 1) {}
    return slice[i..];
}

fn trim_ascii_end(slice: []const u8): []const u8 {
    let end: usize = slice.len;
    while (end > 0 && is_ascii_ws(slice[end - 1])) : (end -= 1) {}
    return slice[0..end];
}

pub fn find_transpiled_mark(text: []const u8): ByteRange? {
    let pos: usize = 0;
    if (std.mem.startsWith(u8, text, "#!")) {
        const nl = std.mem.indexOfScalar(u8, text, '\n') ?? return null;
        pos = nl + 1;
    }
    const line_end = std.mem.indexOfScalarPos(u8, text, pos, '\n') ?? text.len;
    const line = text[pos..line_end];
    if (std.mem.startsWith(u8, line, "// @bun")) {
        return ByteRange{ start: pos, end: line_end };
    }
    return null;
}

pub fn is_marked_as_commonjs(mark_line: []const u8): bool {
    return std.mem.indexOf(u8, mark_line, "@bun-cjs") != null;
}

pub fn is_bundled_commonjs(text: []const u8): bool {
    if (mark := find_transpiled_mark(text)) {
        return is_marked_as_commonjs(text[mark.start..mark.end]);
    }
    return false;
}

fn skip_blanks_and_comments(text: []const u8, start_at: usize): usize {
    let at = start_at;
    while (true) {
        while (at < text.len && is_ascii_ws(text[at])) : (at += 1) {}
        const rest = text[at..];
        if (std.mem.startsWith(u8, rest, "//")) {
            if (nl := std.mem.indexOfScalar(u8, rest, '\n')) {
                at += nl;
            } else {
                at += rest.len;
            }
        } else if (std.mem.startsWith(u8, rest, "/*")) {
            const inside = rest[2..];
            if (close_pos := std.mem.indexOf(u8, inside, "*/")) {
                at += close_pos + 4;
            } else {
                at += rest.len;
            }
        } else {
            return at;
        }
    }
}

fn take_token(text: []const u8, at: usize, token: []const u8): usize? {
    const cur = skip_blanks_and_comments(text, at);
    if (std.mem.startsWith(u8, text[cur..], token)) {
        return cur + token.len;
    }
    return null;
}

fn find_body_start(text: []const u8, start: usize): usize? {
    let cur = start;
    for (tok of HEAD) {
        cur = take_token(text, cur, tok) ?? return null;
    }
    const list_end = take_token(text, cur, ",") ?? cur;
    const after_paren = take_token(text, list_end, ")") ?? return null;
    return take_token(text, after_paren, "{");
}

fn trim_blanks_and_comments_at_end(input: []const u8): []const u8 {
    let text = input;
    while (true) {
        text = trim_ascii_end(text);
        let line_start: usize = 0;
        if (nl := std.mem.lastIndexOfScalar(u8, text, '\n')) {
            line_start = nl + 1;
        }
        if (std.mem.endsWith(u8, text, "*/")) {
            if (comment_start := std.mem.lastIndexOf(u8, text, "/*")) {
                text = text[0..comment_start];
            } else {
                return text;
            }
        } else if (std.mem.startsWith(u8, trim_ascii_start(text[line_start..]), "//")) {
            text = text[0..line_start];
        } else {
            return text;
        }
    }
}

fn strip_suffix(text: []const u8, suffix: []const u8): ([]const u8)? {
    if (std.mem.endsWith(u8, text, suffix)) {
        return text[0 .. text.len - suffix.len];
    }
    return null;
}

fn find_tail(text: []const u8): ByteRange? {
    const func_slice = trim_blanks_and_comments_at_end(text);
    const statement = strip_suffix(func_slice, ";") ?? func_slice;
    const parenthesized = strip_suffix(trim_blanks_and_comments_at_end(statement), ")") ?? return null;
    const body = strip_suffix(trim_blanks_and_comments_at_end(parenthesized), "}") ?? return null;
    return ByteRange{ start: body.len, end: func_slice.len };
}

fn blank_parts(allocator: std.mem.Allocator, text: []const u8, parts: [2]ByteRange): std.array_list.Managed(u8)! {
    let blanked = std.array_list.Managed(u8).init(allocator);
    errdefer blanked.deinit();
    blanked.appendSlice(text)?;
    for (part of parts) {
        let i = part.start;
        while (i < part.end && i < blanked.items.len) : (i += 1) {
            if (!is_ascii_ws(blanked.items[i])) {
                blanked.items[i] = ' ';
            }
        }
    }
    return blanked;
}

pub fn blank_commonjs_wrapper(allocator: std.mem.Allocator, text: []const u8): (std.array_list.Managed(u8)?)! {
    const mark = find_transpiled_mark(text) ?? return null;
    const head_start = mark.end;
    const body_start = find_body_start(text, head_start) ?? return null;
    const rel_tail = find_tail(text[body_start..]) ?? return null;
    const tail = ByteRange{ start: body_start + rel_tail.start, end: body_start + rel_tail.end };
    const parts: [2]ByteRange = [ ByteRange{ start: head_start, end: body_start }, tail ];
    return blank_parts(allocator, text, parts)?;
}

/// `tail` is from the `}` of the function to the end of its statement, as the parser has read them.
pub fn blank_commonjs_wrapper_with_tail(
    allocator: std.mem.Allocator,
    text: []const u8,
    tail: ByteRange,
): (std.array_list.Managed(u8)?)! {
    const mark = find_transpiled_mark(text) ?? return null;
    const head_start = mark.end;
    const body_start = find_body_start(text, head_start) ?? return null;
    if (body_start > tail.start) return null;
    const parts: [2]ByteRange = [ ByteRange{ start: head_start, end: body_start }, tail ];
    return blank_parts(allocator, text, parts)?;
}
