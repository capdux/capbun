// Source: bun-v1.5.0 src/ast/trivia.rs | Eco: standalone
//! What a build keeps of the source text beside the syntax tree. `bun run` collects none of it.

pub struct Loc { start: i32 = -1, static const EMPTY: Loc = Loc{ start: -1 }; }
pub struct Range { loc: Loc = Loc.EMPTY, len: i32 = 0 }
pub struct LocPair { open: Loc, close: Loc }
pub struct ExprComment { loc: Loc, text: []const u8 }

pub struct ByteBuf {
    ptr: [*]u8! = undefined,
    len_val: usize = 0,
    cap_val: usize = 0,
    static fn init(): ByteBuf { return ByteBuf{ ptr: undefined, len_val: 0, cap_val: 0 }; }
    ~init() {
        if (_.cap_val > 0) { unsafe { std.heap.c_allocator.free(_.ptr[0.._.cap_val]); } _.len_val = 0; _.cap_val = 0; }
    }
    fn slice(): []const u8 { return if (_.len_val == 0) "" else unsafe { _.ptr[0.._.len_val] }; }
    fn ensure(*_, add: usize) {
        const needed = _.len_val + add;
        if (needed <= _.cap_val) return;
        let cap: usize = if (_.cap_val == 0) 64 else _.cap_val;
        while (cap < needed) cap *= 2;
        unsafe {
            const mem = if (_.cap_val == 0) std.heap.c_allocator.alloc(u8, cap) catch @panic("OOM")
                else std.heap.c_allocator.realloc(_.ptr[0.._.cap_val], cap) catch @panic("OOM");
            _.ptr = mem.ptr;
        }
        _.cap_val = cap;
    }
    fn push(*_, b: u8) { _.ensure(1); unsafe { _.ptr[_.len_val] = b; } _.len_val += 1; }
    fn appendSlice(*_, s: []const u8) {
        if (s.len == 0) return;
        _.ensure(s.len);
        unsafe { @memcpy(_.ptr[_.len_val.._.len_val + s.len], s); }
        _.len_val += s.len;
    }
}

/// What happens to the comments that `isLegalComment` accepts.
pub enum LegalComments {
    marked_inline, inline_all, none, end_of_file, linked_with_comment, external_without_comment,
    fn isInline(is_marked: bool): bool { return _ == .inline_all || (is_marked && _ == .marked_inline); }
    fn isExtracted(): bool { return _ == .end_of_file || _.hasExternalFile(); }
    fn hasExternalFile(): bool { return _ == .linked_with_comment || _ == .external_without_comment; }
}

pub struct TriviaOptions {
    source_map: bool = false,
    legal_comments: LegalComments = .marked_inline,
    magic_comments: bool = false,

    fn collectsAnything(): bool {
        return _.source_map || _.legal_comments != .marked_inline || _.magic_comments;
    }
}

/// Sorted by location.
pub struct ExprComments {
    items: []const ExprComment = [],

    fn at(loc: Loc): []const ExprComment {
        let lo: usize = 0;
        let hi: usize = _.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.items[mid].loc.start < loc.start) { lo = mid + 1; } else { hi = mid; }
        }
        let end: usize = lo;
        while (end < _.items.len && _.items[end].loc.start == loc.start) end += 1;
        return _.items[lo..end];
    }
}

pub struct Trivia {
    source_map_comment: Range? = null,
    close_brace_locs: []const LocPair = [],
    called_function_locs: []const LocPair = [],
    legal_comments: []const []const u8 = [],
    import_comments: ExprComments = ExprComments{},
    expr_comments: ExprComments = ExprComments{},

    static const EMPTY: Trivia = Trivia{};

    fn closeBraceLoc(open_brace_loc: Loc): Loc? { return findLoc(_.close_brace_locs, open_brace_loc); }
    fn locOfCall(function_loc: Loc): Loc? { return findLoc(_.called_function_locs, function_loc); }
}

