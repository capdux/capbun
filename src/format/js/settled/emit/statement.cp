// Source: bun-v1.5.0 src/format/js/settled/emit/statement.rs | Eco: standalone
//! Statement emission for the settled JS formatter.
import tree from "../tree.cp";
import expr_mod from "./expression.cp";
import comments_mod from "./comments.cp";

pub const Id = tree.Id; pub const NONE = tree.NONE; pub const K = tree.K;
pub const T = tree.TokenKind; pub const Flag = tree.Flag; pub const Node = tree.Node;
pub const OwnedList = tree.OwnedList; pub const Flavor = expr_mod.Flavor;
pub const FunctionOptions = expr_mod.FunctionOptions; pub const FlatState = expr_mod.FlatState;
pub const Comment = comments_mod.Comment; pub const LineMode = comments_mod.LineMode; pub const Span = comments_mod.Span;

pub enum Semicolons: u8 { Always, AsNeeded, fn isAsNeeded(): bool { return _ == .AsNeeded; } }
pub struct Hole { start: u32 = 0, end: u32 = 0, owner: Id = NONE }
pub struct FlatCtx { state: FlatState = .Off, has_group: bool = false, matches: bool = false, fn isOn(): bool { return _.state == .On; } }

pub const VoidFn = *const fn (*!?) void; pub const BoolFn = *const fn (*!?) bool;
pub const IdFn = *const fn (*!?, Id) void; pub const IdBoolFn = *const fn (*!?, Id) bool;
pub const NodeFn = *const fn (*!?, Id) Node; pub const KindFn = *const fn (*!?, Id) K;
pub const ListFn = *const fn (*!?, Id) []const Id; pub const ListOfFn = *const fn (*!?, Node) []const Id;
pub const SpanFn = *const fn (*!?, u32, u32) void; pub const StrFn = *const fn (*!?, []const u8) void;
pub const LineModeFn = *const fn (*!?, LineMode) void; pub const FnEmitFn = *const fn (*!?, Id, FunctionOptions) void;
pub const DecoratorsFn = *const fn (*!?, Id, bool) void; pub const U32BoolFn = *const fn (*!?, u32) bool;
pub const CommentsBetweenFn = *const fn (*!?, u32, u32) []const Comment;
pub const CommentsLeadingFn = *const fn (*!?, Node, Id) []const Comment;
pub const CommentsBoolFn = *const fn (*!?, []const Comment) bool;
pub const LeadingOfFn = *const fn (*!?, Id, []const Comment) void;

pub struct StmtCbArgs { id: Id = NONE, flag_a: bool = false, flag_b: bool = false, comments: []const Comment = undefined }
pub const StmtCb = *const fn (*StmtEmitter, StmtCbArgs) void;
pub const WrapFn = *const fn (*!?, *StmtEmitter, StmtCbArgs, StmtCb) void;
pub const ShortcutFn = *const fn (*!?, Id, *StmtEmitter, StmtCbArgs, StmtCb) void;
pub const SwitchBetweenCb = *const fn (*StmtEmitter, Id, Id, Span?) void;
pub const SwitchItemCb = *const fn (*StmtEmitter, Id) void;
pub const SwitchAfterCb = *const fn (*StmtEmitter, Id, bool) void;
pub const ItemsFn = *const fn (*!?, Id, u32, *StmtEmitter, SwitchBetweenCb, SwitchItemCb, SwitchAfterCb) void;

