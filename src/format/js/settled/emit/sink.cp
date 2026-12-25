// Source: bun-v1.5.0 src/format/js/settled/emit/sink.rs | Eco: standalone
//! Where the rules write to: a document, or straight onto the source, which is compared with what would be printed.

import tree from "../tree.cp";
import follow_mod from "./follow.cp";

pub const Id = tree.Id;
pub const NONE = tree.NONE;
pub const K = tree.K;
pub const Flag = tree.Flag;
pub const Node = tree.Node;

pub const NO_BREAK = follow_mod.NO_BREAK;
pub const GroupId = follow_mod.GroupId;
pub const Flavor = follow_mod.Flavor;
pub const Comparison = follow_mod.Comparison;
pub const Pending = follow_mod.Pending;
pub const After = follow_mod.After;
pub const GroupMode = follow_mod.GroupMode;
pub const LineMode = follow_mod.LineMode;
pub const Flat = follow_mod.Flat;
pub const Follow = follow_mod.Follow;
pub const FollowEmitter = follow_mod.FollowEmitter;
pub const FormatOptions = follow_mod.FormatOptions;

pub struct Span { start: u32 = 0, end: u32 = 0 }
pub type Interned = u32;
pub type CaptureSlot = usize;

pub enum DedentMode: u8 { Level, Root }
pub enum PrintMode: u8 { Flat, Expanded }
pub enum Fallback: u8 { Flattest, FlattestIfStable, MostExpanded }
pub enum JsLabel: u8 { MemberChain }

pub struct GroupTag {
    id: GroupId? = null,
    mode: GroupMode = .Flat,

    static fn init(): GroupTag { return GroupTag{}; }
    fn withId(id: GroupId?): GroupTag { return GroupTag{ id: id, mode: _.mode }; }
    fn withMode(mode: GroupMode): GroupTag { return GroupTag{ id: _.id, mode: mode }; }
}

pub struct Condition {
    mode: PrintMode = .Flat,
    group_id: GroupId? = null,

    static fn init(mode: PrintMode): Condition { return Condition{ mode: mode, group_id: null }; }
    fn withGroupId(id: GroupId?): Condition { return Condition{ mode: _.mode, group_id: id }; }
}

pub union(enum) Tag {
    StartGroup: GroupTag,
    EndGroup,
    StartIndent,
    EndIndent,
    StartDedent: DedentMode,
    EndDedent: DedentMode,
    StartAlign: u32,
    EndAlign,
    StartLabelled: JsLabel,
    EndLabelled,
    StartIndentIfGroupBreaks: GroupId,
    EndIndentIfGroupBreaks: GroupId,
    StartLineSuffix,
    EndLineSuffix,
    StartIndentWithLine: LineMode,
    EndIndentWithLine: LineMode,
    StartConditionalContent: Condition,
    EndConditionalContent,
    StartFill,
    EndFill,
    StartEntry,
    EndEntry,
}

pub union(enum) FormatElement {
    Nop,
    Space,
    Line: LineMode,
    ExpandParent,
    LineSuffixBoundary,
    IndentedLineGroup: GroupId,
    Interned: Interned,
    Tag: Tag,
    SourceLine: Span,
    Token: []const u8,
}

pub const NodeFn = *const fn (*!?, Id) Node;
pub const WriteElemFn = *const fn (*!?, FormatElement) void;
pub const WriteSourceLineFn = *const fn (*!?, Span) void;
pub const WriteTokenFn = *const fn (*!?, []const u8) void;
pub const WriteTextFn = *const fn (*!?, []const u8) void;
pub const GroupIdFn = *const fn (*!?, []const u8) GroupId;
pub const StartCaptureFn = *const fn (*!?) CaptureSlot;
pub const EndCaptureFn = *const fn (*!?, CaptureSlot) Interned;
pub const EndInternFn = *const fn (*!?, CaptureSlot) FormatElement?;
pub const GroupFromFn = *const fn (*!?, usize, bool) void;
pub const InternedElemsFn = *const fn (*!?, Interned) []const FormatElement;
pub const WillBreakFn = *const fn (*!?, Interned) bool;
pub const BestFittingFn = *const fn (*!?, []const Interned, Fallback) FormatElement;
pub const WithoutSoftLinesFn = *const fn (*!?, Interned) void;
pub const SinkCb = *const fn (*!?, *SinkEmitter) void;

