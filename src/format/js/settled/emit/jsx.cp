// Source: bun-v1.5.0 src/format/js/settled/emit/jsx.rs | Eco: standalone

import tree_mod from "../tree.cp";
import emit_mod from "./mod.cp";

const Id = tree_mod.Id;
const K = tree_mod.K;
const NONE = tree_mod.NONE;
const Node = tree_mod.Node;
const Flag = tree_mod.Flag;
const OwnedList = tree_mod.OwnedList;
const Emitter = emit_mod.Emitter;

pub enum JsxNodeKind: u8 { Container, Tag, SelfClosingTag }

pub struct JsxNode {
    id: Id,
    kind: JsxNodeKind,

    fn isTag(): bool { return _.kind != .Container; }
    fn isSelfClosingElement(): bool { return _.kind == .SelfClosingTag; }
    fn isExpressionContainer(): bool { return _.kind == .Container; }
}

pub enum JsxSeparator: u8 { JsxWhitespace, Line, SoftLine, HardLine }

pub struct JsxTextSpan {
    start: u32,
    end: u32,
    is_single_space: bool = false,
}

pub union(enum) JsxChild {
    Text: JsxTextSpan,
    Node: JsxNode,
}

pub union(enum) JsxItem {
    Word: []const u8,
    Node: JsxNode,
}

pub union(enum) JsxPart {
    Separator: JsxSeparator,
    Content: u32,
}

pub struct JsxEmitHooks {
    token: *const fn (*!, []const u8) void,
    token_if_breaks: *const fn (*!, []const u8) void,
    space: *const fn (*!) void,
    line: *const fn (*!) void,
    soft_line: *const fn (*!) void,
    hard_line: *const fn (*!) void,
    empty_line: *const fn (*!) void,
    boundary: *const fn (*!) void,
    source_of: *const fn (*!, Id) void,
    wide_source: *const fn (*!, u32, u32) void,
    text: *const fn (*!, []const u8) void,
    expr: *const fn (*!, Id) void,
    type_arguments: *const fn (*!, Id) void,
    needs_parentheses: *const fn (*!, Id) bool,
    has_comments_between: *const fn (*!, u32, u32) bool,
    has_leading_comments: *const fn (*!, Id, Id) bool,
    emit_leading_comments: *const fn (*!, Id, Id) void,
    emit_jsx_brace_comments: *const fn (*!, Id) void,
    start_group: *const fn (*!, bool) void,
    end_group: *const fn (*!) void,
    start_indent: *const fn (*!) void,
    end_indent: *const fn (*!) void,
    start_fill: *const fn (*!) void,
    end_fill: *const fn (*!) void,
    start_entry: *const fn (*!) void,
    end_entry: *const fn (*!) void,
    strip_non_null: *const fn (*!, Id) Id,
}

pub fn isJsxWhitespace(b: u8): bool {
    return b == ' ' || b == '\t' || b == '\n' || b == '\r';
}

pub fn isMeaningfulJsxText(text: []const u8): bool {
    for (b of text) {
        if (!isJsxWhitespace(b)) return true;
    }
    return false;
}

fn isOnlyJsWhitespace(text: []const u8): bool {
    for (b of text) {
        if (b != ' ' && b != '\t' && b != '\n' && b != '\r' && b != 0x0b && b != 0x0c) return false;
    }
    return true;
}

pub struct JsxEmitter {
    emitter: *Emitter!,
    hooks_ctx: *!,
    hooks: *const JsxEmitHooks!,
    depth: u32 = 0,
    attribute_position_multiline: bool = false,

    fn node(id: Id): Node { return unsafe { _.emitter.node(id) }; }
    fn kind(id: Id): K { return unsafe { _.emitter.kind(id) }; }
    fn textOf(id: Id): []const u8 { return unsafe { _.emitter.textOf(id) }; }
    fn parent(id: Id): Id { return unsafe { _.emitter.parent(id) }; }
    fn parentKind(id: Id): K { return unsafe { _.emitter.parentKind(id) }; }

    fn token(*_, s: []const u8) { unsafe { _.hooks.token(_.hooks_ctx, s); } }
    fn tokenIfBreaks(*_, s: []const u8) { unsafe { _.hooks.token_if_breaks(_.hooks_ctx, s); } }
    fn space(*_) { unsafe { _.hooks.space(_.hooks_ctx); } }
    fn line(*_) { unsafe { _.hooks.line(_.hooks_ctx); } }
    fn softLine(*_) { unsafe { _.hooks.soft_line(_.hooks_ctx); } }
    fn hardLine(*_) { unsafe { _.hooks.hard_line(_.hooks_ctx); } }
    fn emptyLine(*_) { unsafe { _.hooks.empty_line(_.hooks_ctx); } }
    fn boundary(*_) { unsafe { _.hooks.boundary(_.hooks_ctx); } }
    fn sourceOf(*_, id: Id) { unsafe { _.hooks.source_of(_.hooks_ctx, id); } }
    fn expr(*_, id: Id) { unsafe { _.hooks.expr(_.hooks_ctx, id); } }
    fn giveUp(*_) { unsafe { _.emitter.giveUp(); } }