pub struct StmtHooks {
    ctx: *!? = null, is_safe_to_recurse_fn: BoolFn? = null, give_up_fn: VoidFn? = null,
    node_fn: NodeFn? = null, kind_fn: KindFn? = null, list_fn: ListFn? = null, list_of_fn: ListOfFn? = null,
    needs_parentheses_fn: IdBoolFn? = null, is_next_line_empty_fn: U32BoolFn? = null,
    comments_between_fn: CommentsBetweenFn? = null, comments_leading_fn: CommentsLeadingFn? = null,
    has_line_break_after_fn: CommentsBoolFn? = null, leading_comments_of_fn: LeadingOfFn? = null,
    source_fn: SpanFn? = null, token_fn: StrFn? = null, token_if_breaks_fn: StrFn? = null,
    keyword_fn: StrFn? = null, space_fn: VoidFn? = null, semicolon_fn: VoidFn? = null,
    hard_line_fn: VoidFn? = null, line_fn: VoidFn? = null, line_of_fn: LineModeFn? = null,
    expand_parent_fn: VoidFn? = null, write_placeholder_fn: VoidFn? = null,
    expr_fn: IdFn? = null, expr_without_shortcut_fn: IdFn? = null, function_fn: FnEmitFn? = null,
    class_fn: IdFn? = null, decorators_fn: DecoratorsFn? = null, pattern_fn: IdFn? = null,
    type_annotation_fn: IdFn? = null, assignment_like_fn: IdFn? = null,
    import_declaration_fn: IdFn? = null, export_named_fn: IdFn? = null, export_all_fn: IdFn? = null,
    export_default_fn: IdFn? = null, exported_declaration_fn: IdFn? = null,
    type_alias_fn: IdFn? = null, interface_fn: IdFn? = null, enum_fn: IdFn? = null, module_fn: IdFn? = null,
    group_fn: WrapFn? = null, indent_fn: WrapFn? = null, block_indent_fn: WrapFn? = null,
    soft_block_indent_fn: WrapFn? = null, soft_line_indent_or_space_fn: WrapFn? = null,
    shortcut_fn: ShortcutFn? = null, items_fn: ItemsFn? = null,
}

