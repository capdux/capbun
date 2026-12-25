// Source: bun-v1.5.0 src/sema/parser/parser/ahead.rs | Eco: standalone
//! Parses a long declaration file in stretches that can be spliced into the main parser.

pub type StmtId = u32;
pub type Comment = u64;
pub type CommentDirective = u64;
pub const U32_MAX: u32 = 0xFFFF_FFFF;

/// Shorter texts are parsed by one thread.
pub const SHORTEST_TEXT: usize = 128 << 10;
pub const MAX_SHARED_TEXT: usize = 1 << 30;
pub const MIN_SHARE: usize = 48 << 10;
pub const MAX_SHARE: usize = 256 << 10;

pub enum Language: u8 { Js, Ts, Declaration }
pub enum Rejection: u8 { None, Unsupported }

pub struct AheadOptions {
    may_use_helpers: bool = false,
    language: Language = .Js,
    is_default_dialect: bool = true,
    has_part: bool = false,
    recovers: bool = false,
    attach_comments: bool = false,
    compiles: bool = false,
    skips_function_blocks: bool = false,
    reads_module_statements_alone: bool = false,
    drops_comments: bool = false,
}

pub struct Place { at: u32, is_in_namespace: bool }
pub struct TextSpan { start: u32, end: u32 }
pub struct StretchHandle { id: u32 = 0, stmt_count: u32 = 0 }
pub struct StretchResult { parsed: ParsedAhead? = null, end_pos: u32 = 0 }

pub struct ParsedAhead {
    start_pos: u32, end_pos: u32, context: u32, nodes: StretchHandle,
    comments: []const Comment = [], comment_directives: []const CommentDirective = [], ignore_comments: []const TextSpan = [],
}

pub struct ParsedAheadQueue {
    ptr: ([*]ParsedAhead)? = null,
    head: usize = 0,
    len_val: usize = 0,
    cap_val: usize = 0,

    fn is_empty(): bool { return _.len_val == 0; }

    fn front(): ParsedAhead? {
        if (_.len_val == 0) return null;
        return unsafe { _.ptr.?[_.head] };
    }

    fn push(*_, item: ParsedAhead) {
        if (_.head + _.len_val == _.cap_val) {
            if (_.head > 0 && _.len_val * 2 <= _.cap_val) {
                let i: usize = 0;
                while (i < _.len_val) : (i += 1) {
                    unsafe { _.ptr.?[i] = _.ptr.?[_.head + i]; }
                }
                _.head = 0;
            } else {
                const new_cap: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
                unsafe {
                    let mem = std.heap.c_allocator.alloc(ParsedAhead, new_cap) catch @panic("OOM");
                    let i: usize = 0;
                    while (i < _.len_val) : (i += 1) { mem[i] = _.ptr.?[_.head + i]; }
                    if (_.cap_val > 0) std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]);
                    _.ptr = mem.ptr;
                    _.head = 0;
                    _.cap_val = mem.len;
                }
            }
        }
        unsafe { _.ptr.?[_.head + _.len_val] = item; }
        _.len_val += 1;
    }

    fn pop_front(*_): ParsedAhead? {
        if (_.len_val == 0) return null;
        const item = unsafe { _.ptr.?[_.head] };
        _.head += 1;
        _.len_val -= 1;
        if (_.len_val == 0) _.head = 0;
        return item;
    }

    ~init() {
        if (_.cap_val > 0) {
            unsafe { std.heap.c_allocator.free(_.ptr.?[0.._.cap_val]); }
            _.ptr = null;
            _.head = 0;
            _.len_val = 0;
            _.cap_val = 0;
        }
    }
}

pub struct AheadHost {
    ctx: *!? = null,
    parse_stretch_fn: *const fn (*!?, []const u8, AheadOptions, Place, u32) StretchResult,
    append_stretches_fn: *const fn (*!?, []const StretchHandle) []const StmtId,
}

/// A field of the parser holding pre-parsed declaration stretches.
pub struct Ahead {
    /// From here on a list of declarations calls `take_parsed_ahead` before each statement.
    next: u32 = U32_MAX,
    /// In the order of the text.
    parsed: ParsedAheadQueue = ParsedAheadQueue{},

    static fn init(): Ahead {
        return Ahead{ next: U32_MAX, parsed: ParsedAheadQueue{} };
    }

    /// How much of `text` a thread takes at a time, if several parse it.
    static fn share_of(text: []const u8, options: AheadOptions, helpers_available: bool): usize? {
        const is_shared = text.len >= SHORTEST_TEXT
            && text.len < MAX_SHARED_TEXT
            && options.may_use_helpers
            && options.language == .Declaration
            && options.is_default_dialect
            && !options.has_part
            && !(options.recovers
                || options.attach_comments
                || options.compiles
                || options.skips_function_blocks
                || options.reads_module_statements_alone)
            && helpers_available;
        if (!is_shared) return null;
        return std.math.clamp(text.len / 12, MIN_SHARE, MAX_SHARE);
    }