    fn jsxElement(*_, id: Id) {
        if (_.depth >= 256) { _.giveUp(); return; }
        _.depth += 1;
        defer _.depth -= 1;

        const p = _.parent(id);
        const pk = _.kind(p);
        if (pk == .Array || pk == .Jsx || pk == .JsxContainer || pk == .Cond || pk == .Call || pk == .New || pk == .ExprStmt) {
            _.jsxTagsAndChildren(id);
            return;
        }
        const needs_parens = unsafe { _.hooks.needs_parentheses(_.hooks_ctx, id) };
        const p_parent = _.node(p).parent;
        const should_expand = pk == .Arrow
            && _.kind(p_parent) == .Args
            && _.parentKind(p) == .Call
            && _.parentKind(_.parent(p)) == .JsxContainer;

        unsafe { _.hooks.start_group(_.hooks_ctx, should_expand); }
        if (!needs_parens) _.tokenIfBreaks("(");
        unsafe { _.hooks.start_indent(_.hooks_ctx); }
        _.softLine();
        if (pk == .Return || pk == .Arrow || pk == .Declarator || pk == .Assign || pk == .Prop || pk == .Logical) {
            unsafe { _.hooks.emit_leading_comments(_.hooks_ctx, p, id); }
        }
        _.jsxTagsAndChildren(id);
        unsafe { _.hooks.end_indent(_.hooks_ctx); }
        _.softLine();
        if (!needs_parens) _.tokenIfBreaks(")");
        unsafe { _.hooks.end_group(_.hooks_ctx); }
    }

    fn jsxClosing(*_, n: Node) {
        if (!_.node(n.a).has(Flag.SELF_CLOSING)) {
            _.token("</");
            if (n.b != NONE) _.sourceOf(n.b);
            _.token(">");
        }
    }

    fn jsxChild(*_, id: Id): JsxChild {
        const n = _.node(id);
        if (n.kind == .JsxText) {
            const text = _.textOf(id);
            let first_non_ws: u8? = null;
            for (b of text) { if (!isJsxWhitespace(b)) { first_non_ws = b; break; } }
            if (b := first_non_ws) {
                if ((b < ' ' || b >= 0x80) && isOnlyJsWhitespace(text)) _.giveUp();
            }
            return JsxChild{ Text: JsxTextSpan{ start: n.start, end: n.end } };
        }
        if (n.kind == .JsxContainer && _.kind(n.a) == .Str) {
            const text = _.textOf(n.a);
            if ((std.mem.eql(u8, text, "\" \"") || std.mem.eql(u8, text, "' '")) && !n.has(Flag.COMMENT)) {
                return JsxChild{ Text: JsxTextSpan{ start: 0, end: 0, is_single_space: true } };
            }
            let all_space_like = true;
            for (b of text) {
                if (b != ' ' && b != '\\' && b != '\n' && b != '"' && b != '\'') { all_space_like = false; break; }
            }
            const may_be_space = std.mem.indexOf(u8, text, "20") != null
                || std.mem.indexOf(u8, text, "40") != null
                || all_space_like;
            if (_.node(n.a).has(Flag.ESCAPE) && may_be_space) _.giveUp();
        }
        const k: JsxNodeKind = if (n.kind == .Jsx)
            (if (_.node(n.a).has(Flag.SELF_CLOSING)) .SelfClosingTag else .Tag)
        else
            .Container;
        return JsxChild{ Node: JsxNode{ id: id, kind: k } };
    }

    fn jsxRawSpace(*_) {
        const q = unsafe { _.emitter.options.quote };
        _.token(if (q == '"') "{\" \"}" else "{' '}");
    }

    fn jsxSeparator(*_, sep: JsxSeparator) {
        switch (sep) {
            .JsxWhitespace => { _.jsxRawSpace(); _.softLine(); },
            .Line => _.line(),
            .SoftLine => _.softLine(),
            .HardLine => _.hardLine(),
        }
    }

    fn jsxItem(*_, item: JsxItem) {
        switch (item) {
            .Word w => unsafe { _.hooks.text(_.hooks_ctx, w); },
            .Node jn => {
                if (jn.isTag()) _.expr(jn.id) else _.jsxContainer(jn.id);
            },
        }
    }