fn containsAnyByte(s: []const u8, a: u8, b: u8): bool { for (ch of s) { if (ch == a || ch == b) return true; } return false; }
fn containsByte(s: []const u8, target: u8): bool { for (ch of s) { if (ch == target) return true; } return false; }
fn trimAsciiStartLen(s: []const u8): usize {
    let i: usize = 0;
    while (i < s.len && (s[i] == ' ' || s[i] == '\t' || s[i] == '\n' || s[i] == '\r' || s[i] == 0x0c)) { i += 1; }
    return s.len - i;
}
fn trimAsciiEndLen(s: []const u8): usize {
    let end = s.len;
    while (end > 0 && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\n' || s[end - 1] == '\r' || s[end - 1] == 0x0c)) { end -= 1; }
    return end;
}

fn cbForInOf(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id);
    e.keyword("for"); e.keywordIf(n.has(Flag.ASYNC), "await"); e.token("(");
    e.forHead(n.a); e.space(); e.keyword(if (n.kind == .ForIn) "in" else "of");
    e.expr(n.b); e.token(")"); e.statementBody(n.c, false);
}
fn cbWhile(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id);
    e.keyword("while"); e.token("("); e.condition(n.a); e.token(")"); e.statementBody(n.b, false);
}
fn cbDoWhile(e: *StmtEmitter, args: StmtCbArgs) { const n = e.node(args.id); e.token("do"); e.statementBody(n.a, false); }
fn cbReturnComments(e: *StmtEmitter, args: StmtCbArgs) { e.leadingCommentsOf(args.id, args.comments); e.expr(args.id); }
fn cbExprOne(e: *StmtEmitter, args: StmtCbArgs) { e.expr(args.id); }
fn cbExprNoShortcut(e: *StmtEmitter, args: StmtCbArgs) { e.exprWithoutShortcut(args.id); }
fn cbInParensIfBreaks(e: *StmtEmitter, args: StmtCbArgs) {
    e.tokenIfBreaks("("); e.softBlockIndent(args, cbExprOne); e.tokenIfBreaks(")");
}
fn cbCondCommentsInner(e: *StmtEmitter, args: StmtCbArgs) { e.leadingCommentsOf(args.id, args.comments); e.exprWithoutShortcut(args.id); }
fn cbCondComments(e: *StmtEmitter, args: StmtCbArgs) { e.softBlockIndent(args, cbCondCommentsInner); }
fn cbGroupedCondSimple(e: *StmtEmitter, args: StmtCbArgs) { e.softBlockIndent(args, cbExprOne); }
fn cbGroupedCondNoSc(e: *StmtEmitter, args: StmtCbArgs) { e.softBlockIndent(args, cbExprNoShortcut); }
fn cbGroupedCondWrap(e: *StmtEmitter, args: StmtCbArgs) { e.group(args, cbGroupedCondNoSc); }
fn cbStatementOne(e: *StmtEmitter, args: StmtCbArgs) { e.statement(args.id); }
fn cbStatementShortcut(e: *StmtEmitter, args: StmtCbArgs) { e.shortcut(args.id, args, cbStatementOne); }
fn cbIfHead(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id);
    e.token("if ("); e.condition(n.a); e.token(")"); e.statementBody(n.b, false);
}
fn cbElseBody(e: *StmtEmitter, args: StmtCbArgs) { e.statementBody(args.id, e.kind(args.id) == .If); }
fn cbVarDeclOne(e: *StmtEmitter, args: StmtCbArgs) { e.variableDeclaration(args.id); }
fn cbForPartsInner(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id);
    e.forHead(n.a); e.token(";"); e.line(); e.forHead(n.b); e.token(";");
    if (n.c != NONE) { e.line(); e.expr(n.c); }
}
fn cbForPartsGroup(e: *StmtEmitter, args: StmtCbArgs) { e.softBlockIndent(args, cbForPartsInner); }
fn cbForStmt(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id);
    e.keyword("for");
    if (n.a == NONE && n.b == NONE && n.c == NONE) { e.token("(;;)"); }
    else { e.token("("); e.group(args, cbForPartsGroup); e.token(")"); }
    e.statementBody(n.d, false);
}
fn cbHoleOne(e: *StmtEmitter, args: StmtCbArgs) { e.hole(args.id); }
fn cbSwitchBetween(e: *StmtEmitter, previous: Id, next: Id, first_comment: Span?) {
    * = next; * = first_comment;
    if (e.isNextLineEmpty(e.node(previous).end)) { e.lineOf(.Empty); } else { e.hardLine(); }
}
fn cbSwitchItem(e: *StmtEmitter, id: Id) { e.switchCase(id); }
fn cbSwitchAfter(e: *StmtEmitter, id: Id, is_last: bool) { * = e; * = id; * = is_last; }
fn cbSwitchBody(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id);
    if (f := e.hooks.items_fn) f(e.hooks.ctx, args.id, e.node(n.a).end, e, cbSwitchBetween, cbSwitchItem, cbSwitchAfter);
}
fn cbCaseStatements(e: *StmtEmitter, args: StmtCbArgs) { e.hardLine(); if (e.flat.matches) e.hole(args.id); }
fn cbAssignLike(e: *StmtEmitter, args: StmtCbArgs) { e.assignmentLike(args.id); }
fn cbVarDeclarators(e: *StmtEmitter, args: StmtCbArgs) {
    const declarators = e.listOf(e.node(args.id));
    let i: usize = 0;
    while (i < declarators.len) : (i += 1) {
        const decl = declarators[i];
        if (i > 0) { e.token(","); if (args.flag_a) { e.hardLine(); } else { e.line(); } }
        e.shortcut(decl, StmtCbArgs{ id: decl }, cbAssignLike);
    }
}
fn cbVarGroup(e: *StmtEmitter, args: StmtCbArgs) {
    const n = e.node(args.id); const parent = e.node(n.parent);
    const is_in_loop = parent.kind == .For || parent.kind == .ForIn || parent.kind == .ForOf;
    const is_in_head = is_in_loop && parent.a == args.id;
    const kw = switch (n.op) { .Const => "const ", .Let => "let ", .Using => "using ", .Await => "await using ", else => "var " };
    e.token(kw);
    const declarators = e.listOf(n);
    if (declarators.len == 1) { e.assignmentLike(declarators[0]); } else { e.indent(args, cbVarDeclarators); }
    if (!is_in_head && parent.kind != .Export) e.semicolon();
}

pub struct StmtEmitter {
    src: []const u8 = "", quote: u8 = '"', flavor: Flavor = .Prettier,
    semicolons: Semicolons = .Always, flat: FlatCtx = FlatCtx{},
    holes: OwnedList<Hole>, hooks: StmtHooks = StmtHooks{},

    static fn init(src: []const u8, quote: u8, flavor: Flavor, semicolons: Semicolons, hooks: StmtHooks): StmtEmitter {
        return StmtEmitter{
            src: src, quote: quote, flavor: flavor, semicolons: semicolons,
            flat: FlatCtx{}, holes: OwnedList<Hole>.init(), hooks: hooks,
        };
    }

    ~init() { _.holes.~init(); }