    static fn parse(text: []const u8, options: AheadOptions, host: AheadHost, share: usize): Ahead {
        let places_ptr: ([*]Place)? = null;
        let places_len: usize = 0;
        let places_cap: usize = 0;
        defer {
            if (places_cap > 0) unsafe { std.heap.c_allocator.free(places_ptr.?[0..places_cap]); }
        }
        let cur = place_from(text, 0);
        while (p := cur) {
            if (places_len == places_cap) {
                const new_cap: usize = if (places_cap == 0) 16 else places_cap * 2;
                unsafe {
                    const mem = if (places_cap == 0)
                        std.heap.c_allocator.alloc(Place, new_cap) catch @panic("OOM")
                    else
                        std.heap.c_allocator.realloc(places_ptr.?[0..places_cap], new_cap) catch @panic("OOM");
                    places_ptr = mem.ptr;
                    places_cap = mem.len;
                }
            }
            unsafe { places_ptr.?[places_len] = p; }
            places_len += 1;
            cur = place_from(text, @as(usize, p.at) + share);
        }
        let queue = ParsedAheadQueue{};
        let idx: usize = 0;
        while (idx < places_len) : (idx += 1) {
            const until: u32 = if (idx + 1 < places_len) unsafe { places_ptr.?[idx + 1].at } else @intCast(text.len);
            let place: Place? = unsafe { places_ptr.?[idx] };
            let iter: usize = 0;
            while (iter < 8) : (iter += 1) {
                if (place == null) break;
                const start_place = place.?;
                if (@as(usize, start_place.at) + share / 16 >= @as(usize, until)) break;
                const res = host.parse_stretch_fn(host.ctx, text, options, start_place, until);
                if (item := res.parsed) queue.push(item);
                place = place_from(text, @as(usize, res.end_pos) + 1);
            }
        }
        let first_next: u32 = U32_MAX;
        if (f := queue.front()) first_next = f.start_pos;
        return Ahead{ next: first_next, parsed: move queue };
    }

    fn is_empty(): bool { return _.parsed.is_empty(); }
}

/// The first `}` or `;` that ends a line and comes before what looks like a declaration.
pub fn place_from(text: []const u8, first: usize): Place? {
    let start_idx = first;
    while (start_idx < text.len) {
        const rel_opt = std.mem.indexOfScalar(u8, text[start_idx..], '\n');
        if (rel_opt == null) return null;
        const line_feed = start_idx + rel_opt.?;
        start_idx = line_feed + 1;
        let line = text[0..line_feed];
        if (line.len > 0 && line[line.len - 1] == '\r') line = line[0..line.len - 1];
        if (line.len < first || line.len == 0) continue;
        const tail = line[line.len - 1];
        if (tail != '}' && tail != ';') continue;
        const next_opt = skip_trivia(text, start_idx);
        if (next_opt == null) continue;
        const next_pos = next_opt.?;
        if (is_declaration(text[next_pos..])) {
            return Place{
                at: @intCast(line.len),
                is_in_namespace: text[next_pos - 1] != '\n',
            };
        }
    }
    return null;
}

pub fn skip_trivia(text: []const u8, start: usize): usize? {
    let at = start;
    while (at < text.len) {
        const b = text[at];
        if (b == ' ' || b == '\t' || b == '\r' || b == '\n') {
            at += 1;
        } else if (b == '/' && at + 1 < text.len && text[at + 1] == '*') {
            const close_opt = std.mem.indexOf(u8, text[at + 2..], "*/");
            if (close_opt == null) return null;
            at += close_opt.? + 4;
        } else if (b == '/' && at + 1 < text.len && text[at + 1] == '/') {
            const nl_opt = std.mem.indexOfScalar(u8, text[at + 2..], '\n');
            if (nl_opt == null) return null;
            at += nl_opt.? + 3;
        } else {
            return at;
        }
    }
    return null;
}

pub fn is_declaration(text: []const u8): bool {
    const keywords: [9][]const u8 = [
        "interface ", "declare ", "export ", "type ", "function ",
        "class ", "namespace ", "const ", "enum ",
    ];
    for (kw of keywords) {
        if (std.mem.startsWith(u8, text, kw) && text.len > kw.len && std.ascii.isAlphabetic(text[kw.len])) {
            return true;
        }
    }
    return false;
}

