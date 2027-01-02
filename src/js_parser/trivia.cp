// Source: bun-v1.5.0 src/js_parser/trivia.rs | Eco: decouple

import bun from "bun";
import ast_trivia from "../ast/trivia.cp";

const LegalComments = ast_trivia.LegalComments;

pub const Loc = bun.logger.Loc;
pub const Range = bun.logger.Range;
pub struct LocPair { first: Loc, second: Loc }
pub struct LocRangePair { loc: Loc, range: Range }

pub struct TriviaOptions {
    source_map: bool = false,
    magic_comments: bool = false,
    legal_comments: LegalComments = .none,

    fn collectsAnything(): bool {
        return _.source_map || _.magic_comments || _.legal_comments != .none;
    }
}

/// Generic RAII growable list for POD trivia records.
pub struct TriviaList<T> {
    ptr: ([*]T!)? = null,
    len_val: usize = 0,
    cap: usize = 0,

    static fn init(): TriviaList<T> { return TriviaList<T>{ ptr: null, len_val: 0, cap: 0 }; }
    fn len(): usize { return _.len_val; }
    fn isEmpty(): bool { return _.len_val == 0; }
    fn slice(): []const T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        return [];
    }
    fn sliceMut(*_): []T {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]T = undefined;
        return empty[0..0];
    }
    fn push(*_, item: T) {
        if (_.len_val == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                let mem = std.heap.c_allocator.alloc(T, new_cap) catch @panic("OOM");
                if (_.len_val > 0) {
                    if (old := _.ptr) {
                        @memcpy(mem[0.._.len_val], old[0.._.len_val]);
                        std.heap.c_allocator.free(old[0.._.cap]);
                    }
                }
                _.ptr = mem.ptr;
                _.cap = new_cap;
            }
        }
        if (*p := _.ptr) { unsafe { p[_.len_val] = item; } _.len_val += 1; }
    }
    fn take(*_): TriviaList<T> {
        const out = TriviaList<T>{ ptr: _.ptr, len_val: _.len_val, cap: _.cap };
        _.ptr = null;
        _.len_val = 0;
        _.cap = 0;
        return move out;
    }
    ~init() {
        if (_.cap > 0) {
            if (p := _.ptr) { unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
            _.ptr = null;
            _.len_val = 0;
            _.cap = 0;
        }
    }
}

/// Backtracking can record an entry twice.
pub struct TriviaBuilder {
    close_brace_locs: TriviaList<LocPair> = TriviaList<LocPair>.init(),
    called_function_locs: TriviaList<LocPair> = TriviaList<LocPair>.init(),
    import_comments: TriviaList<LocRangePair> = TriviaList<LocRangePair>.init(),

    static fn init(): TriviaBuilder { return TriviaBuilder{}; }

    fn saveCloseBraceLoc(*_, options: TriviaOptions, open_brace_loc: Loc, current_loc: Loc) {
        if (options.source_map) {
            _.close_brace_locs.push(LocPair{ first: open_brace_loc, second: current_loc });
        }
    }

    fn saveLocOfCalledFunction(*_, target_loc: Loc, call_loc: Loc, is_fn_or_arrow: bool) {
        if (is_fn_or_arrow) {
            _.called_function_locs.push(LocPair{ first: target_loc, second: call_loc });
        }
    }

    /// Saves the comments right before `current_loc`.
    fn saveImportCommentsHere(
        *_,
        options: TriviaOptions,
        contents: []const u8,
        all_comments: []const Range,
        import_loc: Loc,
        current_loc: Loc,
    ) {
        if (!options.magic_comments) return;
        let next = current_loc;
        let i = all_comments.len;
        while (i > 0) {
            i -= 1;
            const comment = all_comments[i];
            if (locAfterComment(contents, comment).start != next.start) break;
            _.import_comments.push(LocRangePair{ loc: import_loc, range: comment });
            next = comment.loc;
        }
    }

    ~init() {
        _.close_brace_locs.~init();
        _.called_function_locs.~init();
        _.import_comments.~init();
    }
}