pub struct SinkHooks {
    ctx: *!? = null,
    node_fn: NodeFn? = null,
    write_element_fn: WriteElemFn? = null,
    write_source_line_fn: WriteSourceLineFn? = null,
    write_token_fn: WriteTokenFn? = null,
    write_text_fn: WriteTextFn? = null,
    group_id_fn: GroupIdFn? = null,
    start_capture_fn: StartCaptureFn? = null,
    end_capture_fn: EndCaptureFn? = null,
    end_intern_fn: EndInternFn? = null,
    group_from_fn: GroupFromFn? = null,
    interned_elems_fn: InternedElemsFn? = null,
    will_break_fn: WillBreakFn? = null,
    best_fitting_fn: BestFittingFn? = null,
    without_soft_lines_fn: WithoutSoftLinesFn? = null,
}

struct TokenWrapCtx {
    sink: *SinkEmitter!,
    tok: []const u8,
}

struct LineWrapCtx {
    sink: *SinkEmitter!,
}

struct EntryWrapCtx {
    sink: *SinkEmitter!,
    cb_ctx: *!?,
    cb: SinkCb,
}

struct CondWriteCtx {
    sink: *SinkEmitter!,
    cb_ctx: *!?,
    cb: SinkCb,
}

fn cbEmitToken(raw: *!?, fe: *FollowEmitter) {
    * = fe;
    if (p := raw) {
        const c = unsafe { @as(*TokenWrapCtx!, @ptrCast(p)) };
        unsafe { c.sink.token(c.tok); }
    }
}

fn cbEmitCondWrite(raw: *!?, fe: *FollowEmitter) {
    * = fe;
    if (p := raw) {
        const c = unsafe { @as(*CondWriteCtx!, @ptrCast(p)) };
        unsafe { c.cb(c.cb_ctx, c.sink); }
    }
}

fn cbEmitLine(raw: *!?, s: *SinkEmitter) {
    * = raw;
    s.line();
}

fn cbEmitIndentLine(raw: *!?, s: *SinkEmitter) {
    s.indent(raw, cbEmitLine);
}

fn cbEmitEntry(raw: *!?, s: *SinkEmitter) {
    if (p := raw) {
        const c = unsafe { @as(*EntryWrapCtx!, @ptrCast(p)) };
        s.entry(c.cb_ctx, c.cb);
    }
}

fn cbEmitTokenSink(raw: *!?, s: *SinkEmitter) {
    if (p := raw) {
        const c = unsafe { @as(*TokenWrapCtx!, @ptrCast(p)) };
        s.token(c.tok);
    }
}

fn emptyElements(): []const FormatElement {
    let empty: [0]FormatElement = undefined;
    return empty[0..0];
}

/// Sink emitter bridging formatting rules to either a document IR or direct source comparison.
pub struct SinkEmitter {
    fe: FollowEmitter = FollowEmitter.init("", FormatOptions{}, follow_mod.FollowHooks{}),
    is_ascii: bool = true,
    has_group: bool = false,
    hooks: SinkHooks = SinkHooks{},

    static fn init(
        src: []const u8,
        options: FormatOptions,
        is_ascii: bool,
        follow_hooks: follow_mod.FollowHooks,
        hooks: SinkHooks,
    ): SinkEmitter {
        let fe = FollowEmitter.init(src, options, follow_hooks);
        let s = SinkEmitter{
            fe: move fe,
            is_ascii: is_ascii,
            has_group: false,
            hooks: hooks,
        };
        return move s;
    }

    fn node(id: Id): Node {
        if (f := _.hooks.node_fn) return f(_.hooks.ctx, id);
        return _.fe.node(id);
    }

    fn slice(start: u32, end: u32): []const u8 {
        const s: usize = @intCast(start);
        const e: usize = @intCast(end);
        if (s > _.fe.src.len || e > _.fe.src.len || s > e) return "";
        return _.fe.src[s..e];
    }

