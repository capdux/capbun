// Source: bun-v1.5.0 src/format/js/settled/emit/expression.rs | Eco: standalone
//! Expression and template literal emission for the settled JS formatter.
import tree from "../tree.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;

pub enum Grouped: u8 { First, Last }
pub enum AssignmentLayout: u8 { BreakAfterOperator, NeverBreakAfterOperator, Fluid, Chain, ChainTail }
pub enum FunctionOptions: u8 { None, Cached, Grouped }
pub enum Flavor: u8 { Prettier, Oxfmt }
pub enum DedentMode: u8 { Level, Root }
pub enum FormatTag: u8 { StartIndent, EndIndent }
pub enum FlatState: u8 { Off, On, Following }

pub struct ArrowOptions { assignment_layout: AssignmentLayout? = null, grouped: Grouped? = null, caches: bool = false }
pub union(enum) ExprOptions {
    None, Arrow: ArrowOptions, Function: FunctionOptions,
    fn ofArrow(): ArrowOptions { return switch (_) { .Arrow opts => opts, else => ArrowOptions{} }; }
    fn ofFunction(): FunctionOptions { return switch (_) { .Function opts => opts, else => .None }; }
}

pub struct LeftEdge { start: Id = NONE, end: Id = NONE }
pub struct InternedRef { handle: u32 = 0, will_break: bool = false }

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const SpanFn = *const fn (*!?, u32, u32) void;
pub const SpanBoolFn = *const fn (*!?, u32, u32) bool; pub const StrFn = *const fn (*!?, []const u8) void;
pub const StrBoolFn = *const fn (*!?, []const u8, u8) bool; pub const NumCheckFn = *const fn (*!?, []const u8) bool;
pub const ArrowEmitFn = *const fn (*!?, Id, ArrowOptions) void; pub const FnEmitFn = *const fn (*!?, Id, FunctionOptions) void;
pub const CondEmitFn = *const fn (*!?, Id, bool) void; pub const LeftEdgeFn = *const fn (*!?, Id) LeftEdge;
pub const WriteTagFn = *const fn (*!?, FormatTag) void; pub const EmitCb = *const fn (*ExprEmitter, Id) void;
pub const ShortcutFn = *const fn (*!?, Id, *ExprEmitter, EmitCb) void;
pub const GroupCb = *const fn (*ExprEmitter, Id, u32, bool, u32, InternedRef?) void;
pub const InternFn = *const fn (*!?, *ExprEmitter, Id, EmitCb) InternedRef?; pub const ElemFn = *const fn (*!?, InternedRef?) void;
pub const DedentFn = *const fn (*!?, DedentMode, *ExprEmitter, Id, u32, bool, u32, InternedRef?, GroupCb) void;
pub const AlignFn = *const fn (*!?, u32, *ExprEmitter, Id, u32, bool, u32, InternedRef?, GroupCb) void;
pub const WrapFn = *const fn (*!?, *ExprEmitter, Id, u32, bool, u32, InternedRef?, GroupCb) void;

pub struct EmitterHooks {
    ctx: *!? = null,
    is_safe_to_recurse_fn: BoolFn? = null, give_up_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null,
    needs_parentheses_fn: IdBoolFn? = null, has_preferred_quotes_fn: StrBoolFn? = null,
    is_trimmed_number_fn: NumCheckFn? = null, may_have_embedded_lang_fn: IdBoolFn? = null,
    has_newline_fn: SpanBoolFn? = null, is_binaryish_fn: IdBoolFn? = null, left_edge_end_fn: LeftEdgeFn? = null,
    source_fn: SpanFn? = null, wide_source_fn: SpanFn? = null, text_fn: StrFn? = null,
    token_fn: StrFn? = null, keyword_fn: StrFn? = null, space_fn: VoidFn? = null, boundary_fn: VoidFn? = null,
    shortcut_fn: ShortcutFn? = null, member_expression_fn: IdFn? = null, call_expression_fn: IdFn? = null,
    object_pattern_fn: IdFn? = null, object_like_fn: IdFn? = null, array_pattern_fn: IdFn? = null, array_fn: IdFn? = null,
    arrow_function_fn: ArrowEmitFn? = null, function_fn: FnEmitFn? = null, binary_fn: IdFn? = null,
    assignment_like_fn: IdFn? = null, conditional_like_fn: CondEmitFn? = null, new_expression_fn: IdFn? = null,
    jsx_element_fn: IdFn? = null, type_arguments_fn: IdFn? = null, class_fn: IdFn? = null, sequence_fn: IdFn? = null,
    in_parens_if_breaks_fn: IdFn? = null, import_expression_fn: IdFn? = null, ty_fn: IdFn? = null,
    intern_fn: InternFn? = null, element_fn: ElemFn? = null, capture_without_soft_lines_fn: ElemFn? = null,
    group_fn: WrapFn? = null, soft_block_indent_fn: WrapFn? = null, unbreakable_fn: WrapFn? = null,
    dedent_fn: DedentFn? = null, align_fn: AlignFn? = null, write_tag_fn: WriteTagFn? = null,
}

