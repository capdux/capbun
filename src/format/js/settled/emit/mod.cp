// Source: bun-v1.5.0 src/format/js/settled/emit/mod.rs | Eco: standalone

import tree_mod from "../tree.cp";

pub const Id = tree_mod.Id;
pub const K = tree_mod.K;
pub const NONE = tree_mod.NONE;
pub const Node = tree_mod.Node;
pub const Tree = tree_mod.Tree;
pub const Flag = tree_mod.Flag;
pub const OwnedList = tree_mod.OwnedList;

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum Language: u8 { Js, Jsx, Ts, Tsx }
pub enum Semicolons: u8 { Always, AsNeeded }
pub enum TrailingCommas: u8 { All, Es5, None }
pub enum ExpandMode: u8 { Auto, Never }

pub struct Span { start: u32, end: u32 }
pub struct LongLine { start: u32, end: u32 }

/// The statements and comments of a block, a function body or a `case`, checked on their own.
pub struct Hole {
    start: u32,
    end: u32,
    owner: Id,
}

pub struct FlatState {
    is_on: bool = false,
    matches: bool = true,
    skips: bool = false,
    has_group: bool = false,
    depth: u32 = 0,
    flat_from: u32 = std.math.maxInt(u32),

    static fn off(): FlatState { return FlatState{}; }
    fn isFlat(): bool { return _.is_on && _.depth >= _.flat_from; }
    fn canStandIn(start: u32, slice: []const u8): bool {
        * = start;
        return _.matches && slice.len > 0 && std.mem.indexOfScalar(u8, slice, '\n') == null;
    }
}

pub struct EmitterOptions {
    flavor: Flavor = .Prettier,
    language: Language = .Tsx,
    quote: u8 = '"',
    jsx_quote: u8 = '"',
    semicolons: Semicolons = .Always,
    trailing_commas: TrailingCommas = .All,
    bracket_spacing: bool = true,
    bracket_same_line: bool = false,
    expand: ExpandMode = .Auto,
    use_tabs: bool = false,
    indent_width: u32 = 2,
    is_ascii: bool = true,
}

pub struct EmitterSinkVTable {
    clear: *const fn (*!) void,
    write_start_indent: *const fn (*!) void,
    write_hard_line: *const fn (*!) void,
    write_token: *const fn (*!, []const u8) void,
    write_token_if_breaks: *const fn (*!, []const u8) void,
    write_source: *const fn (*!, u32, u32) void,
    write_stand_in: *const fn (*!, u32, u32, FlatState) void,
    emit_statement: *const fn (*Emitter, Id) void,
}

/// Core settled emitter state bridging the compact `Tree` to formatting IR sinks.
pub struct Emitter {
    sink_ctx: *!,
    sink_vt: *const EmitterSinkVTable!,
    tree: *const Tree!,
    src: []const u8,
    long_lines: []const LongLine = [],
    holes: OwnedList<Hole> = OwnedList<Hole>.init(),
    has_given_up: bool = false,
    has_stand_ins: bool = false,
    has_group: bool = false,
    /// No stand-ins are written unless `exact == 0`.
    exact: u32 = 0,
    flat: FlatState = FlatState.off(),
    follow_is_waiting: bool = false,
    follow_forced_breaks: u32 = 0,
    options: EmitterOptions = EmitterOptions{},

    static fn init(
        sink_ctx: *!,
        sink_vt: *const EmitterSinkVTable!,
        tree: *const Tree!,
        src: []const u8,
        options: EmitterOptions,
    ): Emitter {
        return Emitter{
            sink_ctx: sink_ctx,
            sink_vt: sink_vt,
            tree: tree,
            src: src,
            options: options,
        };
    }

    fn node(id: Id): Node { return unsafe { _.tree.node(id) }; }
    fn kind(id: Id): K { return unsafe { _.tree.kind(id) }; }
    fn list(id: Id): []const Id { return unsafe { _.tree.list(id) }; }

    fn slice(start: u32, end: u32): []const u8 {
        const s: usize = @intCast(start);
        const e: usize = @intCast(end);
        if (s > _.src.len || e > _.src.len || s > e) return [];
        return _.src[s..e];
    }

    fn textOf(id: Id): []const u8 {
        const n = _.node(id);
        return _.slice(n.start, n.end);
    }

    fn span(id: Id): Span {
        const n = _.node(id);
        return Span{ start: n.start, end: n.end };
    }