    fn writeElement(*_, elem: FormatElement) {
        if (f := _.hooks.write_element_fn) f(_.hooks.ctx, elem);
    }

    fn writeSourceLine(*_, sp: Span) {
        if (f := _.hooks.write_source_line_fn) f(_.hooks.ctx, sp);
    }

    /// True if a group that starts here is flat, and is compared with the source.
    fn isFlat(): bool {
        return _.fe.flat.depth + 1 >= _.fe.flat.flat_from;
    }

    fn isInFlatGroup(): bool {
        return _.fe.flat.depth >= _.fe.flat.flat_from;
    }

    /// Calls `write` to compare what it writes with `start..end`, which is on one line. Returns the final state.
    fn compare(*_, start: u32, end: u32, cb_ctx: *!?, write: SinkCb): Flat {
        let f = Flat.off();
        f.comparison = .OneLine;
        f.cursor = start;
        f.flat_from = 1;
        f.first_group = @as(usize, _.groupId());
        _.fe.flat = f;
        write(cb_ctx, _);
        let result = _.fe.flat;
        _.fe.flat = Flat.off();
        result.matches = result.matches && result.cursor == end && result.pending == .Nothing;
        return result;
    }

    /// Writes a stand-in for `start..end`, which `flat` found to match. It's as wide on one line, and it can break no
    /// later. If it does break, the output differs from the source.
    fn writeStandIn(*_, start: u32, end: u32, flat: Flat) {
        if (flat.has_group) {
            _.has_group = true;
            _.tag(Tag{ StartGroup: GroupTag.init() });
        }
        if (flat.first_break < end) {
            _.writeSourceLine(Span{ start: start, end: flat.first_break });
            _.writeElement(FormatElement{ Line: .Soft });
            _.writeSourceLine(Span{ start: flat.first_break, end: end });
        } else {
            _.writeSourceLine(Span{ start: start, end: end });
        }
        if (flat.has_group) {
            _.tag(.EndGroup);
        }
    }

    fn tag(*_, t: Tag) {
        _.writeElement(FormatElement{ Tag: t });
    }

    /// What's being written can't be on one line.
    fn notFlat(*_) {
        _.fe.flat.matches = false;
    }

    fn takePending(*_) {
        switch (_.fe.flat.pending) {
            .Nothing => {},
            .Space => {
                _.fe.flat.pending = .Nothing;
                const cur: usize = @intCast(_.fe.flat.cursor);
                _.fe.flat.matches = _.fe.flat.matches && (cur < _.fe.src.len && _.fe.src[cur] == ' ');
                _.fe.flat.cursor += 1;
            },
            .Indentation => _.fe.takeIndentation(),
        }
    }

    fn compareBytes(*_, bytes: []const u8) {
        _.takePending();
        const start: usize = @intCast(_.fe.flat.cursor);
        const end = start + bytes.len;
        const ok = end <= _.fe.src.len && std.mem.eql(u8, _.fe.src[start..end], bytes);
        _.fe.flat.matches = _.fe.flat.matches && ok;
        _.fe.flat.cursor += @as(u32, @intCast(bytes.len));
    }

    fn writeToken(*_, tok: []const u8) {
        if (f := _.hooks.write_token_fn) {
            f(_.hooks.ctx, tok);
        } else {
            _.writeElement(FormatElement{ Token: tok });
        }
    }

    fn token(*_, tok: []const u8) {
        if (_.fe.flat.isOn()) {
            _.compareBytes(tok);
        } else {
            _.writeToken(tok);
        }
    }

    /// Makes the printer print the pending indentation.
    fn emptyToken(*_) {
        if (_.fe.flat.isOn()) {
            _.fe.flat.matches = _.fe.flat.matches && (_.fe.flat.pending != .Indentation);
        } else {
            _.writeToken("");
        }
    }

    fn tokenIf(*_, condition: bool, tok: []const u8) {
        if (condition) _.token(tok);
    }

    /// `word` and a space.
    fn keyword(*_, word: []const u8) {
        _.token(word);
        _.space();
    }