    fn node(id: Id): Node { if (f := _.hooks.node_fn) return f(_.hooks.ctx, id); return tree.NODE_NONE; }
    fn kind(id: Id): K { if (f := _.hooks.kind_fn) return f(_.hooks.ctx, id); return .None; }
    fn list(id: Id): []const Id {
        if (f := _.hooks.list_fn) return f(_.hooks.ctx, id);
        let empty: [0]Id = undefined; return empty[0..0];
    }
    fn listOf(target: Node): []const Id {
        if (f := _.hooks.list_of_fn) return f(_.hooks.ctx, target);
        let empty: [0]Id = undefined; return empty[0..0];
    }
    fn slice(start: u32, end: u32): []const u8 {
        const s = start as usize; const e = end as usize;
        return if (s > e || e > _.src.len) "" else _.src[s..e];
    }
    fn textOf(id: Id): []const u8 { const n = _.node(id); return _.slice(n.start, n.end); }
    fn needsParentheses(id: Id): bool { if (f := _.hooks.needs_parentheses_fn) return f(_.hooks.ctx, id); return false; }
    fn isNextLineEmpty(offset: u32): bool { if (f := _.hooks.is_next_line_empty_fn) return f(_.hooks.ctx, offset); return false; }
    fn commentsBetween(from_pos: u32, to_pos: u32): []const Comment {
        if (f := _.hooks.comments_between_fn) return f(_.hooks.ctx, from_pos, to_pos);
        let empty: [0]Comment = undefined; return empty[0..0];
    }
    fn commentsLeading(parent: Node, id: Id): []const Comment {
        if (f := _.hooks.comments_leading_fn) return f(_.hooks.ctx, parent, id);
        let empty: [0]Comment = undefined; return empty[0..0];
    }
    fn hasLineBreakAfter(cs: []const Comment): bool { if (f := _.hooks.has_line_break_after_fn) return f(_.hooks.ctx, cs); return false; }

    fn giveUp(*_) { if (f := _.hooks.give_up_fn) f(_.hooks.ctx); }
    fn source(*_, start: u32, end: u32) { if (f := _.hooks.source_fn) f(_.hooks.ctx, start, end); }
    fn sourceOf(*_, id: Id) { const n = _.node(id); _.source(n.start, n.end); }
    fn token(*_, s: []const u8) { if (f := _.hooks.token_fn) f(_.hooks.ctx, s); }
    fn tokenIfBreaks(*_, s: []const u8) { if (f := _.hooks.token_if_breaks_fn) f(_.hooks.ctx, s); }
    fn keyword(*_, s: []const u8) { if (f := _.hooks.keyword_fn) f(_.hooks.ctx, s); }
    fn keywordIf(*_, cond: bool, s: []const u8) { if (cond) _.keyword(s); }
    fn space(*_) { if (f := _.hooks.space_fn) f(_.hooks.ctx); }
    fn semicolon(*_) { if (f := _.hooks.semicolon_fn) f(_.hooks.ctx); }
    fn hardLine(*_) { if (f := _.hooks.hard_line_fn) f(_.hooks.ctx); }
    fn line(*_) { if (f := _.hooks.line_fn) f(_.hooks.ctx); }
    fn lineOf(*_, mode: LineMode) { if (f := _.hooks.line_of_fn) f(_.hooks.ctx, mode); }
    fn expandParent(*_) { if (f := _.hooks.expand_parent_fn) f(_.hooks.ctx); }
    fn leadingCommentsOf(*_, id: Id, cs: []const Comment) { if (f := _.hooks.leading_comments_of_fn) f(_.hooks.ctx, id, cs); }
    fn expr(*_, id: Id) { if (f := _.hooks.expr_fn) f(_.hooks.ctx, id); }
    fn exprWithoutShortcut(*_, id: Id) { if (f := _.hooks.expr_without_shortcut_fn) f(_.hooks.ctx, id); }
    fn assignmentLike(*_, id: Id) { if (f := _.hooks.assignment_like_fn) f(_.hooks.ctx, id); }