    fn jsxTagsAndChildren(*_, id: Id) {
        const n = _.node(id);
        const opening = _.node(n.a);
        let child_ids = OwnedList<Id>.init();
        {
            const raw_list = unsafe { _.emitter.tree.listOf(n) };
            for (cid of raw_list) { child_ids.push(cid); }
        }
        const child_list = child_ids.slice();
        const is_fragment = opening.a == NONE;

        if (child_list.len == 0 && !is_fragment) {
            _.jsxOpening(n.a);
            _.jsxClosing(n);
            return;
        }
        if (child_list.len == 1) {
            const only = child_list[0];
            if (_.kind(only) == .JsxText) {
                if (!is_fragment && !isMeaningfulJsxText(_.textOf(only))) { _.giveUp(); return; }
            } else {
                const inner_k = _.kind(_.node(only).a);
                if (inner_k == .Template || inner_k == .Tagged) {
                    _.jsxOpening(n.a);
                    _.jsxContainer(only);
                    _.jsxClosing(n);
                    return;
                }
            }
        }

        let contains_tag = false;
        let expr_count: usize = 0;
        let contains_text = false;
        let children = OwnedList<JsxChild>.init();
        let ci: usize = 0;
        while (ci < child_ids.len()) : (ci += 1) {
            const cid = child_ids.slice()[ci];
            const ch = _.jsxChild(cid);
            switch (ch) {
                .Text sp => {
                    const t: []const u8 = if (sp.is_single_space) " " else unsafe { _.emitter.slice(sp.start, sp.end) };
                    if (isMeaningfulJsxText(t)) contains_text = true;
                },
                .Node jn => {
                    if (jn.isTag()) contains_tag = true else expr_count += 1;
                },
            }
            children.push(ch);
        }

        const forced_break = opening.len > 1 || contains_tag || expr_count > 1;
        unsafe { _.hooks.start_group(_.hooks_ctx, forced_break); }
        _.jsxOpening(n.a);
        if (children.len() > 0) {
            unsafe { _.hooks.start_indent(_.hooks_ctx); }
            if (forced_break || !contains_text) _.hardLine() else _.softLine();
            let k: usize = 0;
            while (k < children.len()) : (k += 1) {
                const ch = children.slice()[k];
                switch (ch) {
                    .Text sp => {
                        const t: []const u8 = if (sp.is_single_space) " " else unsafe { _.emitter.slice(sp.start, sp.end) };
                        const trimmed = std.mem.trim(u8, t, " \t\r\n");
                        if (trimmed.len > 0) _.jsxItem(JsxItem{ Word: trimmed });
                    },
                    .Node jn => _.jsxItem(JsxItem{ Node: jn }),
                }
            }
            unsafe { _.hooks.end_indent(_.hooks_ctx); }
            if (forced_break || !contains_text) _.hardLine() else _.softLine();
        }
        _.jsxClosing(n);
        unsafe { _.hooks.end_group(_.hooks_ctx); }
    }

    fn shouldInlineJsxExpression(start_id: Id, start_is_child: bool): bool {
        let id = start_id;
        let is_child = start_is_child;
        while (true) {
            const n = _.node(id);
            switch (n.kind) {
                .Array, .Object, .Arrow, .Fn, .Template, .Tagged => return true,
                .Await => {
                    const inner = _.node(n.a);
                    if (inner.kind == .Jsx && _.node(inner.a).a != NONE) return true;
                    id = n.a;
                    is_child = false;
                },
                .Cond, .Logical, .Binary => return is_child,
                else => {
                    const stripped = unsafe { _.hooks.strip_non_null(_.hooks_ctx, id) };
                    return _.kind(stripped) == .Call;
                },
            }
        }
    }

    fn jsxContainer(*_, id: Id) {
        const e = _.node(id).a;
        if (e == NONE) {
            unsafe { _.hooks.start_group(_.hooks_ctx, false); }
            _.token("{");
            unsafe { _.hooks.emit_jsx_brace_comments(_.hooks_ctx, id); }
            _.boundary();
            _.token("}");
            unsafe { _.hooks.end_group(_.hooks_ctx); }
            return;
        }
        if (unsafe { _.hooks.has_leading_comments(_.hooks_ctx, id, e) }) {
            if (_.kind(e) == .Arrow && _.kind(_.node(e).d) != .Body) { _.giveUp(); return; }
            unsafe { _.hooks.start_group(_.hooks_ctx, false); }
            _.token("{");
            unsafe { _.hooks.start_indent(_.hooks_ctx); }
            _.softLine();
            unsafe { _.hooks.emit_leading_comments(_.hooks_ctx, id, e); }
            _.expr(e);
            unsafe { _.hooks.end_indent(_.hooks_ctx); }
            _.softLine();
            _.boundary();
            _.token("}");
            unsafe { _.hooks.end_group(_.hooks_ctx); }
            return;
        }
        const is_inline = _.shouldInlineJsxExpression(e, _.parentKind(id) == .Jsx);
        unsafe { _.hooks.start_group(_.hooks_ctx, false); }
        _.token("{");
        if (is_inline) {
            _.expr(e);
        } else {
            unsafe { _.hooks.start_indent(_.hooks_ctx); }
            _.softLine();
            _.expr(e);
            unsafe { _.hooks.end_indent(_.hooks_ctx); }
            _.softLine();
        }
        _.boundary();
        _.token("}");
        unsafe { _.hooks.end_group(_.hooks_ctx); }
    }