    fn keywordIf(*_, condition: bool, word: []const u8) {
        if (condition) _.keyword(word);
    }

    /// A token without a line break or tab.
    fn source(*_, start: u32, end: u32) {
        if (_.fe.flat.isOn()) {
            _.takePending();
            _.fe.flat.matches = _.fe.flat.matches && (_.fe.flat.cursor == start);
            _.fe.flat.cursor = end;
        } else {
            _.writeSourceLine(Span{ start: start, end: end });
        }
    }

    fn sourceOf(*_, id: Id) {
        const n = _.node(id);
        _.source(n.start, n.end);
    }

    /// Like `source`, for a token that may have characters that aren't ASCII.
    fn wideSource(*_, start: u32, end: u32) {
        _.source(start, end);
        if (_.fe.flat.isFollowing() && !_.is_ascii) {
            _.fe.noteWidth(_.slice(start, end));
        }
    }

    /// Any text.
    fn text(*_, data: []const u8) {
        if (!_.fe.flat.isOn()) {
            if (f := _.hooks.write_text_fn) {
                f(_.hooks.ctx, data);
            } else {
                _.writeToken(data);
            }
            return;
        }
        _.compareBytes(data);
        if (_.fe.flat.isFollowing()) {
            _.fe.followedText(data);
        }
    }

    fn space(*_) {
        if (!_.fe.flat.isOn()) {
            _.writeElement(.Space);
        } else if (_.fe.flat.pending == .Nothing) {
            _.fe.flat.pending = .Space;
        }
    }

    /// A layout that isn't written during a comparison has a line break here.
    fn mayBreak(*_) {
        _.fe.flat.first_break = @min(_.fe.flat.first_break, _.fe.flat.cursor);
        _.fe.flat.matches = _.fe.flat.matches && (_.fe.flat.depth > 0 || _.fe.flat.isFollowing());
        if (_.fe.follow.is_waiting) {
            _.fe.stopMeasuring(false);
        }
    }

    /// At the start of a group, before what's only printed if it's flat. A measurement takes it to be expanded.
    fn mayBreakUnlessFlat(*_) {
        if (_.fe.flat.isOn() && _.fe.follow.is_waiting) {
            _.fe.stopMeasuring(false);
        }
    }

    /// During a comparison, for content whose soft line breaks are removed.
    fn unbreakable(*_, cb_ctx: *!?, write: SinkCb) {
        const before = _.fe.flat;
        const is_waiting = _.fe.follow.is_waiting;
        _.fe.follow.is_waiting = false;
        _.fe.flat.depth += 1;
        _.fe.flat.flat_from = @min(before.flat_from, _.fe.flat.depth);
        write(cb_ctx, _);
        _.fe.follow.is_waiting = is_waiting;
        _.fe.flat.leaveUnbreakable(before);
    }

    fn flatLine(*_, mode: LineMode) {
        if (!_.isInFlatGroup()) {
            _.fe.followLine(mode);
            return;
        }
        _.mayBreak();
        _.fe.flat.has_line = true;
        switch (mode) {
            .Soft, .SoftEmpty => {},
            .SoftOrSpace, .SoftOrSpaceEmpty => _.space(),
            .Hard, .Empty => _.notFlat(),
        }
    }

    fn lineOf(*_, mode: LineMode) {
        if (_.fe.flat.isOn()) {
            _.flatLine(mode);
        } else {
            _.writeElement(FormatElement{ Line: mode });
        }
    }

    fn line(*_) { _.lineOf(.SoftOrSpace); }
    fn softLine(*_) { _.lineOf(.Soft); }
    fn hardLine(*_) { _.lineOf(.Hard); }

    fn expandParent(*_) {
        if (_.fe.flat.isOn()) {
            _.fe.forceBreak();
        } else {
            _.writeElement(.ExpandParent);
        }
    }

    fn boundary(*_) {
        if (!_.fe.flat.isOn()) {
            _.writeElement(.LineSuffixBoundary);
        }
    }

    fn groupId(*_): GroupId {
        if (f := _.hooks.group_id_fn) return f(_.hooks.ctx, "");
        return 0;
    }