    fn isName(id: Id, name: []const u8): bool {
        return _.kind(id) == .Ident && std.mem.eql(u8, _.textOf(id), name);
    }

    /// Logical AST parent skipping transparent `Args` / `Extends` wrapper nodes.
    fn parent(id: Id): Id {
        const p = _.node(id).parent;
        const pn = _.node(p);
        if (pn.kind == .Args || pn.kind == .Extends) return pn.parent;
        return p;
    }

    fn parentKind(id: Id): K { return _.kind(_.parent(id)); }

    fn isChainRoot(id: Id): bool {
        const n = _.node(id);
        return (n.has(Flag.CHAIN) || n.kind == .NonNull) && _.isChainRootSlow(id);
    }

    fn isChainRootSlow(id: Id): bool {
        let n = _.node(id);
        const is_parenthesized = n.has(Flag.PARENS);
        const p = _.node(n.parent);
        while (n.kind == .NonNull) {
            n = _.node(n.a);
            if (n.has(Flag.PARENS)) return false;
        }
        const continues = (p.kind == .Dot || p.kind == .Index || p.kind == .Call || p.kind == .NonNull)
            && p.a == id;
        return n.has(Flag.CHAIN) && (!continues || is_parenthesized);
    }

    fn isCallee(id: Id): bool {
        const p = _.node(_.node(id).parent);
        return (p.kind == .Call || p.kind == .New) && p.a == id;
    }

    fn args(call: Id): []const Id { return _.list(_.node(call).c); }

    fn giveUp(*_) {
        _.has_given_up = true;
        _.flat.matches = false;
    }