fn findLoc(locs: []const LocPair, loc: Loc): Loc? {
    let lo: usize = 0;
    let hi: usize = locs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = locs[mid].open.start;
        if (cur == loc.start) return locs[mid].close;
        if (cur < loc.start) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

/// The range of the URL, if `comment` at `loc` is `//# sourceMappingURL=` or another form of it.
pub fn sourceMapUrlInComment(comment: []const u8, loc: Loc): Range? {
    if (comment.len < 3 || comment[0] != '/') return null;
    const kind = comment[1];
    if (comment[2] != '#' && comment[2] != '@') return null;
    const prefix = " sourceMappingURL=";
    if (!std.mem.startsWith(u8, comment[3..], prefix)) return null;
    const rest = comment[3 + prefix.len..];
    const start = loc.start + @as(i32, @intCast(comment.len - rest.len));
    let url = rest;
    if (kind == '*') {
        if (!std.mem.endsWith(u8, rest, "*/")) return null;
        url = rest[0..rest.len - 2];
    }
    const len = std.mem.indexOfAny(u8, url, " \t\r\n") ?? url.len;
    return if (len > 0) Range{ loc: Loc{ start: start }, len: @as(i32, @intCast(len)) } else null;
}

pub fn isMarkedComment(comment: []const u8): bool {
    return comment.len >= 3 && comment[2] == '!';
}

fn isAsciiWord(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_';
}

fn hasPrefixWithWordBoundary(s: []const u8, prefix: []const u8): bool {
    if (!std.mem.startsWith(u8, s, prefix)) return false;
    return s.len == prefix.len || !isAsciiWord(s[prefix.len]);
}

pub fn isLegalComment(comment: []const u8): bool {
    if (isMarkedComment(comment)) return true;
    let found = false;
    let i: usize = 0;
    while (i < comment.len) : (i += 1) {
        if (comment[i] == '@') {
            const rest = comment[i + 1..];
            if (hasPrefixWithWordBoundary(rest, "license") || hasPrefixWithWordBoundary(rest, "preserve")) {
                found = true;
                break;
            }
        }
    }
    return found && sourceMapUrlInComment(comment, Loc.EMPTY) == null;
}

fn isOptionOf(text: []const u8, tool: []const u8): bool {
    if (!std.mem.startsWith(u8, text, tool)) return false;
    const rest = text[tool.len..];
    return rest.len > 0 && rest[0] >= 'A' && rest[0] <= 'Z' && std.mem.indexOfScalar(u8, text, ':') != null;
}

/// `/* @vite-ignore */`, `/* webpackIgnore: true */` and the like.
pub fn isMagicComment(comment: []const u8): bool {
    let i: usize = 0;
    while (i < comment.len) {
        const b = comment[i];
        if (b == '/' || b == '*' || b == ' ' || b == '\t' || b == '\r' || b == '\n') { i += 1; } else { break; }
    }
    const text = comment[i..];
    return std.mem.startsWith(u8, text, "@vite-ignore")
        || isOptionOf(text, "webpack")
        || isOptionOf(text, "rspack")
        || isOptionOf(text, "turbopack");
}

fn countIndent(line: []const u8): usize {
    let n: usize = 0;
    while (n < line.len && (line[n] == ' ' || line[n] == '\t')) n += 1;
    return n;
}

/// Removes the indentation that all lines of `comment` share. `before` is the source up to it.
/// Returns an owned RAII `ByteBuf` with the dedented comment bytes.
pub fn commentTextWithoutIndent(before: []const u8, comment: []const u8): ByteBuf {
    const first_nl = std.mem.indexOfScalar(u8, comment, '\n');
    if (first_nl == null) {
        let single = ByteBuf.init();
        single.appendSlice(comment);
        return move single;
    }
    const nl_idx = first_nl.?;
    const first_line = if (nl_idx > 0 && comment[nl_idx - 1] == '\r') comment[0..nl_idx - 1] else comment[0..nl_idx];
    const last_before_nl = std.mem.lastIndexOfScalar(u8, before, '\n');
    const column = if (last_before_nl != null) before.len - (last_before_nl.? + 1) else before.len;
    let min_indent = column;
    let scan: usize = nl_idx + 1;
    while (scan <= comment.len) {
        const next_rel = std.mem.indexOfScalar(u8, comment[scan..], '\n');
        const end = if (next_rel != null) scan + next_rel.? else comment.len;
        const line = if (end > scan && comment[end - 1] == '\r') comment[scan..end - 1] else comment[scan..end];
        min_indent = @min(min_indent, countIndent(line));
        if (next_rel == null) break;
        scan = end + 1;
    }
    let out = ByteBuf.init();
    out.appendSlice(first_line);
    let pos: usize = nl_idx + 1;
    while (pos <= comment.len) {
        const next_rel = std.mem.indexOfScalar(u8, comment[pos..], '\n');
        const end = if (next_rel != null) pos + next_rel.? else comment.len;
        const line = if (end > pos && comment[end - 1] == '\r') comment[pos..end - 1] else comment[pos..end];
        out.push('\n');
        out.appendSlice(line[@min(min_indent, line.len)..]);
        if (next_rel == null) break;
        pos = end + 1;
    }
    return move out;
}
