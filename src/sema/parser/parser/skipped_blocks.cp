// Source: bun-v1.5.0 src/sema/parser/parser/skipped_blocks.rs | Eco: standalone
//! Fast scanner for skipping braced blocks during parsing when no module-loading syntax is present.

enum Before: u8 {
    Operand,
    Operator,
    Either,
}

pub struct TemplateSkipResult {
    end: usize = 0,
    opens_hole: bool = false,
}

struct DepthStack {
    inline_buf: [64]u32 = [0; 64],
    heap_ptr: ([*]u32)? = null,
    len: usize = 0,
    cap: usize = 64,

    ~init() {
        if (ptr := _.heap_ptr) {
            unsafe {
                std.heap.page_allocator.free(ptr[0.._.cap]);
            }
            _.heap_ptr = null;
        }
        _.len = 0;
        _.cap = 64;
    }

    fn push(*_, val: u32): bool {
        if (_.len == _.cap) {
            const new_cap = _.cap * 2;
            const alloc_res = unsafe { std.heap.page_allocator.alloc(u32, new_cap) };
            let new_slice = alloc_res catch return false;
            let i: usize = 0;
            if (old_ptr := _.heap_ptr) {
                while (i < _.len) : (i += 1) {
                    new_slice[i] = unsafe { old_ptr[i] };
                }
                unsafe {
                    std.heap.page_allocator.free(old_ptr[0.._.cap]);
                }
            } else {
                while (i < _.len) : (i += 1) {
                    new_slice[i] = _.inline_buf[i];
                }
            }
            _.heap_ptr = new_slice.ptr;
            _.cap = new_cap;
        }
        if (_.heap_ptr != null) {
            let ptr = _.heap_ptr.?;
            unsafe {
                ptr[_.len] = val;
            }
        } else {
            _.inline_buf[_.len] = val;
        }
        _.len += 1;
        return true;
    }

    fn pop(*_): u32? {
        if (_.len == 0) return null;
        _.len -= 1;
        if (ptr := _.heap_ptr) {
            return unsafe { ptr[_.len] };
        }
        return _.inline_buf[_.len];
    }
}

fn sbIndexOf(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0) return 0;
    if (needle.len > haystack.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (haystack[i] == needle[0]) {
            let j: usize = 1;
            while (j < needle.len && haystack[i + j] == needle[j]) : (j += 1) {}
            if (j == needle.len) return i;
        }
    }
    return null;
}

fn sbContainsByte(set: []const u8, b: u8): bool {
    for (c of set) {
        if (c == b) return true;
    }
    return false;
}

fn sbIndexOfAny(haystack: []const u8, chars: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) : (i += 1) {
        if (sbContainsByte(chars, haystack[i])) return i;
    }
    return null;
}

fn sbSliceEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (a[i] != b[i]) return false;
    }
    return true;
}

fn isKeywordBeforeAnExpression(name: []const u8): bool {
    return sbSliceEql(name, "return")
        || sbSliceEql(name, "typeof")
        || sbSliceEql(name, "instanceof")
        || sbSliceEql(name, "in")
        || sbSliceEql(name, "of")
        || sbSliceEql(name, "new")
        || sbSliceEql(name, "delete")
        || sbSliceEql(name, "void")
        || sbSliceEql(name, "throw")
        || sbSliceEql(name, "case")
        || sbSliceEql(name, "do")
        || sbSliceEql(name, "else")
        || sbSliceEql(name, "yield")
        || sbSliceEql(name, "await");
}

fn isNameByte(byte: u8): bool {
    return (byte >= 'a' && byte <= 'z')
        || (byte >= 'A' && byte <= 'Z')
        || (byte >= '0' && byte <= '9')
        || byte == '_'
        || byte == '$'
        || byte == '\\'
        || byte >= 0x80;
}

fn isLineEnd(byte: u8): bool {
    return byte == '\n' || byte == '\r';
}

fn isBlankWithVtFf(byte: u8): bool {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r' || byte == 0x0B || byte == 0x0C;
}

fn isBlank(byte: u8): bool {
    return byte == ' ' || byte == '\t' || byte == '\n' || byte == '\r';
}