fn cbBareExprDefault(e: *ExprEmitter, id: Id) { e.bareExpr(id, .None); }
fn cbExprOrType(e: *ExprEmitter, id: Id) { e.exprOrType(id); }

fn cbAwaitInner(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, d: InternedRef?) {
    * = a; * = b; * = c; * = d;
    e.keyword("await"); e.expr(e.node(id).a);
}
fn cbAwaitSoftIndent(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, d: InternedRef?) {
    e.softBlockIndent(id, a, b, c, d, cbAwaitInner);
}
fn cbAsInner(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, d: InternedRef?) {
    * = a; * = b; * = c; * = d;
    const n = e.node(id);
    e.expr(n.a); e.space();
    e.keyword(if (n.kind == .As) "as" else "satisfies");
    if (f := e.hooks.ty_fn) f(e.hooks.ctx, n.b);
}
fn cbAsSoftIndent(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, d: InternedRef?) {
    e.softBlockIndent(id, a, b, c, d, cbAsInner);
}
fn cbFlatSubUnbreakable(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, d: InternedRef?) {
    * = a; * = b; * = c; * = d; e.exprOrType(id);
}
fn cbFlatSubGroup(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, d: InternedRef?) {
    e.token("${");
    if (f := e.hooks.unbreakable_fn) { f(e.hooks.ctx, e, id, a, b, c, d, cbFlatSubUnbreakable); } else { e.exprOrType(id); }
    e.token("}");
}
fn cbEmitElement(e: *ExprEmitter, id: Id, a: u32, b: bool, c: u32, content: InternedRef?) {
    * = id; * = a; * = b; * = c;
    if (f := e.hooks.element_fn) f(e.hooks.ctx, content);
}

fn cbSubInner(e: *ExprEmitter, id: Id, a: u32, breaks: bool, c: u32, content: InternedRef?) {
    if (!breaks) { if (f := e.hooks.capture_without_soft_lines_fn) f(e.hooks.ctx, content); return; }
    let stripped = id;
    while (e.kind(stripped) == .NonNull) { stripped = e.node(stripped).a; }
    const sk = e.kind(stripped);
    const k = e.kind(id);
    const is_indented = sk == .Dot || sk == .Index || switch (k) {
        .Cond, .Seq, .As, .Satisfies, .Binary, .Logical, .Ident => true,
        else => false,
    };
    if (is_indented) { e.softBlockIndent(id, a, breaks, c, content, cbEmitElement); }
    else { if (f := e.hooks.element_fn) f(e.hooks.ctx, content); }
}

fn cbSubAligned(e: *ExprEmitter, id: Id, indent: u32, breaks: bool, width: u32, content: InternedRef?) {
    const levels = indent / width;
    let i: u32 = 0;
    while (i < levels) : (i += 1) { if (f := e.hooks.write_tag_fn) f(e.hooks.ctx, .StartIndent); }
    cbSubInner(e, id, indent, breaks, width, content);
    i = 0;
    while (i < levels) : (i += 1) { if (f := e.hooks.write_tag_fn) f(e.hooks.ctx, .EndIndent); }
}

fn cbSubDedentAlign(e: *ExprEmitter, id: Id, indent: u32, breaks: bool, width: u32, content: InternedRef?) {
    if (f := e.hooks.align_fn) { f(e.hooks.ctx, indent % width, e, id, indent, breaks, width, content, cbSubAligned); }
    else { cbSubAligned(e, id, indent, breaks, width, content); }
}

