// Source: bun-v1.5.0 src/css/comments.rs | Eco: decouple
//! The comments between rules that a build cares about.

import std from "std";

pub struct SourceLocation { line: u32 = 0, column: u32 = 0 }
pub struct Range { start: i32 = 0, len: i32 = 0 }

pub enum LegalComments {
    None, Inline, Eof, Linked, External, MarkedInline,
    fn isExtracted(): bool { return _ == .Eof || _ == .Linked || _ == .External; }
    fn keepsAll(): bool { return _ != .MarkedInline && _ != .None; }
}

pub enum CommentPosition { Leading, AmongRules }

pub struct LegalComment {
    text: []const u8, loc: SourceLocation, position: CommentPosition,
    fn isMarked(): bool { return _.position == .Leading && isMarkedComment(_.text); }
}

/// Owned dynamic list of `LegalComment` with deterministic RAII cleanup (`~init()`).
pub struct LegalCommentList {
    ptr: [*]LegalComment! = undefined, len_val: usize = 0, cap_val: usize = 0,
    static fn init(): LegalCommentList { return LegalCommentList{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    fn slice(): []const LegalComment {
        if (_.len_val == 0) { let empty: [0]LegalComment = undefined; return empty[0..0]; }
        return unsafe { _.ptr[0.._.len_val] };
    }
    fn push(*_, item: LegalComment) {
        if (_.len_val == _.cap_val) {
            const new_cap: usize = if (_.cap_val == 0) 4 else _.cap_val * 2;
            unsafe {
                const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(LegalComment, new_cap) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], new_cap) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { _.ptr[_.len_val] = item; }
        _.len_val += 1;
    }
    ~init() { if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.cap_val = 0; _.len_val = 0; } }
}

pub struct Comments {
    source_map_comment: Range? = null,
    legal_comments: LegalCommentList,
    last_comment_end: usize = 0,
    has_seen_rule: bool = false,
    keeps_all: bool = false,

    static fn init(keeps_all: bool): Comments {
        return Comments{ source_map_comment: null, legal_comments: LegalCommentList.init(), last_comment_end: 0, has_seen_rule: false, keeps_all: keeps_all };
    }

    /// `source` ends with the comment, which begins at `start`.
    fn add(*_, source: []const u8, start: usize, end_loc: SourceLocation) {
        if (start < _.last_comment_end || start > source.len) return; // The parser backtracks.
        const before = source[0..start];
        const text = source[start..];
        const previous = trimAsciiEnd(before);
        const follows_comment = previous.len == _.last_comment_end;
        if (!follows_comment) {
            if (previous.len == 0) return;
            const last = previous[previous.len - 1];
            if (last != '{' && last != '}' && last != ';') return;
        }
        _.last_comment_end = source.len;
        _.has_seen_rule = _.has_seen_rule || !follows_comment;
        if (url := sourceMapUrlInComment(text, i32(start))) {
            _.source_map_comment = url;
        } else if ((!_.has_seen_rule && isMarkedComment(text)) || (_.keeps_all && isLegalComment(text))) {
            _.legal_comments.push(LegalComment{ text: text, loc: end_loc, position: if (_.has_seen_rule) .AmongRules else .Leading });
        }
    }

    fn extractedLegalComments(mode: LegalComments): []const LegalComment {
        if (!mode.isExtracted()) { let empty: [0]LegalComment = undefined; return empty[0..0]; }
        return _.legal_comments.slice();
    }
    ~init() { _.legal_comments.~init(); }
}

fn trimAsciiEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0) {
        const c = s[end - 1];
        if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0C) { end -= 1; } else break;
    }
    return s[0..end];
}

pub fn isMarkedComment(text: []const u8): bool {
    return text.len >= 3 && text[0] == '/' && text[1] == '*' && text[2] == '!';
}

pub fn isLegalComment(text: []const u8): bool {
    return isMarkedComment(text) || std.mem.indexOf(u8, text, "@license") != null || std.mem.indexOf(u8, text, "@preserve") != null;
}

pub fn sourceMapUrlInComment(text: []const u8, start: i32): Range? {
    const marker = "sourceMappingURL=";
    if (pos := std.mem.indexOf(u8, text, marker)) {
        if (pos >= 1 && (text[pos - 1] == '#' || text[pos - 1] == '@' || (pos >= 2 && (text[pos - 2] == '#' || text[pos - 2] == '@')))) {
            const url_start = pos + marker.len;
            let url_end = text.len;
            if (url_end >= 2 && text[url_end - 2] == '*' && text[url_end - 1] == '/') url_end -= 2;
            const trimmed = trimAsciiEnd(text[url_start..url_end]);
            return Range{ start: start + i32(url_start), len: i32(trimmed.len) };
        }
    }
    return null;
}
