// Source: bun-v1.5.0 src/format/js/settled/emit/comments.rs | Eco: standalone
//! The comments that are attached by their position alone: between the items of a list.
import tree from "../tree.cp";
import expr_mod from "./expression.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const Flag = tree.Flag; pub const Node = tree.Node;
pub const Flavor = expr_mod.Flavor; pub const FlatState = expr_mod.FlatState;

pub enum CommentKind: u8 { Line, Block }
pub enum LineMode: u8 { Soft, Hard, Empty }
pub struct Span { start: u32 = 0, end: u32 = 0 }
pub struct Comment { start: u32 = 0, end: u32 = 0, kind: CommentKind = .Line, is_first_on_line: bool = false }
pub struct After { before_separator: []const Comment, at_end_of_line: []const Comment, leading_next: []const Comment }

fn isJsWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r' || b == 0x0b || b == 0x0c;
}

fn trimJsWhitespaceStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len) {
        if (isJsWhitespace(s[i])) { i += 1; }
        else if (i + 1 < s.len && s[i] == 0xC2 && s[i + 1] == 0xA0) { i += 2; }
        else if (i + 2 < s.len && s[i] == 0xEF && s[i + 1] == 0xBB && s[i + 2] == 0xBF) { i += 3; }
        else { break; }
    }
    return s[i..];
}

fn trimJsWhitespaceEnd(s: []const u8): []const u8 {
    let end = s.len;
    while (end > 0) {
        if (isJsWhitespace(s[end - 1])) { end -= 1; }
        else if (end >= 2 && s[end - 2] == 0xC2 && s[end - 1] == 0xA0) { end -= 2; }
        else { break; }
    }
    return s[0..end];
}