    fn startGroupOf(*_, mode: GroupMode, id: GroupId?) {
        if (_.fe.flat.isOn()) {
            _.fe.flat.depth += 1;
            _.fe.flat.has_group = true;
            if (_.isInFlatGroup()) {
                _.fe.flat.matches = _.fe.flat.matches && mode.isFlat();
            } else {
                _.fe.openGroup(mode, id);
            }
        } else {
            _.has_group = true;
            _.tag(Tag{ StartGroup: GroupTag.init().withId(id).withMode(mode) });
        }
    }

    fn startGroup(*_) { _.startGroupOf(.Flat, null); }

    fn endGroup(*_) {
        if (!_.fe.flat.isOn()) {
            _.tag(.EndGroup);
            return;
        }
        if (@as(usize, _.fe.flat.depth) == _.fe.follow.open.len()) {
            _.fe.closeGroup();
        }
        _.fe.flat.depth -= 1;
    }

    fn group(*_, cb_ctx: *!?, write: SinkCb) {
        _.startGroup();
        write(cb_ctx, _);
        _.endGroup();
    }

    fn groupIf(*_, condition: bool, cb_ctx: *!?, write: SinkCb) {
        if (condition) _.startGroup();
        write(cb_ctx, _);
        if (condition) _.endGroup();
    }

    fn groupWith(*_, should_expand: bool, id: GroupId?, cb_ctx: *!?, write: SinkCb) {
        const mode: GroupMode = if (should_expand) .Expand else .Flat;
        _.startGroupOf(mode, id);
        write(cb_ctx, _);
        _.endGroup();
    }

    /// `group(indent(line), { id })`.
    fn indentedLineGroup(*_, id: GroupId) {
        if (_.fe.flat.isOn()) {
            _.groupWith(false, id, null, cbEmitIndentLine);
        } else {
            _.writeElement(FormatElement{ IndentedLineGroup: id });
        }
    }

    fn tagged(*_, start_tag: Tag, end_tag: Tag, cb_ctx: *!?, write: SinkCb) {
        if (!_.fe.flat.isOn()) _.tag(start_tag);
        write(cb_ctx, _);
        if (!_.fe.flat.isOn()) _.tag(end_tag);
    }

    fn indent(*_, cb_ctx: *!?, write: SinkCb) {
        const before = _.fe.follow.indent();
        _.tagged(.StartIndent, .EndIndent, cb_ctx, write);
        _.fe.follow.indentation = before;
    }

    fn indentIf(*_, condition: bool, cb_ctx: *!?, write: SinkCb) {
        if (condition) {
            _.indent(cb_ctx, write);
        } else {
            write(cb_ctx, _);
        }
    }

    fn dedent(*_, mode: DedentMode, cb_ctx: *!?, write: SinkCb) {
        const before = _.fe.follow.dedent();
        _.fe.flat.matches = _.fe.flat.matches && (!_.fe.flat.isFollowing() || mode == .Level);
        _.tagged(Tag{ StartDedent: mode }, Tag{ EndDedent: mode }, cb_ctx, write);
        _.fe.follow.indentation = before;
    }

    fn alignBy(*_, count: u32, cb_ctx: *!?, write: SinkCb) {
        if (count == 0) {
            write(cb_ctx, _);
            return;
        }
        const before = _.fe.follow.alignBy(count);
        _.tagged(Tag{ StartAlign: count }, .EndAlign, cb_ctx, write);
        _.fe.follow.indentation = before;
    }

    fn memberChainLabel(*_, cb_ctx: *!?, write: SinkCb) {
        _.tagged(Tag{ StartLabelled: .MemberChain }, .EndLabelled, cb_ctx, write);
    }

    fn indentIfGroupBreaks(*_, id: GroupId, cb_ctx: *!?, write: SinkCb) {
        if (_.fe.flat.isOn()) {
            _.indentIf(_.fe.follow.isExpanded(id), cb_ctx, write);
            return;
        }
        _.tagged(Tag{ StartIndentIfGroupBreaks: id }, Tag{ EndIndentIfGroupBreaks: id }, cb_ctx, write);
    }