pub fn textForRange(contents: []const u8, range: Range): []const u8 {
    if (range.loc.start < 0 || range.len <= 0) return [];
    const s: usize = @intCast(range.loc.start);
    const l: usize = @intCast(range.len);
    if (s > contents.len || l > contents.len - s) return [];
    return contents[s..s + l];
}

/// Where the next comment or token starts.
pub fn locAfterComment(contents: []const u8, comment: Range): Loc {
    const end_raw = comment.loc.start + comment.len;
    const end_idx: usize = if (end_raw > 0) @min(@as(usize, @intCast(end_raw)), contents.len) else 0;
    let pos = end_idx;
    while (pos < contents.len && std.ascii.isWhitespace(contents[pos])) : (pos += 1) {}
    return Loc{ start: @intCast(pos) };
}

pub fn findMagicComments(
    options: TriviaOptions,
    contents: []const u8,
    all_comments: []const Range,
): TriviaList<LocRangePair> {
    if (!options.magic_comments) return TriviaList<LocRangePair>.init();
    let found = TriviaList<LocRangePair>.init();
    let next_token = Loc{ start: -1 };
    let i: usize = 0;
    while (i < all_comments.len) : (i += 1) {
        const comment = all_comments[i];
        if (ast_trivia.isMagicComment(textForRange(contents, comment))) {
            if (next_token.start < comment.loc.start) {
                next_token = locAfterComment(contents, comment);
                let j = i + 1;
                while (j < all_comments.len) : (j += 1) {
                    const nxt = all_comments[j];
                    if (nxt.loc.start != next_token.start) break;
                    next_token = locAfterComment(contents, nxt);
                }
            }
            found.push(LocRangePair{ loc: next_token, range: comment });
        }
    }
    return move found;
}

fn commentKey(pair: LocRangePair): u64 {
    return (@as(u64, @as(u32, @bitCast(pair.loc.start))) << 32) | @as(u64, @as(u32, @bitCast(pair.range.loc.start)));
}

pub fn sortAndDedupComments(comments: *TriviaList<LocRangePair>) {
    let items = comments.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key_item = items[i];
        const key_val = commentKey(key_item);
        let j = i;
        while (j > 0 && commentKey(items[j - 1]) > key_val) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key_item;
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        if (commentKey(items[read_idx]) != commentKey(items[write_idx - 1])) {
            items[write_idx] = items[read_idx];
            write_idx += 1;
        }
    }
    comments.len_val = write_idx;
}

pub fn sortLocPairs(list: *TriviaList<LocPair>) {
    let items = list.sliceMut();
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key_item = items[i];
        let j = i;
        while (j > 0 && items[j - 1].first.start > key_item.first.start) : (j -= 1) { items[j] = items[j - 1]; }
        items[j] = key_item;
    }
}

let empty_expr_comments: [0]ast_trivia.ExprComment = undefined;

pub fn toExprComments(
    allocator: std.mem.Allocator,
    contents: []const u8,
    comments: *TriviaList<LocRangePair>,
): ast_trivia.ExprComments {
    if (comments.isEmpty()) return ast_trivia.ExprComments{ items: empty_expr_comments[0..0] };
    sortAndDedupComments(comments);
    let out = std.ArrayListUnmanaged(ast_trivia.ExprComment){};
    for (pair of comments.slice()) {
        const text = textForRange(contents, pair.range);
        if (text.len == 0) continue;
        const has_other_meaning = ast_trivia.isLegalComment(text) ||
            std.mem.indexOf(u8, text, "__PURE__") != null ||
            std.mem.indexOf(u8, text, "URL=") != null;
        if (has_other_meaning) continue;
        let final_text = text;
        if (std.mem.indexOfScalar(u8, text, '\n') != null) {
            const start_idx: usize = @intCast(@max(pair.range.loc.start, 0));
            const before = if (start_idx <= contents.len) contents[0..start_idx] else contents;
            let dedented = ast_trivia.commentTextWithoutIndent(before, text);
            defer dedented.~init();
            final_text = bun.handleOom(allocator.dupe(u8, dedented.slice()));
        }
        bun.handleOom(out.append(allocator, ast_trivia.ExprComment{
            loc: ast_trivia.Loc{ start: pair.loc.start },
            text: final_text,
        }));
    }
    return ast_trivia.ExprComments{ items: out.items };
}
