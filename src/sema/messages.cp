// Source: bun-v1.5.0 src/sema/messages.rs | Eco: standalone
//! TypeScript's diagnostic messages, by code (`code<tab>category<tab>text` sorted by code).

pub enum Category: u8 {
    Warning,
    Error,
    Suggestion,
    Message,

    /// `Category.Name`
    fn label(): []const u8 {
        return switch (_) {
            .Warning => "warning",
            .Error => "error",
            .Suggestion => "suggestion",
            .Message => "message",
        };
    }
}

pub struct MessageEntry {
    code: u32,
    category: Category,
    text: []const u8,
}

pub struct MessageInfo {
    category: Category,
    text: []const u8,
}

fn index_of_byte(bytes: []const u8, needle: u8): usize? {
    let i: usize = 0;
    while (i < bytes.len) : (i += 1) {
        if (bytes[i] == needle) return i;
    }
    return null;
}

/// Parses `messages.txt` (`code\tcategory\ttext\n` per line) into `out`, returning entry count.
pub fn parse_messages(bytes: []const u8, out: []MessageEntry): usize {
    let count: usize = 0;
    let start: usize = 0;
    while (len := index_of_byte(bytes[start..], '\n')) {
        const line = bytes[start..start + len];
        let digits: usize = 0;
        let code: u32 = 0;
        while (digits < line.len && line[digits] >= '0' && line[digits] <= '9') : (digits += 1) {
            code = code * 10 + @as(u32, line[digits] - '0');
        }
        const category: Category = if (digits + 1 < line.len && line[digits + 1] == 'E') .Error else .Message;
        if (digits + 3 <= len && count < out.len) {
            out[count] = MessageEntry{ code: code, category: category, text: bytes[start + digits + 3..start + len] };
            count += 1;
        }
        start += len + 1;
    }
    return count;
}

/// Binary searches sorted `entries` for `code`, returning its category and template text.
pub fn lookup_message(entries: []const MessageEntry, code: u32): MessageInfo? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = entries[mid].code;
        if (cur == code) return MessageInfo{ category: entries[mid].category, text: entries[mid].text };
        if (cur < code) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn write_slice(out: []u8, pos: *usize, src: []const u8) {
    const avail = if (pos.* < out.len) out.len - pos.* else 0;
    const n = if (src.len < avail) src.len else avail;
    let i: usize = 0;
    while (i < n) : (i += 1) { out[pos.* + i] = src[i]; }
    pos.* += n;
}

/// `Message.Format`: writes `text` with `{n}` replaced by `args[n]`; unmatched placeholders stay verbatim.
pub fn format_message(out: []u8, text: []const u8, args: []const []const u8): usize {
    let pos: usize = 0;
    let rest = text;
    while (open := index_of_byte(rest, '{')) {
        const after = rest[open + 1..];
        let digits: usize = 0;
        let number: usize = 0;
        while (digits < after.len && after[digits] >= '0' && after[digits] <= '9') : (digits += 1) {
            number = number * 10 + @as(usize, after[digits] - '0');
        }
        if (digits > 0 && digits < after.len && after[digits] == '}' && number < args.len) {
            write_slice(out, *pos, rest[0..open]);
            write_slice(out, *pos, args[number]);
            rest = after[digits + 1..];
        } else {
            write_slice(out, *pos, rest[0..open + 1]);
            rest = after;
        }
    }
    write_slice(out, *pos, rest);
    return pos;
}
