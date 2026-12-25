// Source: bun-v1.5.0 src/format/js/settled/emit/follow.rs | Eco: standalone
//! A comparison that follows the line breaks of the source. The source says which groups are expanded, so what's left
//! of the printer's work is to check that each of them has to be: it has a forced break, or it's too wide.
//!
//! The width of a group on one line follows from the offsets of its ends, less the bytes in between that wouldn't be
//! printed on one line.

import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const Flag = tree.Flag; pub const Node = tree.Node; pub const OwnedList = tree.OwnedList;

pub type GroupId = u32;
pub const NO_BREAK: u32 = std.math.maxInt(u32);

pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum IndentStyle: u8 { Tab, Space }
pub enum Comparison: u8 { Off, OneLine, Following }
pub enum GroupMode: u8 { Flat, Expand, fn isFlat(): bool { return _ == .Flat; } }
pub enum LineMode: u8 {
    SoftOrSpace, Soft, Hard, Empty, SoftOrSpaceEmpty, SoftEmpty,
    fn willBreak(): bool { return _ == .Hard || _ == .Empty; }
}
pub enum Pending: u8 { Nothing, Space, Indentation }
/// What has to follow a token for it to show that a group is expanded.
pub enum After: u8 { LineBreak, Anything }

/// The state of a comparison (shared with `sink.cp`).
pub struct Flat {
    comparison: Comparison = .Off,
    matches: bool = true,
    pending: Pending = .Nothing,
    has_group: bool = false,
    /// A line break that only depends on the mode has been written.
    has_line: bool = false,
    /// Nothing depends on what's in the nodes that are certain to be printed as they are.
    skips: bool = false,
    cursor: u32 = 0,
    depth: u32 = 0,
    flat_from: u32 = std.math.maxInt(u32),
    first_break: u32 = NO_BREAK,
    first_group: usize = 0,

    static fn off(): Flat { return Flat{}; }
    fn isOn(): bool { return _.comparison != .Off; }
    fn isFollowing(): bool { return _.comparison == .Following; }

    fn leaveUnbreakable(*_, before: Flat) {
        _.depth = before.depth; _.flat_from = before.flat_from;
        _.first_break = before.first_break; _.has_line = before.has_line;
    }

    /// `text`: what has been compared, which is at `start`.
    fn canStandIn(start: u32, text: []const u8): bool {
        const end_pos = start + @as(u32, @intCast(text.len));
        return _.matches && _.first_break != start && _.first_break != end_pos
            && std.mem.indexOfScalar(u8, text, '\t') == null;
    }
}

/// The printer's `Indention`.
pub struct Indention { tabs: u16 = 0, spaces: u16 = 0, aligns: u16 = 0 }
pub struct Indentation { current: Indention = Indention{}, outer: Indention? = null }
pub struct Position { column: i32 = 0, flat_offset: i32 = 0 }

pub enum OpenKind: u8 {
    Group,
    /// A group that isn't measured, because it's in a `FlatVariant`.
    GroupInFlatVariant,
    /// A variant of a `BestFitting` that's printed flat, except for its groups with forced breaks.
    FlatVariant,
    /// Whoever starts it checks that it's expanded.
    ExpandedVariant,
}

pub struct Open {
    kind: OpenKind = .Group, is_expanded: bool = false, id: GroupId? = null,
    start: Position = Position{}, forced_breaks: u32 = 0, lines: u32 = 0,
}

/// A measurement that ends at the next possible line break.
pub struct Measurement { limit: i32 = 0, must_fit: bool = false }

pub union(enum) Watched {
    Flat,
    Expanded: Id,

    fn eql(other: Watched): bool {
        return switch (_) {
            .Flat => switch (other) { .Flat => true, .Expanded => false },
            .Expanded => |a| switch (other) { .Flat => false, .Expanded => |b| a == b },
        };
    }
}

pub union(enum) Watch {
    Off,
    On: Watched,
    Stopped: i32,