fn cbSubGroup(e: *ExprEmitter, id: Id, indent: u32, breaks: bool, packed_flags: u32, content: InternedRef?) {
    const starts_line = (packed_flags & 1) != 0;
    const width = packed_flags >> 1;
    e.token("${");
    if (starts_line) {
        if (f := e.hooks.dedent_fn) { f(e.hooks.ctx, .Root, e, id, indent, breaks, width, content, cbSubInner); }
        else { cbSubInner(e, id, indent, breaks, width, content); }
    } else if (indent == 0) {
        cbSubInner(e, id, indent, breaks, width, content);
    } else {
        if (f := e.hooks.dedent_fn) { f(e.hooks.ctx, .Root, e, id, indent, breaks, width, content, cbSubDedentAlign); }
        else { cbSubDedentAlign(e, id, indent, breaks, width, content); }
    }
    e.boundary(); e.token("}");
}

pub struct ExprEmitter {
    src: []const u8 = "", quote: u8 = '"', flavor: Flavor = .Prettier,
    flat: FlatState = .Off, indent_width: u32 = 2, hooks: EmitterHooks = EmitterHooks{},

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id {
        if (f := _.hooks.list_fn) return f(_.hooks.ctx, id);
        let empty: [0]Id = undefined; return empty[0..0];
    }
    fn slice(start: u32, end: u32): []const u8 {
        const s = start as usize; const e = end as usize;
        return if (s > _.src.len || e > _.src.len || s > e) "" else _.src[s..e];
    }
    fn textOf(id: Id): []const u8 { const n = _.node(id); return _.slice(n.start, n.end); }
    fn isFlat(): bool { return _.flat != .Off; }
    fn needsParens(id: Id): bool { if (f := _.hooks.needs_parentheses_fn) return f(_.hooks.ctx, id); return false; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn source(*_, start: u32, end: u32) { if (f := _.hooks.source_fn) f(_.hooks.ctx, start, end); }
    fn sourceOf(*_, id: Id) { const n = _.node(id); _.source(n.start, n.end); }
    fn wideSource(*_, start: u32, end: u32) { if (f := _.hooks.wide_source_fn) f(_.hooks.ctx, start, end); }
    fn text(*_, s: []const u8) { if (f := _.hooks.text_fn) f(_.hooks.ctx, s); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIf(*_, cond: bool, s: []const u8) { if (cond) _.token(s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn boundary(*_) { if (f := _.hooks.boundary_fn) f(_.hooks.ctx); }

    fn softBlockIndent(*_, id: Id, a: u32, b: bool, c: u32, d: InternedRef?, cb: GroupCb) {
        if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, id, a, b, c, d, cb); } else { cb(_, id, a, b, c, d); }
    }
    fn group(*_, id: Id, a: u32, b: bool, c: u32, d: InternedRef?, cb: GroupCb) {
        if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, id, a, b, c, d, cb); } else { cb(_, id, a, b, c, d); }
    }

    fn expr(*_, id: Id) {
        const n = _.node(id);
        if (n.kind == .Ident && n.op == .Ident) { _.source(n.start, n.end); return; }
        switch (n.kind) {
            .This, .Null, .Bool, .Super, .PrivateName, .Meta => _.source(n.start, n.end),
            .Str => _.emitString(id),
            else => _.compoundExpr(id),
        }
    }