fn findWhatStandsBefore(code: []const u8): Before {
    let idx: usize = code.len;
    let found_last = false;
    let last: usize = 0;
    while (idx > 0) {
        idx -= 1;
        if (!isBlankWithVtFf(code[idx])) {
            last = idx;
            found_last = true;
            break;
        }
    }
    if (!found_last) return .Either;
    const trimmed = code[0..last + 1];
    const ch = trimmed[last];
    if (ch == ')' || ch == '}' || ch == '/') return .Either;
    if ((ch == '+' || ch == '-') && last > 0 && trimmed[last - 1] == ch) return .Either;
    if (ch == ']' || ch == '\'' || ch == '"' || ch == '`') return .Operand;
    if (isNameByte(ch)) {
        let pos: usize = trimmed.len;
        let start: usize = 0;
        while (pos > 0) {
            pos -= 1;
            if (!isNameByte(trimmed[pos])) {
                start = pos + 1;
                break;
            }
        }
        const is_member = start > 0 && (trimmed[start - 1] == '.' || trimmed[start - 1] == '#');
        if (!is_member && isKeywordBeforeAnExpression(trimmed[start..])) {
            return .Operator;
        }
        return .Operand;
    }
    return .Operator;
}

fn withoutBlanksInFront(text: []const u8): []const u8 {
    let i: usize = 0;
    while (i < text.len && isBlank(text[i])) : (i += 1) {}
    return text[i..];
}

fn holdsWord(text: []const u8, word: []const u8, starts: ([]const u8)?): bool {
    let pos: usize = 0;
    while (pos <= text.len) {
        const found = sbIndexOf(text[pos..], word);
        if (f := found) {
            const start = pos + f;
            const end = start + word.len;
            const begins_a_name = start == 0
                || !(isNameByte(text[start - 1]) || text[start - 1] == '.' || text[start - 1] == '#');
            const is_whole = end >= text.len || !isNameByte(text[end]);
            const rest = text[end..];
            let tail_matches = false;
            if (s := starts) {
                if (s.len == 0) {
                    tail_matches = true;
                } else {
                    const trimmed = withoutBlanksInFront(rest);
                    tail_matches = trimmed.len > 0 && sbContainsByte(s, trimmed[0]);
                }
            } else {
                tail_matches = mayExportFromAFile(rest);
            }
            if (begins_a_name && is_whole && tail_matches) return true;
            pos = end;
        } else {
            break;
        }
    }
    return false;
}

fn namesWhatLoadsModules(block: []const u8): bool {
    return holdsWord(block, "import", "") || holdsWord(block, "require", "");
}

pub fn mayExportFromAFile(rest_in: []const u8): bool {
    if (rest_in.len == 0 || rest_in[0] != ' ') return true;
    const after_space = rest_in[1..];
    let wlen: usize = 0;
    while (wlen < after_space.len && isNameByte(after_space[wlen])) : (wlen += 1) {}
    const word = after_space[0..wlen];
    const rest = after_space[wlen..];
    if (word.len == 0 && rest.len > 0 && rest[0] == '{') {
        const names = rest[1..];
        const found = sbIndexOfAny(names, "}'\"/");
        if (close := found) {
            if (names[close] == '}') {
                const after_close = withoutBlanksInFront(names[close + 1..]);
                return after_close.len > 0 && (after_close[0] == 'f' || after_close[0] == '/');
            }
            return true;
        }
        return true;
    }
    if (word.len == 0 || sbSliceEql(word, "import") || sbSliceEql(word, "as")) return true;
    if (sbSliceEql(word, "type")) {
        return !(rest.len >= 2 && rest[0] == ' ' && isNameByte(rest[1]));
    }
    return false;
}

fn namesWhatLoadsModulesInStatements(text: []const u8): bool {
    return holdsWord(text, "import", "") || holdsWord(text, "require", "(/");
}

pub fn mayReachBeyondTheModule(text: []const u8): bool {
    return namesWhatLoadsModulesInStatements(text)
        || holdsWord(text, "module", "'\"/")
        || holdsWord(text, "global", "{/")
        || holdsWord(text, "export", null);
}

fn skipString(text: []const u8, at_in: usize): usize? {
    const ends: [4]u8 = [text[at_in], '\\', '\n', '\r'];
    let at = at_in + 1;
    while (true) {
        if (at > text.len) return null;
        const found = sbIndexOfAny(text[at..], ends[0..4]);
        if (rel := found) {
            at += rel;
            const ch = text[at];
            if (ch == '\\') {
                at += 2;
            } else if (isLineEnd(ch)) {
                return null;
            } else {
                return at + 1;
            }
        } else {
            return null;
        }
    }
}