    fn isOn(): bool { return switch (_) { .On => true, else => false }; }
    fn isOnFlat(): bool {
        return switch (_) { .On => |w| switch (w) { .Flat => true, .Expanded => false }, else => false };
    }
    fn isOnExpanded(func_id: Id): bool {
        return switch (_) { .On => |w| switch (w) { .Flat => false, .Expanded => |id| id == func_id }, else => false };
    }
}

pub struct FormatOptions {
    line_width: u16 = 80, indent_width: u16 = 2,
    indent_style: IndentStyle = .Space, flavor: Flavor = .Prettier,
}

pub struct TextWidth {
    width: u32 = 0, multiline: bool = false,
    fn value(): u32 { return _.width; }
    fn isMultiline(): bool { return _.multiline; }
}

/// Computes visual width and multiline status for JavaScript text.
pub fn textWidthFromJs(text: []const u8, flavor: Flavor, tab_width: u16): TextWidth {
    * = flavor;
    let width: u32 = 0; let multiline = false; let i: usize = 0;
    while (i < text.len) {
        const b = text[i];
        if (b == '\n') { multiline = true; width += 1; i += 1; }
        else if (b == '\t') { width += @as(u32, tab_width); i += 1; }
        else if (b < 0x80) { width += 1; i += 1; }
        else {
            const seq: usize = if (b < 0xE0) 2 else if (b < 0xF0) 3 else 4;
            width += 1; i += if (i + seq <= text.len) seq else 1;
        }
    }
    return TextWidth{ width: width, multiline: multiline };
}

fn trimAsciiStart(s: []const u8): []const u8 {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b != ' ' && b != '\t' && b != '\r' && b != '\n' && b != 0x0C) break;
    }
    return s[i..];
}

fn lastIndexOfByte(s: []const u8, target: u8): usize? {
    let i = s.len;
    while (i > 0) { i -= 1; if (s[i] == target) return i; }
    return null;
}

/// Owned follow-comparison state with deterministic RAII cleanup via `OwnedList<T>`.
pub struct Follow {
    open: OwnedList<Open> = OwnedList<Open>.init(),
    measurements: OwnedList<Measurement> = OwnedList<Measurement>.init(),
    expanded: OwnedList<GroupId> = OwnedList<GroupId>.init(),
    watch: Watch = .Off,
    is_waiting: bool = false,
    indentation: Indentation = Indentation{},
    pending_indention: Indention = Indentation{},
    forced_breaks: u32 = 0,
    lines: u32 = 0,
    after_empty_line: u32 = 0,
    origin: i32 = 0,
    not_on_line: i32 = 0,
    not_flat: i32 = 0,
    line_width: i32 = 80,
    indent_width: u16 = 2,
    indent_style: IndentStyle = .Space,

    static fn init(): Follow { let f = Follow{}; return move f; }

    fn setOptions(*_, options: FormatOptions) {
        _.line_width = @as(i32, options.line_width);
        _.indent_width = options.indent_width;
        _.indent_style = options.indent_style;
    }

    fn push(*_, next: Indention): Indentation {
        const before = _.indentation;
        _.indentation = Indentation{ current: next, outer: before.current };
        return before;
    }

    /// Returns what to restore.
    fn indent(*_): Indentation {
        const cur = _.indentation.current;
        const next = switch (_.indent_style) {
            .Tab => Indention{ tabs: (cur.tabs +% cur.aligns) +% 1, spaces: 0, aligns: 0 },
            .Space => Indention{ tabs: cur.tabs, spaces: cur.spaces +% _.indent_width, aligns: cur.aligns },
        };
        return _.push(next);
    }

    fn alignBy(*_, count: u32): Indentation {
        const cur = _.indentation.current;
        return _.push(Indention{
            tabs: cur.tabs,
            spaces: cur.spaces +% @as(u16, @truncate(count)),
            aligns: cur.aligns +% 1,
        });
    }