fn trimJsWhitespace(s: []const u8): []const u8 { return trimJsWhitespaceEnd(trimJsWhitespaceStart(s)); }
fn hasPrefixBytes(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[0..p.len], p); }
fn hasSuffixBytes(s: []const u8, p: []const u8): bool { return s.len >= p.len && std.mem.eql(u8, s[s.len - p.len..], p); }
fn containsByte(s: []const u8, target: u8): bool { for (b of s) { if (b == target) return true; } return false; }
fn isAsciiIdentChar(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

pub fn isIgnoreCommentText(trimmed: []const u8, flavor: Flavor): bool {
    if (std.mem.eql(u8, trimmed, "prettier-ignore")) return true;
    return flavor == .Oxfmt && std.mem.eql(u8, trimmed, "oxfmt-ignore");
}

pub fn isIndentableText(content: []const u8): bool {
    let pos: usize = 0;
    while (pos < content.len && content[pos] != '\n') { pos += 1; }
    if (pos >= content.len) return false;
    pos += 1;
    while (pos <= content.len) {
        let line_end = pos;
        while (line_end < content.len && content[line_end] != '\n') { line_end += 1; }
        let line = content[pos..line_end];
        if (line.len > 0 && line[line.len - 1] == '\r') line = line[0..line.len - 1];
        const trimmed = trimJsWhitespaceStart(line);
        const is_last = line_end >= content.len;
        if (!(trimmed.len > 0 && trimmed[0] == '*') && !(trimmed.len == 0 && is_last)) return false;
        if (is_last) break;
        pos = line_end + 1;
    }
    return true;
}

pub fn isTypeCastText(content: []const u8): bool {
    let i: usize = 0;
    while (i < content.len) : (i += 1) {
        if (content[i] != '@') continue;
        const rest = content[i + 1..];
        if (hasPrefixBytes(rest, "type")) {
            if (rest.len == 4 || !isAsciiIdentChar(rest[4])) return true;
        } else if (hasPrefixBytes(rest, "satisfies")) {
            if (rest.len == 9 || !isAsciiIdentChar(rest[9])) return true;
        }
    }
    return false;
}

fn isPreviousLineEmpty(src: []const u8, offset: usize): bool {
    let i = if (offset <= src.len) offset else src.len;
    while (i > 0 && (src[i - 1] == ' ' || src[i - 1] == '\t')) { i -= 1; }
    if (i == 0 || src[i - 1] != '\n') return false;
    i -= 1;
    if (i > 0 && src[i - 1] == '\r') i -= 1;
    while (i > 0 && (src[i - 1] == ' ' || src[i - 1] == '\t')) { i -= 1; }
    return i > 0 && src[i - 1] == '\n';
}

pub fn commentContent(c: Comment, src: []const u8): []const u8 {
    const start = (c.start as usize) + 2;
    const sub: u32 = if (c.kind == .Line) 0 else 2;
    const end = if (c.end >= sub) (c.end - sub) as usize else 0;
    return if (start > end || end > src.len) "" else src[start..end];
}

/// False if it affects how the code around it is printed.
pub fn isInert(c: Comment, src: []const u8, flavor: Flavor): bool {
    const content = commentContent(c, src);
    const trimmed_start = trimJsWhitespaceStart(content);
    if (trimmed_start.len == 0) return true;
    const first = trimmed_start[0];
    if (first != 'p' && first != 'o') return true;
    return !isIgnoreCommentText(trimJsWhitespace(content), flavor);
}

/// True if `comment` is printed as it is on a line that starts with `indentation`.
pub fn isCommentSettled(c: Comment, src: []const u8, indentation: []const u8, flavor: Flavor): bool {
    const s = c.start as usize; const e = c.end as usize;
    const text = if (s <= e && e <= src.len) src[s..e] else "";
    if (!isInert(c, src, flavor)) return false;
    if (c.kind == .Line) return trimJsWhitespaceEnd(text).len == text.len;
    if (!isIndentableText(commentContent(c, src))) return true;
    let pos: usize = 0;
    while (pos < text.len && text[pos] != '\n') { pos += 1; }
    if (trimJsWhitespaceEnd(text[0..pos]).len != pos) return false;
    while (pos < text.len) {
        pos += 1;
        let line_end = pos;
        while (line_end < text.len && text[line_end] != '\n') { line_end += 1; }
        const line = text[pos..line_end];
        if (!hasPrefixBytes(line, indentation)) return false;
        const after_indent = line[indentation.len..];
        if (!hasPrefixBytes(after_indent, " *")) return false;
        const rest = after_indent[2..];
        if (trimJsWhitespaceEnd(rest).len != rest.len) return false;
        pos = line_end;
    }
    return true;
}

pub const VoidFn = *const fn (*!?) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListOfFn = *const fn (*!?, Node) []const Id; pub const StrFn = *const fn (*!?, []const u8) void;
pub const LineModeFn = *const fn (*!?, LineMode) void; pub const LinesAfterFn = *const fn (*!?, u32) u32;
pub const BetweenCb = *const fn (*!?, *CommentsEmitter, Id, Id, Span?) void;
pub const ItemCb = *const fn (*!?, *CommentsEmitter, Id) void;
pub const AfterCb = *const fn (*!?, *CommentsEmitter, Id, bool) void;

pub struct CommentCbArgs {
    id: Id = NONE, single: Comment = Comment{}, comments: []const Comment = undefined,
    leading: []const Comment = undefined, before_sep: []const Comment = undefined,
    at_eol: []const Comment = undefined, item_cb: ItemCb? = null, item_ctx: *!? = null,
}

pub const CommCb = *const fn (*CommentsEmitter, CommentCbArgs) void;
pub const WrapFn = *const fn (*!?, *CommentsEmitter, CommentCbArgs, CommCb) void;

pub struct CommentsHooks {
    ctx: *!? = null, give_up_fn: VoidFn? = null, node_fn: NodeFn? = null, kind_fn: KindFn? = null,
    list_of_fn: ListOfFn? = null, is_chain_root_fn: IdBoolFn? = null, lines_after_fn: LinesAfterFn? = null,
    text_fn: StrFn? = null, token_fn: StrFn? = null, space_fn: VoidFn? = null, boundary_fn: VoidFn? = null,
    hard_line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null, expand_parent_fn: VoidFn? = null,
    may_break_fn: VoidFn? = null, line_suffix_fn: WrapFn? = null, group_fn: WrapFn? = null,
    soft_block_indent_fn: WrapFn? = null, block_indent_fn: WrapFn? = null,
}

fn cbTrailingOne(e: *CommentsEmitter, args: CommentCbArgs) { e.trailingComment(args.single); }
fn cbDanglingInner(e: *CommentsEmitter, args: CommentCbArgs) {
    e.commentsOnTheirOwnLines(args.comments);
    if (args.comments.len > 0 && args.comments[args.comments.len - 1].kind == .Line) e.hardLine();
}
fn cbDanglingGroup(e: *CommentsEmitter, args: CommentCbArgs) { e.softBlockIndent(args, cbDanglingInner); }
fn cbJsxBraces(e: *CommentsEmitter, args: CommentCbArgs) { e.commentsOnTheirOwnLines(args.comments); }
fn cbItemPlain(e: *CommentsEmitter, args: CommentCbArgs) { if (f := args.item_cb) f(args.item_ctx, e, args.id); }
fn cbItemWithComments(e: *CommentsEmitter, args: CommentCbArgs) {
    e.leadingComments(args.leading);
    if (f := args.item_cb) f(args.item_ctx, e, args.id);
    for (c of args.before_sep) { e.space(); e.comment(c); }
    e.trailingComments(args.at_eol);
}

fn partitionPointSlice(cs: []const Comment, offset: u32): usize {
    let lo: usize = 0; let hi: usize = cs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (cs[mid].start < offset) { lo = mid + 1; } else { hi = mid; }
    }
    return lo;
}