fn skipTemplateText(text: []const u8, at_in: usize): TemplateSkipResult? {
    let at = at_in;
    while (true) {
        if (at > text.len) return null;
        const found = sbIndexOfAny(text[at..], "`\\$");
        if (rel := found) {
            at += rel;
            const ch = text[at];
            if (ch == '\\') {
                at += 2;
            } else if (ch == '`') {
                return TemplateSkipResult{ end: at + 1, opens_hole: false };
            } else if (at + 1 < text.len && text[at + 1] == '{') {
                return TemplateSkipResult{ end: at + 2, opens_hole: true };
            } else {
                at += 1;
            }
        } else {
            return null;
        }
    }
}

fn skipRegularExpression(text: []const u8, at_in: usize): usize? {
    let at = at_in + 1;
    let is_in_class = false;
    while (true) {
        if (at >= text.len) return null;
        const ch = text[at];
        if (ch == '\\') {
            at += 1;
        } else if (ch == '[') {
            is_in_class = true;
        } else if (ch == ']') {
            is_in_class = false;
        } else if (ch == '/' && !is_in_class) {
            break;
        } else if (isLineEnd(ch)) {
            return null;
        }
        at += 1;
    }
    at += 1;
    while (at < text.len && isNameByte(text[at])) : (at += 1) {}
    return at;
}

pub fn findEndOfBlock(text: []const u8, open: usize): usize? {
    if (open >= text.len || text[open] != '{') return null;
    let at = open + 1;
    let depth: u32 = 1;
    let depths_around_holes = DepthStack{};
    let end_of_last_comment = at;
    while (true) {
        if (at > text.len) return null;
        const found = sbIndexOfAny(text[at..], "{}'\"`/");
        if (found == null) return null;
        at += found.?;
        const ch = text[at];
        if (ch == '{') {
            depth += 1;
            at += 1;
        } else if (ch == '}') {
            depth -= 1;
            at += 1;
            if (depth > 0) continue;
            const popped = depths_around_holes.pop();
            if (depth_around := popped) {
                const tpl = skipTemplateText(text, at);
                if (tpl == null) return null;
                const res = tpl.?;
                at = res.end;
                depth = depth_around;
                if (res.opens_hole) {
                    if (!depths_around_holes.push(depth_around)) return null;
                    depth = 1;
                }
            } else {
                const close = at - 1;
                if (!namesWhatLoadsModules(text[open..close])) return close;
                return null;
            }
        } else if (ch == '\'' || ch == '"') {
            const next_pos = skipString(text, at);
            if (next_pos == null) return null;
            at = next_pos.?;
        } else if (ch == '`') {
            const tpl = skipTemplateText(text, at + 1);
            if (tpl == null) return null;
            const res = tpl.?;
            at = res.end;
            if (res.opens_hole) {
                if (!depths_around_holes.push(depth)) return null;
                depth = 1;
            }
        } else {
            if (at + 1 < text.len && text[at + 1] == '/') {
                const eol = sbIndexOfAny(text[at + 2..], "\n\r");
                if (eol == null) return null;
                at += 2 + eol.?;
                end_of_last_comment = at;
            } else if (at + 1 < text.len && text[at + 1] == '*') {
                const eoc = sbIndexOf(text[at + 2..], "*/");
                if (eoc == null) return null;
                at += 4 + eoc.?;
                end_of_last_comment = at;
            } else {
                const before = findWhatStandsBefore(text[end_of_last_comment..at]);
                if (before == .Operand) {
                    at += 1;
                } else if (before == .Operator) {
                    const next_re = skipRegularExpression(text, at);
                    if (next_re == null) return null;
                    at = next_re.?;
                } else {
                    return null;
                }
            }
        }
    }
}

pub fn runSelfTests(): bool {
    const c1 = findEndOfBlock("{} rest }", 0);
    if (c1 == null || c1.? != 1) return false;
    if (findEndOfBlock("{ a; ", 0) != null) return false;
    if (findEndOfBlock("{ { }", 0) != null) return false;
    if (findEndOfBlock("{ a = `}`; }", 0) == null) return false;
    if (findEndOfBlock("{ a = `${ { c: `}${d}` } }}`; }", 0) == null) return false;
    if (findEndOfBlock("{ a = /[/}]/g.test(b); }", 0) == null) return false;
    if (findEndOfBlock("{ a = (b) / 2; }", 0) != null) return false;
    if (findEndOfBlock("{ return import('./a'); }", 0) != null) return false;
    if (findEndOfBlock("{ a.import(); }", 0) == null) return false;
    if (!mayExportFromAFile(" { a } from './a';")) return false;
    if (mayExportFromAFile(" const a = 1;")) return false;
    if (!mayReachBeyondTheModule("const a = await import('./a');")) return false;
    if (mayReachBeyondTheModule("const a = 1; export { a };")) return false;
    return true;
}