    fn dedent(*_): Indentation {
        const before = _.indentation;
        let next_cur = Indention{ tabs: std.math.maxInt(u16) / 2, spaces: 0, aligns: 0 };
        if (outer := before.outer) next_cur = outer;
        _.indentation = Indentation{ current: next_cur, outer: null };
        return before;
    }

    fn widthOf(ind: Indention): i32 {
        return @as(i32, ind.tabs) * @as(i32, _.indent_width) + @as(i32, ind.spaces);
    }

    fn isExpanded(id: GroupId): bool {
        for (item of _.expanded.slice()) { if (item == id) return true; }
        return false;
    }

    fn lastOpen(): Open? {
        const n = _.open.len();
        return if (n == 0) null else _.open.get(n - 1);
    }

    fn popOpen(*_): Open? {
        const n = _.open.len();
        if (n == 0) return null;
        const item = _.open.get(n - 1);
        _.open.truncate(n - 1);
        return item;
    }

    /// True if a measurement ends at the next possible line break, so that it sees what's printed in expanded groups.
    fn isMeasuringAsExpanded(): bool {
        let may_be_flat = false;
        if (top := _.lastOpen()) may_be_flat = top.kind == .FlatVariant || top.kind == .GroupInFlatVariant;
        for (m of _.measurements.slice()) { if (!m.must_fit || !may_be_flat) return true; }
        return switch (_.watch) {
            .On => |w| switch (w) { .Expanded => true, .Flat => false },
            else => false,
        };
    }

    fn isInFlatVariant(): bool {
        if (top := _.lastOpen()) return top.kind == .FlatVariant;
        return false;
    }

    fn clearSession(*_) {
        _.open.clear(); _.measurements.clear(); _.expanded.clear();
        _.watch = .Off; _.is_waiting = false;
    }
}

pub const NodeFn = *const fn (*!?, Id) Node; pub const VoidFn = *const fn (*!?) void;
pub const IdFn = *const fn (*!?, Id) void; pub const U32BoolFn = *const fn (*!?, u32) bool;
pub const StrWidthFn = *const fn (*!?, []const u8) u32;
pub const FollowCb = *const fn (*!?, *FollowEmitter) void;
pub const StartsExpandedPred = *const fn (*!?, []const u8) bool;

pub struct FollowHooks {
    ctx: *!? = null, node_fn: NodeFn? = null, statement_fn: IdFn? = null,
    is_on_long_line_fn: U32BoolFn? = null, string_width_fn: StrWidthFn? = null,
    may_break_fn: VoidFn? = null, space_fn: VoidFn? = null,
}

pub struct FollowEmitter {
    src: []const u8 = "",
    options: FormatOptions = FormatOptions{},
    follow: Follow = Follow.init(),
    flat: Flat = Flat.off(),
    has_given_up: bool = false,
    hooks: FollowHooks = FollowHooks{},

    static fn init(src: []const u8, options: FormatOptions, hooks: FollowHooks): FollowEmitter {
        let f = Follow.init();
        f.setOptions(options);
        let e = FollowEmitter{ src: src, options: options, follow: move f, flat: Flat.off(), has_given_up: false, hooks: hooks };
        return move e;
    }

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn isOnLongLine(at: u32): bool { if (f := _.hooks.is_on_long_line_fn) return f(_.hooks.ctx, at); return false; }
    fn stringWidth(text: []const u8): u32 {
        if (f := _.hooks.string_width_fn) return f(_.hooks.ctx, text);
        return textWidthFromJs(text, _.options.flavor, _.options.indent_width).value();
    }
    fn notFlat(*_) { _.flat.matches = false; }

    fn mayBreak(*_) {
        if (f := _.hooks.may_break_fn) { f(_.hooks.ctx); return; }
        _.flat.first_break = @min(_.flat.first_break, _.flat.cursor);
        _.flat.matches = _.flat.matches && (_.flat.depth > 0 || _.flat.isFollowing());
        if (_.follow.is_waiting) _.stopMeasuring(false);
    }

