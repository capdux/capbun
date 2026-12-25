// Source: bun-v1.5.0 src/sema/parser/head.rs | Eco: standalone
//! Finds where a TypeScript file's head ends: statements that can name another file or declare something global.
//!
//! It looks for words, not tokens. One in a comment or a string only makes the head longer.

pub struct Head {
    /// Every statement of the head starts before this position.
    last_word: usize,
    /// The end of the line on which the next statement seems to start. The parser has to confirm that.
    end: usize,
}

fn isInAsciiName(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z')
        || (byte >= 'A' && byte <= 'Z')
        || (byte >= '0' && byte <= '9')
        || byte == '_'
        || byte == '$';
}

fn isAsciiDigit(byte: u8): bool {
    return byte >= '0' && byte <= '9';
}

fn isAsciiAlpha(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z') || (byte >= 'A' && byte <= 'Z');
}

fn isAsciiGraphic(byte: u8): bool {
    return byte >= 0x21 && byte <= 0x7E;
}

struct EndsOfIter {
    text: []const u8,
    part: []const u8,
    from: usize = 0,

    fn next(*_): usize? {
        if (_.from > _.text.len) return null;
        const idx = std.mem.indexOf(u8, _.text[_.from..], _.part) ?? return null;
        _.from += idx + _.part.len;
        return _.from;
    }
}

fn isEndOfWord(text: []const u8, end: usize, word: []const u8): bool {
    if (end < text.len && isInAsciiName(text[end])) return false;
    if (end < word.len) return false;
    const prefix_end = end - word.len;
    if (!std.mem.eql(u8, text[prefix_end..end], word)) return false;

    // A number ends where a keyword begins, with an error.
    let i = prefix_end;
    let last_in_name: u8? = null;
    while (i > 0) {
        const b = text[i - 1];
        if (!isInAsciiName(b)) break;
        last_in_name = b;
        i -= 1;
    }
    if (b := last_in_name) return isAsciiDigit(b);
    return true;
}

fn mayBeginWith(rest: []const u8, is_quote_or_brace: u8): bool {
    let i: usize = 0;
    while (i < rest.len && rest[i] == ' ') : (i += 1) {}
    if (i >= rest.len) return false;
    const b = rest[i];
    if (!isAsciiGraphic(b) || b == '/') return true;
    if (is_quote_or_brace == 0) return b == '"' || b == '\'';
    return b == '{';
}

fn exportsADeclaration(rest: []const u8): bool {
    if (std.mem.startsWith(u8, rest, " type ")) {
        const after = rest[6..];
        return after.len > 0 && isInAsciiName(after[0]);
    }
    const keywords: [10][]const u8 = [
        " const ",
        " function",
        " interface ",
        " default ",
        " async ",
        " class ",
        " enum ",
        " let ",
        " var ",
        " abstract ",
    ];
    for (kw of keywords) {
        if (std.mem.startsWith(u8, rest, kw)) return true;
    }
    return false;
}

fn mayEscapeALowercaseLetter(rest: []const u8): bool {
    if (rest.len > 0 && rest[0] == '{') {
        let zeros: usize = 1;
        while (zeros < rest.len && rest[zeros] == '0') : (zeros += 1) {}
        return zeros + 2 < rest.len
            && (rest[zeros] == '6' || rest[zeros] == '7')
            && rest[zeros + 2] == '}';
    }
    return rest.len >= 3
        && rest[0] == '0'
        && rest[1] == '0'
        && (rest[2] == '6' || rest[2] == '7');
}

fn mayDeclareAPrivateName(text: []const u8): bool {
    let it = EndsOfIter{ text: text, part: "class" };
    while (end := it.next()) {
        if (isEndOfWord(text, end, "class")) {
            return std.mem.indexOfScalar(u8, text[end..], '#') != null;
        }
    }
    return false;
}

fn maxOpt(a: usize?, b: usize?): usize? {
    if (av := a) {
        if (bv := b) return if (av >= bv) av else bv;
        return av;
    }
    return b;
}

/// Returns `null` if other files need more than the head, or it's too long to be worth parsing twice.
pub fn findHead(text: []const u8): Head? {
    const half_len = text.len / 2;
    let import_or_export: usize? = null;
    let port_it = EndsOfIter{ text: text, part: "port" };
    while (end := port_it.next()) {
        const is_imp = isEndOfWord(text, end, "import") && !std.mem.startsWith(u8, text[end..], ".meta");
        const is_exp = isEndOfWord(text, end, "export") && !exportsADeclaration(text[end..]);
        if (is_imp || is_exp) import_or_export = end;
    }
    const ioe = import_or_export ?? return null;
    if (ioe > half_len || mayDeclareAPrivateName(text)) return null;

    let esc_it = EndsOfIter{ text: text, part: "\\u" };
    while (end := esc_it.next()) {
        if (mayEscapeALowercaseLetter(text[end..])) return null;
    }

    let mod_end: usize? = null;
    let mod_it = EndsOfIter{ text: text, part: "module" };
    while (end := mod_it.next()) {
        if (isEndOfWord(text, end, "module") && mayBeginWith(text[end..], 0)) {
            mod_end = end;
        }
    }

    let glob_end: usize? = null;
    let glob_it = EndsOfIter{ text: text, part: "global" };
    while (end := glob_it.next()) {
        if (isEndOfWord(text, end, "global") && mayBeginWith(text[end..], 1)) {
            glob_end = end;
        }
    }

    const last_word = maxOpt(maxOpt(import_or_export, mod_end), glob_end) ?? return null;
    if (last_word > half_len) return null;

    let line_it = EndsOfIter{ text: text[last_word..half_len], part: "\n" };
    let line_start: usize? = null;
    while (rel := line_it.next()) {
        const start = last_word + rel;
        if (start < text.len && isAsciiAlpha(text[start])) {
            line_start = start;
            break;
        }
    }
    const line = line_start ?? return null;
    const nl = std.mem.indexOfScalar(u8, text[line..], '\n');
    let end_pos = text.len;
    if (len_to_nl := nl) {
        end_pos = line + len_to_nl;
    }
    return Head{ last_word: last_word, end: end_pos };
}
