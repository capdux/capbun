// Source: bun-v1.5.0 src/sema/parser/parser/pure_calls.rs | Eco: standalone
//! Marks call/new chains preceded by `/* @__PURE__ */` or `/* #__PURE__ */` comments as pure.

pub type ExprId = u32;
pub type CallId = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 0;

pub struct Comment { start: u32 = 0, end: u32 = 0, next_token_start: u32 = 0 }
pub struct Call { callee: ExprId = EXPR_NONE, is_pure: bool = false }
pub struct ParenSpan { inner: ExprId = EXPR_NONE, open: u32 = 0, close: u32 = 0 }
pub struct Expr { pos: u32 = 0, kind: ExprKind = .Other, flags: u32 = 0 }
pub union(enum) ExprKind {
    Dot: ExprId, Index: ExprId, Call: CallId, New: CallId, TaggedTemplate: CallId,
    NonNull: ExprId, Instantiation: ExprId, As: ExprId, AsConst: ExprId, Other,
}

pub const HasPureMarkFn = *const fn ([]const u8, Comment) bool;
pub const SkipTypeAssertionsFn = *const fn (*!?, ExprId) ExprId;

pub struct FileBuilderView {
    ctx: *!? = null,
    exprs: []const Expr = [],
    calls: []Call = [],
    comments: []const Comment = [],
    parens: []const ParenSpan = [],
    has_pure_mark_fn: HasPureMarkFn,
    skip_type_assertions_fn: SkipTypeAssertionsFn? = null,

    fn skipTypeAssertions(e: ExprId): ExprId {
        if (f := _.skip_type_assertions_fn) return f(_.ctx, e);
        return e;
    }

    fn exprFlags(e: ExprId): u32 {
        const idx: usize = @intCast(e);
        return if (idx < _.exprs.len) _.exprs[idx].flags else 0;
    }
}

struct U32Vec {
    ptr: ([*]u32)? = null, len: usize = 0, cap: usize = 0,

    fn push(*_, val: u32) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr;
                _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = val; }
        _.len += 1;
    }

    fn slice(): []const u32 {
        if (p := _.ptr) return unsafe { p[0.._.len] };
        return [];
    }

    ~init() {
        if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } }
        _.ptr = null; _.len = 0; _.cap = 0;
    }
}

fn binarySearchU32(sorted: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return mid;
        if (sorted[mid] < target) lo = mid + 1 else hi = mid;
    }
    return null;
}

fn annotatedTokenStarts(comments: []const Comment, text: []const u8, has_mark: HasPureMarkFn): U32Vec {
    let starts = U32Vec{};
    for (comment of comments) {
        const token = comment.next_token_start;
        const dup = starts.len > 0 && unsafe { starts.ptr.?[starts.len - 1] } == token;
        if (!dup && has_mark(text, comment)) starts.push(token);
    }
    return move starts;
}

fn isChainLink(kind: ExprKind): bool {
    return switch (kind) {
        .Dot, .Index, .Call, .New, .TaggedTemplate, .NonNull, .Instantiation => true,
        else => false,
    };
}

fn previousLink(file: FileBuilderView, link: ExprId): ExprId? {
    const idx: usize = @intCast(link);
    if (idx >= file.exprs.len) return null;
    const prev: ExprId = switch (file.exprs[idx].kind) {
        .Call c => if (@as(usize, @intCast(c)) < file.calls.len) file.calls[@as(usize, @intCast(c))].callee else return null,
        .New c => if (@as(usize, @intCast(c)) < file.calls.len) file.calls[@as(usize, @intCast(c))].callee else return null,
        .TaggedTemplate c => if (@as(usize, @intCast(c)) < file.calls.len) file.calls[@as(usize, @intCast(c))].callee else return null,
        .Dot obj => obj,
        .Index obj => obj,
        .NonNull inner => inner,
        .Instantiation inner => inner,
        else => return null,
    };
    const in_parens = (file.exprFlags(prev) & EXPR_FLAG_PARENTHESIZED) != 0;
    return if (prev != EXPR_NONE && !in_parens) prev else null;
}

fn markChain(file: *FileBuilderView, chain_end: ExprId) {
    let link = chain_end;
    while (link != EXPR_NONE && @as(usize, @intCast(link)) < file.exprs.len) {
        switch (file.exprs[@as(usize, @intCast(link))].kind) {
            .NonNull inner => link = inner,
            .Instantiation inner => link = inner,
            else => break,
        }
    }
    if (link == EXPR_NONE || @as(usize, @intCast(link)) >= file.exprs.len) return;
    switch (file.exprs[@as(usize, @intCast(link))].kind) { .Call, .New => {}, else => { return; } }
    while (true) {
        if (@as(usize, @intCast(link)) < file.exprs.len) {
            switch (file.exprs[@as(usize, @intCast(link))].kind) {
                .Call c => { if (@as(usize, @intCast(c)) < file.calls.len) file.calls[@as(usize, @intCast(c))].is_pure = true; },
                .New c => { if (@as(usize, @intCast(c)) < file.calls.len) file.calls[@as(usize, @intCast(c))].is_pure = true; },
                else => {},
            }
        }
        if (prev := previousLink(file.*, link)) { link = prev; } else return;
    }
}

fn startWithParentheses(file: FileBuilderView, e: ExprId): u32 {
    let outermost: u32? = null;
    for (p of file.parens) { if (p.inner == e) outermost = p.open; }
    if (open := outermost) return open;
    const idx: usize = @intCast(e);
    return if (idx < file.exprs.len) file.exprs[idx].pos else 0;
}

fn operandOfLeadingCast(file: FileBuilderView, text: []const u8, cast: Expr): ExprId? {
    const operand: ExprId = switch (cast.kind) { .As op => op, .AsConst op => op, else => return null };
    const pos: usize = @intCast(cast.pos);
    return if (pos < text.len && text[pos] == '<' && cast.pos < startWithParentheses(file, operand)) operand else null;
}

pub fn markPureCalls(file: *FileBuilderView, text: []const u8) {
    if (file.calls.len == 0) return;
    const starts_vec = annotatedTokenStarts(file.comments, text, file.has_pure_mark_fn);
    const starts = starts_vec.slice();
    if (starts.len == 0) return;
    let chain_ends = U32Vec{};
    let i: usize = 0;
    while (i < starts.len) : (i += 1) chain_ends.push(EXPR_NONE);
    let behind_casts = U32Vec{};
    let idx: usize = 0;
    while (idx < file.exprs.len) : (idx += 1) {
        const expr = file.exprs[idx];
        if (isChainLink(expr.kind)) {
            if (at := binarySearchU32(starts, expr.pos)) unsafe { chain_ends.ptr.?[at] = @as(u32, @intCast(idx)); }
        } else if (operand := operandOfLeadingCast(file.*, text, expr)) {
            behind_casts.push(startWithParentheses(file.*, operand));
            if (at := binarySearchU32(starts, expr.pos)) unsafe { chain_ends.ptr.?[at] = file.skipTypeAssertions(operand); }
        }
    }
    for (p of file.parens) {
        if (at := binarySearchU32(starts, p.open)) {
            if (unsafe { chain_ends.ptr.?[at] } == EXPR_NONE) unsafe { chain_ends.ptr.?[at] = file.skipTypeAssertions(p.inner); }
        }
    }
    for (start of behind_casts.slice()) {
        if (at := binarySearchU32(starts, start)) unsafe { chain_ends.ptr.?[at] = EXPR_NONE; }
    }
    for (ce of chain_ends.slice()) markChain(file, ce);
}