    fn space(*_) {
        if (f := _.hooks.space_fn) { f(_.hooks.ctx); return; }
        if (_.flat.isOn() && _.flat.pending == .Nothing) _.flat.pending = .Space;
    }

    /// Returns whether the statement has a group, if it's certain to be printed as it is, apart from its holes.
    fn followStatement(*_, id: Id, indentation: []const u8): bool? {
        if (indentation.len > std.math.maxInt(u16)) return null;
        const len: u16 = @intCast(indentation.len);
        const n = _.node(id);
        _.follow.clearSession();
        const tabs: u16 = if (_.follow.indent_style == .Tab) len else 0;
        const spaces: u16 = if (_.follow.indent_style == .Space) len else 0;
        const current = Indention{ tabs: tabs, spaces: spaces, aligns: 0 };
        _.follow.indentation = Indentation{ current: current, outer: null };
        _.follow.origin = @as(i32, @intCast(n.start)) - _.follow.widthOf(current);
        _.follow.not_on_line = 0; _.follow.not_flat = 0; _.has_given_up = false;
        let next_flat = Flat.off();
        next_flat.comparison = .Following; next_flat.skips = true; next_flat.cursor = n.start;
        _.flat = next_flat;
        if (stmt_fn := _.hooks.statement_fn) stmt_fn(_.hooks.ctx, id);
        _.stopMeasuring(true);
        const final_flat = _.flat;
        _.flat = Flat.off();
        _.follow.expanded.clear(); _.follow.open.clear(); _.follow.is_waiting = false;
        if (final_flat.matches && final_flat.cursor == n.end && final_flat.pending == .Nothing) {
            return final_flat.has_group;
        }
        return null;
    }

    fn offsetOnLine(): i32 { return @as(i32, @intCast(_.flat.cursor)) - _.follow.not_on_line; }
    /// Advances by the width of what's written, if it were on one line.
    fn flatOffset(): i32 { return _.offsetOnLine() - _.follow.not_flat; }

    fn position(): Position {
        const col: i32 = if (_.flat.pending == .Indentation)
            _.follow.widthOf(_.follow.pending_indention)
        else
            @as(i32, @intCast(_.flat.cursor)) - _.follow.origin;
        return Position{ column: col, flat_offset: _.flatOffset() };
    }

    fn takeIndentation(*_) {
        const ind = _.follow.pending_indention;
        const tabs: usize = @as(usize, ind.tabs);
        const spaces: usize = @as(usize, ind.spaces);
        const start: usize = @intCast(_.flat.cursor);
        _.flat.pending = .Nothing;
        const total = tabs + spaces;
        if (start + total > _.src.len) { _.notFlat(); return; }
        const text = _.src[start..start + total];
        let ok = true; let i: usize = 0;
        while (i < tabs) : (i += 1) { if (text[i] != '\t') { ok = false; break; } }
        if (ok) { while (i < total) : (i += 1) { if (text[i] != ' ') { ok = false; break; } } }
        _.flat.matches = _.flat.matches && ok;
        _.flat.cursor += @as(u32, @intCast(total));
        _.follow.not_on_line += @as(i32, @intCast(total));
        _.follow.origin = @as(i32, @intCast(_.flat.cursor)) - _.follow.widthOf(ind);
    }

    /// `text` has no line break, and ends at the cursor.
    fn noteWidth(*_, text: []const u8) {
        const excess = @as(i32, @intCast(text.len)) - @as(i32, @intCast(_.stringWidth(text)));
        _.follow.not_on_line += excess; _.follow.origin += excess;
    }