    fn jsxAttribute(*_, id: Id) {
        const n = _.node(id);
        if (unsafe { _.emitter.skip(n, n) }) return;
        if (n.kind == .JsxSpreadAttr) {
            _.token("{...");
            _.expr(n.a);
            _.token("}");
            return;
        }
        _.sourceOf(n.a);
        if (n.b == NONE) return;
        _.token("=");
        if (_.kind(n.b) == .JsxContainer) { _.jsxContainer(n.b); return; }

        const text = _.textOf(n.b);
        const content = if (text.len >= 2) text[1..text.len - 1] else "";
        const q = unsafe { _.emitter.options.jsx_quote };
        const other_q: u8 = if (q == '"') '\'' else '"';
        const expected_q: u8 = if (std.mem.indexOfScalar(u8, content, q) != null) other_q else q;
        const is_settled = std.mem.indexOf(u8, content, "&apos;") == null
            && std.mem.indexOf(u8, content, "&quot;") == null
            && text.len > 0 && text[0] == expected_q;
        if (!is_settled) {
            _.giveUp();
        } else {
            const val_n = _.node(n.b);
            unsafe { _.hooks.wide_source(_.hooks_ctx, val_n.start, val_n.end); }
        }
    }

    fn jsxOpening(*_, id: Id) {
        const n = _.node(id);
        if (unsafe { _.emitter.skip(n, n) }) return;
        if (n.a == NONE) { _.token("<>"); return; }

        let attr_ids = OwnedList<Id>.init();
        {
            const raw_attrs = unsafe { _.emitter.tree.listOf(n) };
            for (aid of raw_attrs) { attr_ids.push(aid); }
        }
        const attrs = attr_ids.slice();
        const is_self_closing = n.has(Flag.SELF_CLOSING);
        if (is_self_closing && attrs.len == 0) {
            _.token("<");
            _.sourceOf(n.a);
            unsafe { _.hooks.type_arguments(_.hooks_ctx, n.b); }
            _.space();
            _.token("/>");
            return;
        }
        if (attrs.len == 1 && _.kind(_.node(attrs[0]).b) == .JsxStr && !n.has(Flag.COMMENT)) {
            unsafe { _.hooks.start_group(_.hooks_ctx, false); }
            _.token("<");
            _.sourceOf(n.a);
            unsafe { _.hooks.type_arguments(_.hooks_ctx, n.b); }
            _.space();
            _.jsxAttribute(attrs[0]);
            if (is_self_closing) _.space();
            _.token(if (is_self_closing) "/>" else ">");
            unsafe { _.hooks.end_group(_.hooks_ctx); }
            return;
        }

        const bracket_same = unsafe { _.emitter.options.bracket_same_line };
        let has_trailing_comment = false;
        if (n.has(Flag.COMMENT) && attrs.len > 0) {
            const last_end = _.node(attrs[attrs.len - 1]).end;
            has_trailing_comment = unsafe { _.hooks.has_comments_between(_.hooks_ctx, last_end, n.end) };
        }
        const is_bracket_on_same_line = attrs.len == 0 || (bracket_same && !has_trailing_comment);

        unsafe { _.hooks.start_group(_.hooks_ctx, false); }
        _.token("<");
        _.sourceOf(n.a);
        unsafe { _.hooks.type_arguments(_.hooks_ctx, n.b); }
        if (attrs.len > 0) {
            unsafe { _.hooks.start_indent(_.hooks_ctx); }
            let i: usize = 0;
            while (i < attrs.len) : (i += 1) {
                if (i == 0) {
                    if (_.attribute_position_multiline) _.hardLine() else _.line();
                } else {
                    const prev_end = _.node(attrs[i - 1]).end;
                    if (unsafe { _.emitter.isNextLineEmpty(prev_end) }) {
                        _.emptyLine();
                    } else if (_.attribute_position_multiline) {
                        _.hardLine();
                    } else {
                        _.line();
                    }
                }
                _.jsxAttribute(attrs[i]);
            }
            unsafe { _.hooks.end_indent(_.hooks_ctx); }
        }
        if (is_self_closing) {
            _.line();
            _.token("/>");
        } else {
            if (!is_bracket_on_same_line) _.softLine();
            _.token(">");
        }
        unsafe { _.hooks.end_group(_.hooks_ctx); }
    }
}