    fn isOnLongLine(at: u32): bool {
        if (_.long_lines.len == 0 || _.long_lines[0].start > at) return false;
        let lo: usize = 0;
        let hi: usize = _.long_lines.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.long_lines[mid].end <= at) { lo = mid + 1; } else { hi = mid; }
        }
        return lo < _.long_lines.len && _.long_lines[lo].start <= at;
    }

    fn isKnownToHaveGroup(stmt: Node): bool {
        switch (stmt.kind) {
            .Var, .If, .TypeAlias => return true,
            .ExprStmt, .Return, .Throw => {},
            else => return false,
        }
        let e = _.node(stmt.a);
        if (e.kind == .Await) e = _.node(e.a);
        return switch (e.kind) {
            .Call, .New => {
                const arg_list = _.list(e.c);
                if (arg_list.len == 0)
                    return e.kind == .Call && _.kind(e.a) == .Dot && !e.has(Flag.CHAIN);
                return _.kind(arg_list[0]) != .Str;
            },
            .Object, .Array => e.len > 0,
            .Assign, .Binary, .Logical, .Cond => true,
            else => false,
        };
    }

    /// For a one-line statement that isn't too long: returns whether it has a group if settled.
    fn compareStatement(*_, id: Id): bool? {
        const n = _.node(id);
        if (!n.has(Flag.ODD)) {
            return _.isKnownToHaveGroup(n);
        }
        _.has_given_up = false;
        const saved = _.flat;
        _.flat = FlatState{
            is_on: true,
            matches: true,
            skips: true,
            has_group: _.isKnownToHaveGroup(n),
            depth: 0,
            flat_from: 0,
        };
        unsafe { _.sink_vt.emit_statement(_, id); }
        const matched = _.flat.matches && !_.has_given_up;
        const grp = _.flat.has_group;
        _.flat = saved;
        return if (matched) grp else null;
    }

    /// Replaces the document with `id`, on a line that starts with `indentation`.
    fn writeStatement(*_, id: Id, indentation: []const u8) {
        unsafe { _.sink_vt.clear(_.sink_ctx); }
        _.has_stand_ins = false;
        _.has_group = false;
        _.has_given_up = false;
        const ind_len: u32 = @intCast(indentation.len);
        const width: u32 = if (_.options.indent_width > 0) _.options.indent_width else 1;
        const levels: u32 = if (_.options.use_tabs) ind_len else ind_len / width;
        let i: u32 = 0;
        while (i < levels) : (i += 1) {
            unsafe { _.sink_vt.write_start_indent(_.sink_ctx); }
        }
        unsafe {
            _.sink_vt.write_hard_line(_.sink_ctx);
            _.sink_vt.emit_statement(_, id);
        }
    }

    /// Returns `true` if the span `[first, last]` can be copied verbatim as source text.
    fn skip(*_, first: Node, last: Node): bool {
        const mask = Flag.ODD | Flag.MULTILINE | Flag.COMMENT;
        const can_skip = ((first.flags | last.flags) & mask) == 0
            && _.flat.skips
            && !_.follow_is_waiting
            && (_.flat.isFlat() || !_.isOnLongLine(first.start));
        if (can_skip) {
            unsafe { _.sink_vt.write_source(_.sink_ctx, first.start, last.end); }
        }
        return can_skip;
    }

    /// Calls `write_fn` for `id`; if `id` fits on one line, records a stand-in instead.
    fn shortcut(*_, id: Id, write_fn: *const fn (*Emitter, Id) void) {
        if (!_.flat.matches) return;
        const n = _.node(id);
        if (_.skip(n, n)) return;
        if (_.flat.isFlat()) { write_fn(_, id); return; }
        if (_.exact != 0 || n.has(Flag.MULTILINE | Flag.COMMENT) || _.isOnLongLine(n.start)) {
            write_fn(_, id);
            return;
        }
        if (_.flat.is_on) {
            const inside = _.flat.depth + 1;
            _.flat.flat_from = inside;
            write_fn(_, id);
            if (_.flat.flat_from == inside) _.flat.flat_from = std.math.maxInt(u32);
            return;
        }
        const saved = _.flat;
        _.flat = FlatState{ is_on: true, matches: true, skips: false, has_group: false, depth: 0, flat_from: 0 };
        write_fn(_, id);
        const result = _.flat;
        _.flat = saved;
        if (result.canStandIn(n.start, _.slice(n.start, n.end))) {
            _.has_stand_ins = true;
            unsafe { _.sink_vt.write_stand_in(_.sink_ctx, n.start, n.end, result); }
            return;
        }
        _.exact += 1;
        write_fn(_, id);
        _.exact -= 1;
    }

    /// Like `shortcut`, for the span `[first, last]` that can break inside an enclosing group.
    fn shortcutInGroup(*_, first_id: Id, last_id: Id, write_fn: *const fn (*Emitter, Id, Id) void) {
        const first = _.node(first_id);
        const last = _.node(last_id);
        const paren_extra: u32 = if (last.has(Flag.PARENS)) 1 else 0;
        const end_pos = last.end + paren_extra;
        if (_.flat.isFlat()
            || _.exact != 0
            || ((first.flags | last.flags) & (Flag.MULTILINE | Flag.COMMENT)) != 0
            || _.isOnLongLine(first.start))
        {
            write_fn(_, first_id, last_id);
            return;
        }
        if (_.flat.is_on) {
            _.flat.has_group = false;
            write_fn(_, first_id, last_id);
            return;
        }
        const saved = _.flat;
        _.flat = FlatState{ is_on: true, matches: true, skips: false, has_group: false, depth: 0, flat_from: 0 };
        write_fn(_, first_id, last_id);
        let result = _.flat;
        _.flat = saved;
        if (result.canStandIn(first.start, _.slice(first.start, end_pos))) {
            result.has_group = false;
            _.has_stand_ins = true;
            unsafe { _.sink_vt.write_stand_in(_.sink_ctx, first.start, end_pos, result); }
            return;
        }
        write_fn(_, first_id, last_id);
    }

    fn semicolon(*_) {
        if (_.options.semicolons == .Always) {
            unsafe { _.sink_vt.write_token(_.sink_ctx, ";"); }
        }
    }

    fn trailingComma(*_, comma_kind: TrailingCommas) {
        if (comma_kind == .None || _.options.trailing_commas == .None) return;
        if (comma_kind == .All && _.options.trailing_commas == .Es5) return;
        unsafe { _.sink_vt.write_token_if_breaks(_.sink_ctx, ","); }
    }

    fn hasBracketSpacing(): bool { return _.options.bracket_spacing; }
    fn preservesExpandedObjects(): bool { return _.options.expand == .Auto; }

    fn hasNewline(start: u32, end: u32): bool {
        return std.mem.indexOfScalar(u8, _.slice(start, end), '\n') != null;
    }

    fn isNextLineEmpty(at: u32): bool {
        if (_.flat.isFlat()) return false;
        let pos: usize = @min(@as(usize, @intCast(at)), _.src.len);
        let newlines: u8 = 0;
        while (pos < _.src.len) : (pos += 1) {
            const c = _.src[pos];
            if (c == '\n') {
                newlines += 1;
                if (newlines >= 2) return true;
            } else if (c != ' ' && c != '\t' && c != '\r') {
                return false;
            }
        }
        return false;
    }

    ~init() { _.holes.~init(); }
}