    /// `text` ends at the cursor.
    fn followedText(*_, text: []const u8) {
        const end = _.flat.cursor;
        const flavor = _.options.flavor; const tab = _.options.indent_width;
        const width = textWidthFromJs(text, flavor, tab);
        const excess = @as(i32, @intCast(text.len)) - @as(i32, @intCast(width.value()));
        if (!width.isMultiline()) {
            _.follow.not_on_line += excess; _.follow.origin += excess;
            return;
        }
        _.follow.not_on_line += excess;
        _.stopMeasuring(true);
        _.forceBreak();
        let last: []const u8 = "";
        if (idx := lastIndexOfByte(text, '\n')) {
            if (idx + 1 <= text.len) last = text[idx + 1..];
        }
        const last_w = textWidthFromJs(last, flavor, tab).value();
        _.follow.origin = @as(i32, @intCast(end)) - @as(i32, @intCast(last_w));
        _.follow.lines += 1;
    }

    fn forceBreak(*_) {
        _.follow.forced_breaks += 1;
        _.flat.matches = _.flat.matches && _.flat.isFollowing() && _.flat.depth < _.flat.flat_from;
    }

    fn pushOpen(*_, kind: OpenKind, is_expanded: bool, id: GroupId?) {
        _.follow.open.push(Open{
            kind: kind, is_expanded: is_expanded, id: id,
            start: _.position(), forced_breaks: _.follow.forced_breaks, lines: _.follow.lines,
        });
    }

    fn openGroup(*_, mode: GroupMode, id: GroupId?) {
        const is_expanded = !mode.isFlat();
        const kind: OpenKind = if (_.follow.isInFlatVariant()) .GroupInFlatVariant else .Group;
        _.pushOpen(kind, is_expanded, id);
        if (is_expanded) _.follow.forced_breaks += 1;
    }

    /// Ends with `endGroup`.
    fn startFlatVariant(*_) { _.flat.depth += 1; _.flat.has_group = true; _.pushOpen(.FlatVariant, false, null); }
    /// Ends with `endGroup`.
    fn startExpandedVariant(*_) { _.flat.depth += 1; _.flat.has_group = true; _.pushOpen(.ExpandedVariant, true, null); }

    fn closeGroup(*_) {
        const opt_open = _.follow.popOpen();
        if (open := opt_open) {
            if (_.flat.flat_from == _.flat.depth) {
                _.flat.flat_from = std.math.maxInt(u32);
                if (open.kind == .Group) _.mustFit();
                return;
            }
            const is_forced = open.forced_breaks != _.follow.forced_breaks;
            const has_line_break = open.lines != _.follow.lines;
            if (open.kind == .Group) {
                if (is_forced) {}
                else if (open.is_expanded) _.mustNotFit(open.start, null);
                else if (open.id != null && !has_line_break) _.mustFit();
            } else if (open.kind == .GroupInFlatVariant) {
                _.flat.matches = _.flat.matches && (is_forced || !has_line_break);
            }
            if (gid := open.id) {
                if (is_forced || has_line_break) _.follow.expanded.push(gid);
            }
        }
    }

    /// The innermost group is flat.
    fn makeGroupFlat(*_) {
        if (_.flat.depth >= _.flat.flat_from) return;
        let ok = false;
        if (top := _.follow.lastOpen()) {
            const flat_group = (top.kind == .Group || top.kind == .GroupInFlatVariant) && !top.is_expanded;
            ok = flat_group && top.forced_breaks == _.follow.forced_breaks && top.lines == _.follow.lines;
        }
        _.flat.matches = _.flat.matches && ok;
        _.flat.flat_from = _.flat.depth;
    }

    /// The mode of the innermost group, which isn't known to be flat.
    fn isExpanded(*_): bool { return _.isExpandedIf("", .Anything, false, null, null); }
    /// Like `isExpanded`, where the source can also continue with `token`.
    fn isExpandedAt(*_, token: []const u8, after: After): bool { return _.isExpandedIf(token, after, true, null, null); }
    fn isExpandedWith(*_, pred_ctx: *!?, pred: StartsExpandedPred): bool { return _.isExpandedIf("", .Anything, false, pred_ctx, pred); }