pub fn is_plain_stretch(
    ctx_before: u32,
    ctx_after: u32,
    flagged_empty: bool,
    private_names_empty: bool,
    has_special_flags: bool,
): bool {
    return ctx_before == ctx_after && flagged_empty && private_names_empty && !has_special_flags;
}

pub struct AheadParser {
    ahead: Ahead = Ahead.init(),
    context: u32 = 0,
    speculations: u32 = 0,
    ctx: *!? = null,
    full_start_fn: *const fn (*!?) u32,
    has_failed_fn: *const fn (*!?) bool,
    is_in_list_close_brace_fn: *const fn (*!?) bool,
    checkpoint_fn: *const fn (*!?) u64,
    rollback_fn: *const fn (*!?, u64) void,
    private_names_len_fn: *const fn (*!?) usize,
    private_names_truncate_fn: *const fn (*!?, usize) void,
    statement_fn: *const fn (*!?) StmtId,
    push_statement_fn: *const fn (*!?, StmtId) void,
    next_tok_fn: *const fn (*!?) void,
    reject_fn: *const fn (*!?, Rejection) void,
    discard_trivia_fn: *const fn (*!?, u32) void,
    append_comments_fn: *const fn (*!?, []const Comment, []const CommentDirective, []const TextSpan) void,
    start_at_fn: *const fn (*!?, u32) void,
    append_stretches_fn: *const fn (*!?, []const StretchHandle) []const StmtId,

    fn stretch(*_, until: u32): u32 {
        _.ahead.next = until;
        _.next_tok_fn(_.ctx);
        while (true) {
            const end_pos = _.full_start_fn(_.ctx);
            if (end_pos >= until || _.has_failed_fn(_.ctx) || !_.is_in_list_close_brace_fn(_.ctx)) {
                return end_pos;
            }
            const cp_mark = _.checkpoint_fn(_.ctx);
            const priv_len = _.private_names_len_fn(_.ctx);
            const stmt = _.statement_fn(_.ctx);
            if (_.has_failed_fn(_.ctx)) {
                _.rollback_fn(_.ctx, cp_mark);
                _.private_names_truncate_fn(_.ctx, priv_len);
                return end_pos;
            }
            _.push_statement_fn(_.ctx, stmt);
        }
    }

    fn may_be_parsed_ahead(general: bool): bool {
        return !general && _.full_start_fn(_.ctx) >= _.ahead.next;
    }

    fn take_parsed_ahead(*_): []const StmtId {
        if (_.ahead.parsed.is_empty()) {
            _.reject_fn(_.ctx, .Unsupported);
            return [];
        }
        const start_pos = _.full_start_fn(_.ctx);
        let end_pos = start_pos;
        let stretches_ptr: ([*]StretchHandle)? = null;
        let stretches_len: usize = 0;
        let stretches_cap: usize = 0;
        defer {
            if (stretches_cap > 0) unsafe { std.heap.c_allocator.free(stretches_ptr.?[0..stretches_cap]); }
        }
        while (true) {
            while (f := _.ahead.parsed.front()) {
                if (f.start_pos >= end_pos) break;
                * = _.ahead.parsed.pop_front();
            }
            const front_opt = _.ahead.parsed.front();
            if (front_opt == null) break;
            const front_item = front_opt.?;
            if (_.speculations != 0 || front_item.start_pos != end_pos || front_item.context != _.context) break;
            const next_item = _.ahead.parsed.pop_front().?;
            if (end_pos == start_pos) _.discard_trivia_fn(_.ctx, start_pos);
            end_pos = next_item.end_pos;
            _.append_comments_fn(_.ctx, next_item.comments, next_item.comment_directives, next_item.ignore_comments);
            if (stretches_len == stretches_cap) {
                const new_cap: usize = if (stretches_cap == 0) 8 else stretches_cap * 2;
                unsafe {
                    const mem = if (stretches_cap == 0)
                        std.heap.c_allocator.alloc(StretchHandle, new_cap) catch @panic("OOM")
                    else
                        std.heap.c_allocator.realloc(stretches_ptr.?[0..stretches_cap], new_cap) catch @panic("OOM");
                    stretches_ptr = mem.ptr;
                    stretches_cap = mem.len;
                }
            }
            unsafe { stretches_ptr.?[stretches_len] = next_item.nodes; }
            stretches_len += 1;
        }
        if (f := _.ahead.parsed.front()) {
            _.ahead.next = @max(f.start_pos, start_pos + 1);
        } else {
            _.ahead.next = U32_MAX;
        }
        if (stretches_len == 0) return [];
        const slice = unsafe { stretches_ptr.?[0..stretches_len] };
        const stmts = _.append_stretches_fn(_.ctx, slice);
        _.start_at_fn(_.ctx, end_pos);
        _.next_tok_fn(_.ctx);
        return stmts;
    }
}