fn commentsBetweenSlice(cs: []const Comment, from_pos: u32, to_pos: u32): []const Comment {
    const first = partitionPointSlice(cs, from_pos);
    const rest = cs[first..];
    let count: usize = 0;
    while (count < rest.len && rest[count].start < to_pos) { count += 1; }
    return rest[0..count];
}

pub struct CommentsEmitter {
    src: []const u8 = "", comments: []const Comment = undefined, flavor: Flavor = .Prettier,
    is_typescript: bool = false, flat: FlatState = .Off, hooks: CommentsHooks = CommentsHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn listOf(target: Node): []const Id {
        if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, target);
        let empty: [0]Id = undefined; return empty[0..0];
    }
    fn isChainRoot(id: Id): bool { if (f := _.hooks.is_chain_root_fn) return f(_.hooks.ctx, id); return false; }
    fn linesAfter(offset: u32): u32 { if (f := _.hooks.lines_after_fn) return f(_.hooks.ctx, offset); return 0; }
    fn slice(start: u32, end: u32): []const u8 {
        const s = start as usize; const e = end as usize;
        return if (s > e || e > _.src.len) "" else _.src[s..e];
    }
    fn isFlat(): bool { return _.flat != .Off; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn text(*_, s: []const u8) { if (f := _.hooks.text_fn) f(_.hooks.ctx, s); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }
    fn hardLine(*_) { if (f := _.hooks.hard_line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, mode: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, mode); }
    fn expandParent(*_) { if (f := _.hooks.expand_parent_fn) f(_.hooks.ctx); }
    fn mayBreak(*_) { if (f := _.hooks.may_break_fn) f(_.hooks.ctx); }

    fn lineSuffix(*_, args: CommentCbArgs, cb: CommCb) {
        if (f := _.hooks.line_suffix_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }
    fn group(*_, args: CommentCbArgs, cb: CommCb) {
        if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }
    fn groupIf(*_, cond: bool, args: CommentCbArgs, cb: CommCb) { if (cond) { _.group(args, cb); } else { cb(_, args); } }
    fn softBlockIndent(*_, args: CommentCbArgs, cb: CommCb) {
        if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }
    fn blockIndent(*_, args: CommentCbArgs, cb: CommCb) {
        if (f := _.hooks.block_indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }

    fn partitionPoint(offset: u32): usize { return partitionPointSlice(_.comments, offset); }
    fn commentsBetween(from_pos: u32, to_pos: u32): []const Comment { return commentsBetweenSlice(_.comments, from_pos, to_pos); }

    fn comment(*_, c: Comment) {
        const txt = _.slice(c.start, c.end);
        if (!isInert(c, _.src, _.flavor)) { _.giveUp(); }
        else if (c.kind == .Line) { _.text(trimJsWhitespaceEnd(txt)); }
        else if (isIndentableText(commentContent(c, _.src))) {
            _.boundary();
            let pos: usize = 0;
            while (pos < txt.len && txt[pos] != '\n') { pos += 1; }
            _.text(trimJsWhitespaceEnd(txt[0..pos]));
            while (pos < txt.len) {
                pos += 1;
                let line_end = pos;
                while (line_end < txt.len && txt[line_end] != '\n') { line_end += 1; }
                const line = txt[pos..line_end];
                if (hasSuffixBytes(line, "  ")) _.giveUp();
                _.hardLine(); _.token(" "); _.text(trimJsWhitespace(line));
                pos = line_end;
            }
        } else { _.text(txt); }
    }

    fn looksLikeTypeCast(c: Comment): bool {
        const content = commentContent(c, _.src);
        return c.kind == .Block && content.len > 0 && content[0] == '*' && isTypeCastText(content);
    }

    fn endsLine(c: Comment): bool { return c.kind == .Line || _.linesAfter(c.end) > 0; }
    fn hasLineBreakAfter(cs: []const Comment): bool { for (it of cs) { if (_.endsLine(it)) return true; } return false; }

    fn hasIndentableBlock(cs: []const Comment): bool {
        for (it of cs) {
            const content = commentContent(it, _.src);
            if (it.kind == .Block && containsByte(content, '\n') && isIndentableText(content)) return true;
        }
        return false;
    }

    /// The comments that only whitespace separates from `at` and from each other.
    fn commentsBefore(at_init: u32): []const Comment {
        let at = at_init;
        const end = _.partitionPoint(at);
        const before = _.comments[0..end];
        let count: usize = 0;
        while (count < before.len) {
            const it = before[before.len - 1 - count];
            const gap = _.slice(it.end, at);
            at = it.start;
            let all_ws = true;
            for (b of gap) {
                if (b != ' ' && b != '\t' && b != '\n' && b != '\r' && b != 0x0c) { all_ws = false; break; }
            }
            if (!all_ws) break;
            count += 1;
        }
        return before[end - count..];
    }

    fn outerStart(n: Node): u32 {
        const prev = if (n.start > 0) n.start - 1 else 0;
        const before = _.slice(prev, n.start);
        const has_paren = n.has(Flag.PARENS) && before.len == 1 && before[0] == '(';
        return if (has_paren && n.start > 0) n.start - 1 else n.start;
    }

    fn commentsLeading(parent: Node, id: Id): []const Comment {
        if (!parent.has(Flag.COMMENT)) { let empty: [0]Comment = undefined; return empty[0..0]; }
        return _.commentsBefore(_.outerStart(_.node(id)));
    }

    fn commentsInParentheses(*_, parent: Id, id: Id): []const Comment {
        const pnode = _.node(parent); const n = _.node(id);
        let empty: [0]Comment = undefined;
        if (!pnode.has(Flag.COMMENT) || !n.has(Flag.PARENS)) return empty[0..0];
        const cs = _.commentsBefore(n.start);
        let all_first = true;
        for (it of cs) { if (!it.is_first_on_line) { all_first = false; break; } }
        if (_.hasIndentableBlock(cs) || !all_first) _.giveUp();
        return cs;
    }

    fn lineCommentAfter(parent: Node, id: Id, gap: []const u8): []const Comment {
        let empty: [0]Comment = undefined;
        if (!parent.has(Flag.COMMENT)) return empty[0..0];
        const n = _.node(id);
        const end = n.end + (if (n.has(Flag.PARENS)) @as(u32, 1) else @as(u32, 0));
        const start = end + (gap.len as u32) + 1;
        const seg = _.slice(end, start + 2);
        if (!hasPrefixBytes(seg, gap)) return empty[0..0];
        return if (std.mem.eql(u8, seg[gap.len..], " //")) _.commentsBetween(start, start + 1) else empty[0..0];
    }

    fn leadingCommentsOf(*_, id: Id, cs: []const Comment) {
        if (cs.len > 0) { _.checkOwnerOfLeadingComments(id, cs); _.leadingComments(cs); }
    }

    fn commentsAfterOperator(*_, id: Id, cs: []const Comment) {
        if (cs.len > 0 && cs[0].kind == .Line) {
            _.checkOwnerOfLeadingComments(id, cs); _.leadingComment(cs[0]); _.leadingComments(cs[1..]);
        } else { _.leadingCommentsOf(id, cs); }
    }

    fn checkOwnerOfLeadingComments(*_, id: Id, cs: []const Comment) {
        const start_idx = _.outerStart(_.node(id)) as usize;
        let has_rule = false;
        if (start_idx < _.src.len) {
            const ch = _.src[start_idx];
            if (ch == '(') { for (it of cs) { if (_.looksLikeTypeCast(it)) { has_rule = true; break; } } }
            else if (ch == '`') { for (it of cs) { if (it.kind == .Block) { has_rule = true; break; } } }
        }
        if (has_rule || _.isChainExpressionWithoutComments(id)) _.giveUp();
    }

    fn isChainExpressionWithoutComments(id: Id): bool {
        return _.is_typescript && _.flavor == .Prettier && _.isChainRoot(id);
    }

    fn leadingComments(*_, cs: []const Comment) {
        for (c of cs) {
            if (!c.is_first_on_line && _.endsLine(c)) { _.giveUp(); return; }
            _.leadingComment(c);
        }
    }

    fn leadingComment(*_, c: Comment) {
        _.comment(c);
        const lines = _.linesAfter(c.end);
        if (lines == 0) { _.space(); } else if (lines == 1) { _.hardLine(); } else { _.lineOf(.Empty); }
    }

    fn trailingComments(*_, cs: []const Comment) {
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            const c = cs[i];
            if (!c.is_first_on_line && (i > 0 || c.kind == .Block)) { _.giveUp(); return; }
            _.lineSuffix(CommentCbArgs{ single: c }, cbTrailingOne);
            _.expandParent();
        }
    }

    fn flushTrailingComments(*_, cs: []const Comment) {
        if (_.flat == .On && cs.len > 0) { _.mayBreak(); for (it of cs) { _.trailingComment(it); } }
    }

    fn trailingComment(*_, c: Comment) {
        if (!c.is_first_on_line) { _.space(); }
        else if (isPreviousLineEmpty(_.src, c.start as usize)) { _.lineOf(.Empty); }
        else { _.hardLine(); }
        _.comment(c);
    }

    fn commentsOnTheirOwnLines(*_, cs: []const Comment) {
        let i: usize = 0;
        while (i < cs.len) : (i += 1) {
            const c = cs[i];
            if (i > 0) { if (!c.is_first_on_line) { _.giveUp(); return; } _.hardLine(); }
            _.comment(c);
        }
    }

    /// In `{}` or `[]`
    fn danglingComments(*_, id: Id) {
        const n = _.node(id);
        if (_.isFlat() || !n.has(Flag.COMMENT)) return;
        const all_cs = _.comments;
        const cs = commentsBetweenSlice(all_cs, n.start, n.end);
        const parent = _.node(n.parent);
        const affects_parent = switch (parent.kind) {
            .JsxContainer, .JsxSpreadAttr, .Unary, .Await, .Extends, .Template, .TemplateType => true,
            else => parent.a == id && parent.has(Flag.COMPUTED),
        };
        let has_cast = false;
        for (it of cs) { if (_.looksLikeTypeCast(it)) { has_cast = true; break; } }
        if ((affects_parent && _.flavor == .Prettier) || has_cast) { _.giveUp(); return; }
        _.group(CommentCbArgs{ comments: cs }, cbDanglingGroup);
    }

    fn commentsInJsxBraces(*_, id: Id) {
        const n = _.node(id);
        if (_.isFlat() || !n.has(Flag.COMMENT)) return;
        const all_cs = _.comments;
        const cs = commentsBetweenSlice(all_cs, n.start, n.end);
        let has_line = false;
        for (it of cs) { if (it.kind == .Line) { has_line = true; break; } }
        if (has_line) { _.blockIndent(CommentCbArgs{ comments: cs }, cbJsxBraces); }
        else { _.commentsOnTheirOwnLines(cs); }
    }

    fn hasCommentsAroundItems(owner: Id): bool {
        const n = _.node(owner); return n.has(Flag.COMMENT) && _.findCommentsAroundItems(n);
    }

    fn findCommentsAroundItems(owner: Node): bool {
        let from_pos = owner.start;
        for (id of _.listOf(owner)) {
            const item = _.node(id);
            if (containsByte(_.slice(from_pos, item.start), '/')) return true;
            from_pos = item.end;
        }
        return containsByte(_.slice(from_pos, owner.end), '/');
    }

    fn commentsAfterItem(owner: Node, id: Id, next: Id?): After {
        const end = _.node(id).end;
        const limit = if (nx := next) _.node(nx).start else owner.end;
        let rest = _.commentsBetween(end, limit);
        let empty: [0]Comment = undefined;
        let before_sep: []const Comment = empty[0..0];
        if (rest.len > 0 && owner.kind == .Args && rest[0].kind == .Block
            && rest[0].start == end + 1 && !rest[0].is_first_on_line)
        {
            before_sep = rest[0..1]; rest = rest[1..];
        }
        let split_len = rest.len;
        if (next != null && owner.kind != .Specifiers && owner.kind != .Union) {
            split_len = 0;
            while (split_len < rest.len && !rest[split_len].is_first_on_line && _.endsLine(rest[split_len])) {
                split_len += 1;
            }
        }
        return After{ before_separator: before_sep, at_end_of_line: rest[0..split_len], leading_next: rest[split_len..] };
    }

    fn commentsAfterUnionMember(*_, union_node: Node, id: Id, next: Id?) {
        const cs = _.commentsAfterItem(union_node, id, next).at_end_of_line;
        if (cs.len == 0) return;
        let has_cast = false;
        for (it of cs) { if (_.looksLikeTypeCast(it)) { has_cast = true; break; } }
        if (_.node(id).has(Flag.PARENS) || has_cast) { _.giveUp(); return; }
        _.trailingComments(cs); _.flushTrailingComments(cs);
    }

    fn items(*_, owner: Id, open: u32, cb_ctx: *!?, between_cb: BetweenCb, item_cb: ItemCb, after_cb: AfterCb) {
        const n = _.node(owner); const list = _.listOf(n);
        const has_comments = n.has(Flag.COMMENT);
        const is_array = n.kind == .Array || n.kind == .ArrayPattern;
        let empty: [0]Comment = undefined;
        let leading: []const Comment = if (has_comments && list.len > 0) _.commentsBetween(open, _.node(list[0]).start) else empty[0..0];
        let previous: Id = NONE;
        let i: usize = 0;
        while (i < list.len) : (i += 1) {
            const id = list[i];
            if (i > 0) {
                const first_span: Span? = if (leading.len > 0) Span{ start: leading[0].start, end: leading[0].end } else null;
                between_cb(cb_ctx, _, previous, id, first_span);
            }
            const next: Id? = if (i + 1 < list.len) list[i + 1] else null;
            const is_grouped = switch (_.kind(id)) {
                .Hole => false,
                .Spread => if (n.has(Flag.TARGET)) false else (is_array || (has_comments && n.kind == .Tuple)),
                else => is_array || (has_comments && n.kind == .Tuple),
            };
            if (!has_comments) {
                _.groupIf(is_grouped, CommentCbArgs{ id: id, item_cb: item_cb, item_ctx: cb_ctx }, cbItemPlain);
                after_cb(cb_ctx, _, id, next == null);
            } else {
                const following = _.commentsAfterItem(n, id, next);
                _.checkOwnerOfComments(n, id, leading, following);
                _.groupIf(is_grouped, CommentCbArgs{
                    id: id, leading: leading, before_sep: following.before_separator,
                    at_eol: following.at_end_of_line, item_cb: item_cb, item_ctx: cb_ctx,
                }, cbItemWithComments);
                after_cb(cb_ctx, _, id, next == null);
                _.flushTrailingComments(following.at_end_of_line);
                leading = following.leading_next;
            }
            previous = id;
        }
    }

    fn checkOwnerOfComments(*_, list_node: Node, item: Id, leading: []const Comment, after: After) {
        const has_trailing = after.before_separator.len > 0 || after.at_end_of_line.len > 0;
        if (leading.len == 0 && !has_trailing) return;
        const n = _.node(item);
        const kind_rule = switch (n.kind) {
            .Jsx => n.has(Flag.PARENS) || (list_node.kind != .Args && list_node.kind != .Array),
            .Intersection, .Hole, .Union => true,
            else => false,
        };
        let all_leading_first = true;
        for (it of leading) { if (!it.is_first_on_line) { all_leading_first = false; break; } }
        const list_allows_inline = list_node.kind == .Args || list_node.kind == .Params || list_node.kind == .Array;
        let all_trailing_end_line = true; let any_trailing_cast = false;
        for (it of after.before_separator) {
            if (!_.endsLine(it)) all_trailing_end_line = false;
            if (_.looksLikeTypeCast(it)) any_trailing_cast = true;
        }
        for (it of after.at_end_of_line) {
            if (!_.endsLine(it)) all_trailing_end_line = false;
            if (_.looksLikeTypeCast(it)) any_trailing_cast = true;
        }
        if (kind_rule || (has_trailing && n.has(Flag.PARENS))
            || (after.before_separator.len > 0 && after.at_end_of_line.len > 0)
            || (!list_allows_inline && !all_leading_first)
            || (list_node.kind == .Specifiers && !all_trailing_end_line) || any_trailing_cast)
        {
            _.giveUp(); return;
        }
        _.checkOwnerOfLeadingComments(item, leading);
    }
}