    fn compoundExpr(*_, id: Id) {
        const parens = _.needsParens(id);
        _.tokenIf(parens, "(");
        if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, cbBareExprDefault); } else { _.bareExpr(id, .None); }
        _.tokenIf(parens, ")");
    }

    /// For an expression whose line breaks may belong to the group around it, or whose label matters.
    fn exprWithoutShortcut(*_, id: Id) { _.exprWith(id, .None); }

    fn exprWith(*_, id: Id, options: ExprOptions) {
        const parens = _.needsParens(id);
        _.tokenIf(parens, "("); _.bareExpr(id, options); _.tokenIf(parens, ")");
    }

    fn bareExpr(*_, id: Id, options: ExprOptions) {
        if (f := _.hooks.is_safe_to_recurse_fn) { if (!f(_.hooks.ctx)) { _.giveUp(); return; } }
        const n = _.node(id);
        switch (n.kind) {
            .Dot, .Index => { if (f := _.hooks.member_expression_fn) f(_.hooks.ctx, id); },
            .Call => { if (f := _.hooks.call_expression_fn) f(_.hooks.ctx, id); },
            .Ident, .This, .Null, .Bool, .Super, .PrivateName, .Meta => _.source(n.start, n.end),
            .Str => _.emitString(id),
            .Num => _.emitNumber(id),
            .Object => {
                if (n.has(Flag.TARGET)) { if (f := _.hooks.object_pattern_fn) f(_.hooks.ctx, id); }
                else { if (f := _.hooks.object_like_fn) f(_.hooks.ctx, id); }
            },
            .Array => {
                if (n.has(Flag.TARGET)) { if (f := _.hooks.array_pattern_fn) f(_.hooks.ctx, id); }
                else { if (f := _.hooks.array_fn) f(_.hooks.ctx, id); }
            },
            .Arrow => { if (f := _.hooks.arrow_function_fn) f(_.hooks.ctx, id, options.ofArrow()); },
            .Fn => { if (f := _.hooks.function_fn) f(_.hooks.ctx, id, options.ofFunction()); },
            .Binary, .Logical => { if (f := _.hooks.binary_fn) f(_.hooks.ctx, id); },
            .Unary => {
                const len: u32 = switch (n.op) { .Typeof, .Delete => 6, .Void => 4, else => 1 };
                _.source(n.start, n.start + len);
                if (len > 1) _.space();
                _.expr(n.a);
            },
            .Update => {
                const op = if (n.op == .PlusPlus) "++" else "--";
                _.tokenIf(n.has(Flag.PREFIX), op); _.expr(n.a); _.tokenIf(!n.has(Flag.PREFIX), op);
            },
            .Assign => {
                if (n.has(Flag.TARGET)) { _.expr(n.a); _.space(); _.keyword("="); _.expr(n.b); }
                else { if (f := _.hooks.assignment_like_fn) f(_.hooks.ctx, id); }
            },
            .Cond => { if (f := _.hooks.conditional_like_fn) f(_.hooks.ctx, id, false); },
            .Await => _.awaitExpression(id),
            .Template => _.templateLiteral(id),
            .New => { if (f := _.hooks.new_expression_fn) f(_.hooks.ctx, id); },
            .As, .Satisfies => _.asOrSatisfies(id),
            .NonNull => { _.expr(n.a); _.token("!"); },
            .Spread => { _.token("..."); _.expr(n.a); },
            .Jsx => { if (f := _.hooks.jsx_element_fn) f(_.hooks.ctx, id); },
            .Regex => _.wideSource(n.start, n.end),
            .BigInt => {
                let has_upper = false;
                for (b of _.textOf(id)) { if (b >= 'A' && b <= 'Z') { has_upper = true; break; } }
                if (has_upper) { _.giveUp(); } else { _.source(n.start, n.end); }
            },
            .Tagged => {
                _.expr(n.a);
                if (f := _.hooks.type_arguments_fn) f(_.hooks.ctx, n.b);
                _.boundary(); _.expr(n.c);
            },
            .Class => { if (f := _.hooks.class_fn) f(_.hooks.ctx, id); },
            .Seq => { if (f := _.hooks.sequence_fn) f(_.hooks.ctx, id); },
            .Yield => {
                _.token("yield"); _.tokenIf(n.has(Flag.STAR), "*");
                if (n.a != NONE) {
                    _.space();
                    let is_bin = false;
                    if (f := _.hooks.is_binaryish_fn) { is_bin = f(_.hooks.ctx, n.a); }
                    if (is_bin && _.flavor == .Oxfmt) { if (f := _.hooks.in_parens_if_breaks_fn) f(_.hooks.ctx, n.a); }
                    else { _.expr(n.a); }
                }
            },
            .ImportCall => { if (f := _.hooks.import_expression_fn) f(_.hooks.ctx, id); },
            else => _.giveUp(),
        }
    }

    fn emitString(*_, id: Id) {
        const n = _.node(id);
        const start_idx = n.start as usize;
        const is_plain = start_idx < _.src.len && _.src[start_idx] == _.quote && !n.has(Flag.ESCAPE);
        let preferred = true;
        if (f := _.hooks.has_preferred_quotes_fn) { preferred = f(_.hooks.ctx, _.textOf(id), _.quote); }
        if (!is_plain && !preferred) { _.giveUp(); return; }
        _.wideSource(n.start, n.end);
    }

    fn emitNumber(*_, id: Id) {
        let ok = true;
        if (f := _.hooks.is_trimmed_number_fn) { ok = f(_.hooks.ctx, _.textOf(id)); }
        if (ok) { _.sourceOf(id); } else { _.giveUp(); }
    }

    fn awaitExpression(*_, id: Id) {
        const n = _.node(id);
        const parent = _.node(n.parent);
        const is_callee_or_obj = parent.a == id && switch (parent.kind) {
            .Dot, .Index, .Call => true, .New => _.flavor == .Oxfmt, else => false,
        };
        if (!is_callee_or_obj) { cbAwaitInner(_, id, 0, false, 0, null); return; }
        let edge = LeftEdge{};
        if (f := _.hooks.left_edge_end_fn) { edge = f(_.hooks.ctx, id); }
        if (_.kind(edge.end) != .Await) { _.group(id, 0, false, 0, null, cbAwaitSoftIndent); }
        else { cbAwaitSoftIndent(_, id, 0, false, 0, null); }
    }

    fn asOrSatisfies(*_, id: Id) {
        const n = _.node(id);
        const parent = _.node(n.parent);
        const is_callee_or_obj = parent.a == id && switch (parent.kind) {
            .Dot, .Index, .Call => true, .New => _.flavor == .Prettier, else => false,
        };
        if (is_callee_or_obj) { _.group(id, 0, false, 0, null, cbAsSoftIndent); }
        else { cbAsInner(_, id, 0, false, 0, null); }
    }

    // ───────────────────────────── templates ─────────────────────────────

    fn templateLiteral(*_, id: Id) {
        let embedded = false;
        if (f := _.hooks.may_have_embedded_lang_fn) { embedded = f(_.hooks.ctx, id); }
        if (embedded) { _.giveUp(); } else { _.templateLike(id); }
    }

    fn templateLike(*_, id: Id) {
        _.boundary(); _.token("`");
        const parts = _.list(id);
        const width: u32 = if (_.indent_width > 0) _.indent_width else 1;
        let indentation: u32 = 0;
        let i: usize = 0;
        while (i < parts.len) : (i += 2) {
            const q = _.node(parts[i]);
            const has_sub = i + 1 < parts.len;
            const end = q.end - (if (has_sub) @as(u32, 2) else @as(u32, 1));
            const raw = _.slice(q.start + 1, end);
            if (!has_sub || i + 2 >= parts.len) { _.quasi(q.start + 1, end); break; }
            const sub_id = parts[i + 1]; const next_id = parts[i + 2];
            _.quasi(q.start + 1, end);
            if (_.flat != .Off) { _.flatSubstitution(sub_id); continue; }
            if (lb := std.mem.lastIndexOfScalar(u8, raw, '\n')) {
                indentation = 0;
                for (byte of raw[lb + 1..]) {
                    if (byte == '\t') { indentation += width - indentation % width; }
                    else if (byte == ' ') { indentation += 1; } else { break; }
                }
            }
            const starts_line = indentation == 0 && raw.len > 0 && raw[raw.len - 1] == '\n';
            let has_lb = false;
            if (f := _.hooks.has_newline_fn) { has_lb = f(_.hooks.ctx, q.end, _.node(next_id).start); }
            _.substitution(sub_id, has_lb, starts_line, indentation);
        }
        _.token("`");
    }

    fn quasi(*_, start: u32, end: u32) {
        if (_.isFlat() && _.flat != .Following) { _.source(start, end); } else { _.text(_.slice(start, end)); }
    }

    fn exprOrType(*_, id: Id) {
        if (_.kind(id).isType()) { if (f := _.hooks.ty_fn) f(_.hooks.ctx, id); } else { _.expr(id); }
    }

    fn flatSubstitution(*_, id: Id) { _.group(id, 0, false, 0, null, cbFlatSubGroup); }

    fn substitution(*_, id: Id, has_line_break: bool, starts_line: bool, indentation: u32) {
        let content: InternedRef? = null;
        if (f := _.hooks.intern_fn) { content = f(_.hooks.ctx, _, id, cbExprOrType); }
        let content_breaks = false;
        if (c := content) { content_breaks = c.will_break; }
        const breaks = has_line_break || content_breaks;
        const width: u32 = if (_.indent_width > 0) _.indent_width else 1;
        const packed_flags: u32 = (width << 1) | (if (starts_line) @as(u32, 1) else @as(u32, 0));
        _.group(id, indentation, breaks, packed_flags, content, cbSubGroup);
    }
}