    fn isExpandedIf(*_, token: []const u8, after: After, check_token: bool, pred_ctx: *!?, pred: StartsExpandedPred?): bool {
        if (!_.flat.isFollowing()) { _.notFlat(); return false; }
        const n = _.follow.open.len();
        if (n == 0) return true;
        let opens = _.follow.open.sliceMut();
        const kind = opens[n - 1].kind;
        if (kind == .FlatVariant) return false;
        if (kind == .ExpandedVariant) return true;
        if (!opens[n - 1].is_expanded) {
            const cur: usize = @intCast(_.flat.cursor);
            const rest: []const u8 = if (cur <= _.src.len) _.src[cur..] else "";
            let starts = (opens[n - 1].forced_breaks != _.follow.forced_breaks)
                || (opens[n - 1].lines != _.follow.lines)
                || (rest.len > 0 && rest[0] == '\n');
            if (!starts && check_token) {
                const trimmed = trimAsciiStart(rest);
                if (trimmed.len >= token.len && std.mem.eql(u8, trimmed[0..token.len], token)) {
                    const tail = trimmed[token.len..];
                    starts = after == .Anything || (tail.len > 0 && tail[0] == '\n');
                }
            }
            if (!starts) { if (p := pred) starts = p(pred_ctx, rest); }
            opens[n - 1].is_expanded = starts;
            if (!starts) _.flat.flat_from = _.flat.depth;
        }
        return opens[n - 1].is_expanded;
    }

    fn onlyIfExpanded(*_, cb_ctx: *!?, write: FollowCb) {
        const pending_space: i32 = if (_.flat.pending == .Space) 1 else 0;
        const before = _.flatOffset() + pending_space;
        write(cb_ctx, _);
        const delta = _.flatOffset() - before;
        if (delta > 0) _.follow.not_flat += delta;
    }

    fn onlyIfFlat(*_, width: u32) { _.follow.not_flat -= @as(i32, @intCast(width)); }

    fn followLine(*_, mode: LineMode) {
        const is_space = mode == .SoftOrSpace || mode == .SoftOrSpaceEmpty;
        if (mode.willBreak()) {
            _.forceBreak();
            _.flat.matches = _.flat.matches && !_.follow.isInFlatVariant();
        } else if (!_.isExpanded()) {
            _.mayBreak();
            if (is_space) _.space();
            return;
        }
        if (_.follow.is_waiting) _.stopMeasuring(true);
        let cursor = _.flat.cursor;
        if (_.flat.pending != .Indentation) {
            const idx: usize = @intCast(cursor);
            _.flat.matches = _.flat.matches && (idx < _.src.len && _.src[idx] == '\n');
            cursor += 1;
            if (!is_space && _.flat.pending != .Space) _.follow.not_on_line += 1;
            _.follow.lines += 1;
        }
        const is_empty = mode == .Empty || mode == .SoftOrSpaceEmpty || mode == .SoftEmpty;
        if (is_empty && _.follow.after_empty_line != cursor) {
            const idx: usize = @intCast(cursor);
            _.flat.matches = _.flat.matches && (idx < _.src.len && _.src[idx] == '\n');
            cursor += 1;
            _.follow.not_on_line += 1;
            _.follow.after_empty_line = cursor;
        }
        _.follow.pending_indention = _.follow.indentation.current;
        _.flat.cursor = cursor; _.flat.pending = .Indentation;
    }

    /// What's on this line has to fit, up to the next possible line break.
    fn mustFit(*_) {
        const prev: u32 = if (_.flat.cursor > 0) _.flat.cursor - 1 else 0;
        if (_.isOnLongLine(prev) || _.isOnLongLine(_.flat.cursor)) {
            _.measure(_.follow.line_width - _.position().column, true);
        }
    }