    /// During a comparison, the caller has to call `write` itself, at the end of the line.
    fn lineSuffix(*_, cb_ctx: *!?, write: SinkCb) {
        if (!_.fe.flat.isOn()) {
            _.tagged(.StartLineSuffix, .EndLineSuffix, cb_ctx, write);
        }
    }

    fn indentBetween(*_, before: LineMode, after: LineMode?, cb_ctx: *!?, write: SinkCb) {
        const saved = _.fe.follow.indent();
        if (_.fe.flat.isOn()) {
            _.flatLine(before);
        } else {
            _.tag(Tag{ StartIndentWithLine: before });
        }
        write(cb_ctx, _);
        _.fe.follow.indentation = saved;
        _.endIndent(after);
    }

    fn endIndent(*_, after: LineMode?) {
        if (_.fe.flat.isOn()) {
            if (a := after) _.flatLine(a);
        } else {
            if (a := after) {
                _.tag(Tag{ EndIndentWithLine: a });
            } else {
                _.tag(.EndIndent);
            }
        }
    }

    fn blockIndent(*_, cb_ctx: *!?, write: SinkCb) {
        if (_.fe.flat.isOn() && (_.isInFlatGroup() || !_.fe.flat.isFollowing())) {
            _.notFlat();
        } else {
            _.indentBetween(.Hard, .Hard, cb_ctx, write);
        }
    }

    fn softBlockIndent(*_, cb_ctx: *!?, write: SinkCb) {
        _.indentBetween(.Soft, .Soft, cb_ctx, write);
    }

    fn softBlockIndentWithSpace(*_, has_space: bool, cb_ctx: *!?, write: SinkCb) {
        const mode: LineMode = if (has_space) .SoftOrSpace else .Soft;
        _.indentBetween(mode, mode, cb_ctx, write);
    }

    fn softLineIndentOrSpace(*_, cb_ctx: *!?, write: SinkCb) {
        _.indentBetween(.SoftOrSpace, null, cb_ctx, write);
    }

    fn tokenIfBreaks(*_, tok: []const u8) {
        _.tokenIfBreaksBefore(tok, .LineBreak);
    }

    fn tokenIfBreaksBefore(*_, tok: []const u8, after: After) {
        if (!_.fe.flat.isOn()) {
            let wrap = TokenWrapCtx{ sink: _, tok: tok };
            _.conditional(.Expanded, null, unsafe { &wrap }, cbEmitTokenSink);
        } else if (!_.isInFlatGroup() && _.fe.isExpandedAt(tok, after)) {
            let wrap = TokenWrapCtx{ sink: _, tok: tok };
            _.fe.onlyIfExpanded(unsafe { &wrap }, cbEmitToken);
        } else if (_.fe.follow.is_waiting) {
            _.fe.flat.matches = _.fe.flat.matches && !_.fe.follow.isMeasuringAsExpanded();
        }
    }

    fn tokenIfFits(*_, tok: []const u8) {
        if (!_.fe.flat.isOn()) {
            let wrap = TokenWrapCtx{ sink: _, tok: tok };
            _.conditional(.Flat, null, unsafe { &wrap }, cbEmitTokenSink);
            return;
        }
        _.fe.flat.first_break = @min(_.fe.flat.first_break, _.fe.flat.cursor);
        if (!_.isInFlatGroup() && _.fe.isExpanded()) {
            _.fe.onlyIfFlat(@as(u32, @intCast(tok.len)));
        } else {
            if (_.fe.follow.is_waiting) {
                _.fe.flat.matches = _.fe.flat.matches && !_.fe.follow.isMeasuringAsExpanded();
            }
            _.token(tok);
        }
    }

    fn conditional(*_, mode: PrintMode, id: GroupId?, cb_ctx: *!?, write: SinkCb) {
        if (!_.fe.flat.isOn()) {
            const cond = Condition.init(mode).withGroupId(id);
            _.tagged(Tag{ StartConditionalContent: cond }, .EndConditionalContent, cb_ctx, write);
            return;
        }
        const expanded = _.isConditionExpanded(id);
        if (mode == .Flat && !expanded) {
            write(cb_ctx, _);
        } else if (mode == .Expanded && expanded) {
            let wrap = CondWriteCtx{ sink: _, cb_ctx: cb_ctx, cb: write };
            _.fe.onlyIfExpanded(unsafe { &wrap }, cbEmitCondWrite);
        }
    }