    fn group(*_, args: StmtCbArgs, cb: StmtCb) { if (f := _.hooks.group_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); } }
    fn groupIf(*_, cond: bool, args: StmtCbArgs, cb: StmtCb) { if (cond) { _.group(args, cb); } else { cb(_, args); } }
    fn indent(*_, args: StmtCbArgs, cb: StmtCb) { if (f := _.hooks.indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); } }
    fn blockIndent(*_, args: StmtCbArgs, cb: StmtCb) { if (f := _.hooks.block_indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); } }
    fn softBlockIndent(*_, args: StmtCbArgs, cb: StmtCb) {
        if (f := _.hooks.soft_block_indent_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }
    fn softLineIndentOrSpace(*_, args: StmtCbArgs, cb: StmtCb) {
        if (f := _.hooks.soft_line_indent_or_space_fn) { f(_.hooks.ctx, _, args, cb); } else { cb(_, args); }
    }
    fn shortcut(*_, id: Id, args: StmtCbArgs, cb: StmtCb) {
        if (f := _.hooks.shortcut_fn) { f(_.hooks.ctx, id, _, args, cb); } else { cb(_, args); }
    }

    fn statement(*_, id: Id) {
        if (f := _.hooks.is_safe_to_recurse_fn) { if (!f(_.hooks.ctx)) { _.giveUp(); return; } }
        const n = _.node(id);
        switch (n.kind) {
            .ExprStmt => _.expressionStatement(id),
            .Var => _.variableDeclaration(id),
            .Return => _.returnOrThrow("return", n.a),
            .If => _.ifStatement(id),
            .Fn => { if (f := _.hooks.function_fn) f(_.hooks.ctx, id, .None); },
            .Class => { if (f := _.hooks.class_fn) f(_.hooks.ctx, id); },
            .Throw => _.returnOrThrow("throw", n.a),
            .Block => _.block(id),
            .Directive => _.directive(n.a),
            .Empty => _.token(";"),
            .Break, .Continue, .Debugger => {
                _.token(switch (n.kind) { .Break => "break", .Continue => "continue", else => "debugger" });
                if (n.a != NONE) { _.space(); _.sourceOf(n.a); }
                _.semicolon();
            },
            .Labeled => { _.sourceOf(n.a); _.keyword(":"); _.statement(n.b); },
            .Decorated => {
                _.expandParent();
                if (f := _.hooks.decorators_fn) f(_.hooks.ctx, n.a, false);
                if (_.kind(n.b) != .Class) _.hardLine();
                _.statement(n.b);
            },
            .For => _.forStatement(id),
            .ForIn, .ForOf => _.group(StmtCbArgs{ id: id }, cbForInOf),
            .While => _.group(StmtCbArgs{ id: id }, cbWhile),
            .DoWhile => {
                _.group(StmtCbArgs{ id: id }, cbDoWhile);
                if (_.kind(n.a) == .Block) { _.space(); } else { _.hardLine(); }
                _.keyword("while"); _.token("("); _.condition(n.b); _.token(")"); _.semicolon();
            },
            .Switch => _.switchStatement(id),
            .Try => _.tryStatement(id),
            .Import => { if (f := _.hooks.import_declaration_fn) f(_.hooks.ctx, id); },
            .ExportNamed => { if (f := _.hooks.export_named_fn) f(_.hooks.ctx, id); },
            .ExportAll => { if (f := _.hooks.export_all_fn) f(_.hooks.ctx, id); },
            .ExportDefault => { if (f := _.hooks.export_default_fn) f(_.hooks.ctx, id); },
            .Export => { if (f := _.hooks.exported_declaration_fn) f(_.hooks.ctx, id); },
            .TypeAlias => { if (f := _.hooks.type_alias_fn) f(_.hooks.ctx, id); },
            .Interface => { if (f := _.hooks.interface_fn) f(_.hooks.ctx, id); },
            .Enum => { if (f := _.hooks.enum_fn) f(_.hooks.ctx, id); },
            .Module => { if (f := _.hooks.module_fn) f(_.hooks.ctx, id); },
            else => _.giveUp(),
        }
    }

    fn directive(*_, str_id: Id) {
        const txt = _.textOf(str_id);
        const content = if (txt.len >= 2) txt[1..txt.len - 1] else "";
        if ((txt.len == 0 || txt[0] != _.quote) && !containsAnyByte(content, '"', '\'')) { _.giveUp(); return; }
        _.sourceOf(str_id); _.semicolon();
    }

    fn expressionStatement(*_, id: Id) {
        const n = _.node(id);
        if (_.semicolons.isAsNeeded()) {
            let needs_semi = _.kind(n.a) == .Arrow;
            const start_idx = n.start as usize;
            if (!needs_semi && start_idx < _.src.len) {
                const ch = _.src[start_idx];
                needs_semi = ch == '(' || ch == '[' || ch == '`' || ch == '+' || ch == '-' || ch == '/' || ch == '<';
            }
            if (needs_semi || _.hasParenthesesOnLeftEdge(n.a)) { _.giveUp(); return; }
        }
        _.expr(n.a); _.semicolon();
    }

    fn hasParenthesesOnLeftEdge(start_id: Id): bool {
        let id = start_id;
        while (id != NONE) {
            if (_.needsParentheses(id)) return true;
            const n = _.node(id);
            switch (n.kind) {
                .Seq => { const items = _.listOf(n); id = if (items.len > 0) items[0] else NONE; },
                .Fn, .Class => id = NONE,
                else => id = n.a,
            }
        }
        return false;
    }

    fn returnOrThrow(*_, kw: []const u8, argument: Id) {
        _.token(kw);
        if (argument != NONE) {
            _.space();
            const cs = _.commentsLeading(_.node(_.node(argument).parent), argument);
            const ak = _.kind(argument);
            if (ak == .Jsx) { _.expr(argument); }
            else if ((ak == .Seq || ak == .Assign) && cs.len > 0) { _.giveUp(); }
            else if (_.hasLineBreakAfter(cs)) {
                _.token("(");
                _.blockIndent(StmtCbArgs{ id: argument, comments: cs }, cbReturnComments);
                _.token(")");
            } else if (ak == .Binary || ak == .Logical) { _.inParenthesesIfBreaks(argument); }
            else { _.expr(argument); }
        }
        _.semicolon();
    }

    fn inParenthesesIfBreaks(*_, argument: Id) { _.group(StmtCbArgs{ id: argument }, cbInParensIfBreaks); }

    fn operandOfNot(id: Id): Id? {
        const n = _.node(id);
        return if (n.kind == .Unary && n.op == .Bang) n.a else null;
    }

    fn condition(*_, test_id: Id) {
        const cs = _.commentsLeading(_.node(_.node(test_id).parent), test_id);
        if (cs.len > 0 && _.kind(test_id) != .Jsx) {
            _.group(StmtCbArgs{ id: test_id, comments: cs }, cbCondComments);
            return;
        }
        let is_negated_logical = false;
        if (inner := _.operandOfNot(test_id)) {
            const target = _.operandOfNot(inner) ?? inner;
            is_negated_logical = _.kind(target) == .Logical;
        }
        if (is_negated_logical && _.flavor == .Prettier) { _.expr(test_id); }
        else { _.groupedCondition(test_id); }
    }

    fn groupedCondition(*_, test_id: Id) {
        const tk = _.kind(test_id);
        if (_.node(test_id).has(Flag.PARENS) || tk == .Ident || tk == .Assign) {
            _.group(StmtCbArgs{ id: test_id }, cbGroupedCondSimple);
            return;
        }
        _.flat.has_group = true;
        _.shortcut(test_id, StmtCbArgs{ id: test_id }, cbGroupedCondWrap);
    }

    fn statementBody(*_, body: Id, force_space: bool) {
        const bk = _.kind(body);
        if (bk == .Empty) { _.token(";"); }
        else if (bk == .Block) { _.space(); _.block(body); }
        else if (force_space) { _.space(); _.statement(body); }
        else { _.softLineIndentOrSpace(StmtCbArgs{ id: body }, cbStatementShortcut); }
    }

    fn ifStatement(*_, id: Id) {
        const n = _.node(id);
        _.group(StmtCbArgs{ id: id }, cbIfHead);
        if (n.c == NONE) return;
        if (_.kind(n.b) == .Block) { _.space(); } else { _.hardLine(); }
        _.token("else");
        _.group(StmtCbArgs{ id: n.c }, cbElseBody);
    }

    fn forHead(*_, id: Id) {
        switch (_.kind(id)) {
            .None => {},
            .Var => _.shortcut(id, StmtCbArgs{ id: id }, cbVarDeclOne),
            else => _.expr(id),
        }
    }

    fn forStatement(*_, id: Id) { _.group(StmtCbArgs{ id: id }, cbForStmt); }

    /// `owner` has braces around a list of statements, or it's a `case` that has statements.
    fn holeOf(owner: Id): Hole {
        const n = _.node(owner);
        if (n.kind == .Case) {
            const head_end = if (n.a == NONE) n.start else _.node(n.a).end;
            const items = _.list(owner);
            const first = if (items.len > 0) _.node(items[0]).start else n.end;
            const cs = _.commentsBetween(head_end, first);
            const start = if (cs.len > 0) cs[0].start else first;
            return Hole{ start: start, end: n.end, owner: owner };
        }
        const content = _.slice(n.start + 1, n.end - 1);
        const start = n.end - 1 - (trimAsciiStartLen(content) as u32);
        const end = n.start + 1 + (trimAsciiEndLen(content) as u32);
        return Hole{ start: start, end: end, owner: owner };
    }

    fn hole(*_, owner: Id) {
        const h = _.holeOf(owner);
        _.holes.push(h);
        if (_.flat.isOn()) { _.source(h.start, h.end); }
        else if (f := _.hooks.write_placeholder_fn) { f(_.hooks.ctx); }
    }

    /// Writes what's between the braces of `id`. Returns false if that's nothing.
    fn blockContent(*_, id: Id): bool {
        const n = _.node(id);
        if (n.len == 0 && !n.has(Flag.COMMENT)) return false;
        _.blockIndent(StmtCbArgs{ id: id }, cbHoleOne);
        return true;
    }

    fn block(*_, id: Id) {
        _.token("{");
        if (!_.blockContent(id)) {
            const parent = _.node(_.node(id).parent);
            if (parent.kind == .None) { _.giveUp(); return; }
            const collapses = switch (parent.kind) {
                .For, .While, .DoWhile => true,
                .Catch => _.node(parent.parent).c == NONE,
                .Body => _.flavor == .Oxfmt,
                else => false,
            };
            if (!collapses) _.hardLine();
        }
        _.token("}");
    }

    fn switchStatement(*_, id: Id) {
        const n = _.node(id);
        _.keyword("switch"); _.token("("); _.groupedCondition(n.a); _.token(")"); _.space(); _.token("{");
        if (n.len == 0) { _.giveUp(); return; }
        _.blockIndent(StmtCbArgs{ id: id }, cbSwitchBody);
        _.token("}");
    }

    fn switchCase(*_, id: Id) {
        const n = _.node(id);
        if (n.a == NONE) { _.token("default:"); }
        else { _.keyword("case"); _.expr(n.a); _.token(":"); }
        const items = _.list(id);
        const items_len = items.len;
        const first_item: Id = if (items_len > 0) items[0] else NONE;
        if (items_len == 0) return;
        if (items_len == 1 && _.kind(first_item) == .Block) {
            if (_.node(first_item).has(Flag.UNSURE)) { _.giveUp(); return; }
            _.space(); _.block(first_item); return;
        }
        _.indent(StmtCbArgs{ id: id }, cbCaseStatements);
    }

    fn tryStatement(*_, id: Id) {
        const n = _.node(id);
        _.keyword("try"); _.block(n.a);
        if (n.b != NONE) {
            const handler = _.node(n.b);
            _.space(); _.keyword("catch");
            if (handler.a != NONE) {
                _.token("(");
                const param = _.node(handler.a);
                if (f := _.hooks.pattern_fn) f(_.hooks.ctx, param.a);
                if (f := _.hooks.type_annotation_fn) f(_.hooks.ctx, param.b);
                _.token(")"); _.space();
            }
            _.block(handler.b);
        }
        if (n.c != NONE) { _.space(); _.keyword("finally"); _.block(n.c); }
    }

    fn variableDeclaration(*_, id: Id) {
        const n = _.node(id); const parent = _.node(n.parent);
        const is_in_loop = parent.kind == .For || parent.kind == .ForIn || parent.kind == .ForOf;
        const is_in_head = is_in_loop && parent.a == id;
        const is_parent_for_loop = is_in_head || (is_in_loop && _.flavor == .Oxfmt);
        _.keywordIf(n.has(Flag.DECLARE), "declare");
        const declarators = _.listOf(n);
        let has_any_value = false;
        for (it of declarators) { if (_.node(it).c != NONE) { has_any_value = true; break; } }
        const is_simple = declarators.len == 1 && has_any_value && !n.has(Flag.COMMENT);
        const first_start = if (declarators.len > 0) _.node(declarators[0]).start else n.start;
        if (declarators.len > 1 && containsByte(_.slice(n.start, first_start), '/')) { _.giveUp(); return; }
        _.groupIf(!is_simple, StmtCbArgs{ id: id, flag_a: !is_parent_for_loop && has_any_value }, cbVarGroup);
    }
}