    /// What was written since `start` doesn't fit on that line: up to `first_line`, or else all of it.
    fn mustNotFit(*_, start: Position, first_line: i32?) {
        let end_off = _.flatOffset();
        if (fl := first_line) end_off = fl;
        const sp = _.follow.line_width - start.column - (end_off - start.flat_offset);
        if (sp >= 0) {
            _.flat.matches = _.flat.matches && (first_line == null);
            _.measure(sp, false);
        }
    }

    fn measure(*_, sp: i32, must_fit: bool) {
        _.follow.measurements.push(Measurement{ limit: _.offsetOnLine() + sp, must_fit: must_fit });
        _.follow.is_waiting = true;
    }

    /// At a possible line break. Unless `is_certain`, it may be in flat content, where a measurement goes on.
    fn stopMeasuring(*_, is_certain: bool) {
        const offset = _.offsetOnLine();
        const flat_offset = _.flatOffset();
        const sp: i32 = if (_.flat.pending == .Space) 1 else 0;
        let has_top = false; let top_kind: OpenKind = .Group;
        if (top := _.follow.lastOpen()) { has_top = true; top_kind = top.kind; }
        const may_be_flat = !is_certain && has_top
            && (top_kind == .FlatVariant || top_kind == .GroupInFlatVariant);
        let matches = true; let write_idx: usize = 0;
        let items = _.follow.measurements.sliceMut();
        for (m of items) {
            const goes_on = m.must_fit && may_be_flat;
            const fits = (offset + sp) <= m.limit;
            matches = matches && (goes_on || (m.must_fit == fits));
            if (goes_on) { items[write_idx] = m; write_idx += 1; }
        }
        _.follow.measurements.truncate(write_idx);
        _.flat.matches = _.flat.matches && matches;
        switch (_.follow.watch) {
            .On => |watched| {
                const is_flat_watch = switch (watched) { .Flat => true, .Expanded => false };
                if (!(is_flat_watch && may_be_flat && has_top && top_kind == .FlatVariant)) {
                    _.follow.watch = Watch{ Stopped: flat_offset };
                }
            },
            else => {},
        }
        _.follow.is_waiting = _.follow.watch.isOn() || !_.follow.measurements.isEmpty();
    }

    /// Only the most expanded variant has a line break here.
    fn mayBreakInExpandedVariant(*_) {
        const watch = _.follow.watch;
        _.mayBreak();
        if (watch.isOnFlat()) { _.follow.watch = watch; _.follow.is_waiting = true; }
    }

    /// Calls `write`. Returns a lower bound for the flat offset of the first line break that a measurement stops at.
    fn findFirstLine(*_, watched: Watched, cb_ctx: *!?, write: FollowCb): i32? {
        const outer = _.follow.watch;
        _.follow.watch = Watch{ On: watched }; _.follow.is_waiting = true;
        write(cb_ctx, _);
        const result = _.follow.watch;
        _.follow.watch = outer;
        return switch (result) { .Stopped => |fl| fl, else => null };
    }

    /// Calls `write`, which writes the signature of `function`.
    fn watchedSignature(*_, function: Id, cb_ctx: *!?, write: FollowCb) {
        const watch = _.follow.watch;
        write(cb_ctx, _);
        if (watch.isOnExpanded(function)) { _.follow.watch = watch; _.follow.is_waiting = true; }
    }

    /// True if `write` writes a line break. It has no other effect.
    fn hasLine(*_, cb_ctx: *!?, write: FollowCb): bool {
        const saved_flat = _.flat;
        const saved_waiting = _.follow.is_waiting;
        const saved_origin = _.follow.origin;
        const saved_not_on_line = _.follow.not_on_line;
        _.follow.is_waiting = false; _.flat.has_line = false; _.flat.skips = false;
        _.flat.depth += 1; _.flat.flat_from = _.flat.depth;
        write(cb_ctx, _);
        const after = _.flat;
        _.flat = saved_flat; _.flat.matches = after.matches;
        _.follow.is_waiting = saved_waiting; _.follow.origin = saved_origin;
        _.follow.not_on_line = saved_not_on_line;
        return after.has_line;
    }
}