    fn isConditionExpanded(*_, id: GroupId?): bool {
        _.fe.flat.first_break = @min(_.fe.flat.first_break, _.fe.flat.cursor);
        let is_expanded = false;
        if (gid := id) {
            _.fe.flat.matches = _.fe.flat.matches
                && (_.fe.flat.isFollowing() || @as(usize, gid) > _.fe.flat.first_group);
            is_expanded = _.fe.follow.isExpanded(gid);
        } else {
            is_expanded = !_.isInFlatGroup() && _.fe.isExpandedAt("(", .LineBreak);
        }
        // To a measurement that started before it, a group is expanded.
        _.fe.flat.matches = _.fe.flat.matches && (is_expanded || id != null || !_.fe.follow.is_waiting);
        return is_expanded;
    }

    fn ifBreaks(*_, id: GroupId?, cb_ctx: *!?, write: SinkCb) {
        _.conditional(.Expanded, id, cb_ctx, write);
    }

    fn ifFits(*_, id: GroupId?, cb_ctx: *!?, write: SinkCb) {
        _.conditional(.Flat, id, cb_ctx, write);
    }

    fn startFill(*_) {
        if (!_.fe.flat.isOn()) _.tag(.StartFill);
    }

    fn endFill(*_) {
        if (!_.fe.flat.isOn()) _.tag(.EndFill);
    }

    fn entry(*_, cb_ctx: *!?, write: SinkCb) {
        _.tagged(.StartEntry, .EndEntry, cb_ctx, write);
    }

    // The rest is only for writing a document.

    fn capture(*_, cb_ctx: *!?, write: SinkCb): Interned {
        let slot: CaptureSlot = 0;
        if (f := _.hooks.start_capture_fn) slot = f(_.hooks.ctx);
        write(cb_ctx, _);
        if (f := _.hooks.end_capture_fn) return f(_.hooks.ctx, slot);
        return 0;
    }

    fn intern(*_, cb_ctx: *!?, write: SinkCb): FormatElement? {
        let slot: CaptureSlot = 0;
        if (f := _.hooks.start_capture_fn) slot = f(_.hooks.ctx);
        write(cb_ctx, _);
        if (f := _.hooks.end_intern_fn) return f(_.hooks.ctx, slot);
        return null;
    }

    fn groupFrom(*_, reserved: usize, should_expand: bool) {
        _.has_group = true;
        if (f := _.hooks.group_from_fn) f(_.hooks.ctx, reserved, should_expand);
    }

    fn element(*_, elem: FormatElement?) {
        if (el := elem) _.writeElement(el);
    }

    /// Like a `Memoized`.
    fn captured(*_, content: Interned) {
        let elems = emptyElements();
        if (f := _.hooks.interned_elems_fn) elems = f(_.hooks.ctx, content);
        if (elems.len == 0) return;
        if (elems.len == 1) {
            _.writeElement(elems[0]);
        } else {
            _.writeElement(FormatElement{ Interned: content });
        }
    }

    fn willBreak(content: Interned): bool {
        if (f := _.hooks.will_break_fn) return f(_.hooks.ctx, content);
        return false;
    }

    fn variant(*_, cb_ctx: *!?, write: SinkCb): Interned {
        let wrap = EntryWrapCtx{ sink: _, cb_ctx: cb_ctx, cb: write };
        return _.capture(unsafe { &wrap }, cbEmitEntry);
    }

    fn bestFitting(*_, variants: []const Interned, fallback: Fallback) {
        if (f := _.hooks.best_fitting_fn) {
            const elem = f(_.hooks.ctx, variants, fallback);
            _.writeElement(elem);
        }
    }

    fn withoutSoftLines(*_, content: Interned) {
        if (f := _.hooks.without_soft_lines_fn) {
            f(_.hooks.ctx, content);
        } else {
            _.writeElement(FormatElement{ Interned: content });
        }
    }
}
