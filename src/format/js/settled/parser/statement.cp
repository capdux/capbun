// Source: bun-v1.5.0 src/format/js/settled/parser/statement.rs | Eco: standalone

import tree_mod from "../tree.cp";

const Id = tree_mod.Id;
const K = tree_mod.K;
const NONE = tree_mod.NONE;
const Node = tree_mod.Node;
const Tree = tree_mod.Tree;
const Flag = tree_mod.Flag;
const T = tree_mod.TokenKind;
const OwnedList = tree_mod.OwnedList;

pub const CTX_MODULE_ITEM: u32 = 1 << 0;
pub const CTX_CASE_ITEM: u32 = 1 << 1;
pub const CTX_AMBIENT: u32 = 1 << 2;
pub const CTX_AWAIT: u32 = 1 << 3;
pub const CTX_RETURN: u32 = 1 << 4;
pub const CTX_BREAK: u32 = 1 << 5;
pub const CTX_CONTINUE: u32 = 1 << 6;
pub const CTX_NO_IN: u32 = 1 << 7;
pub const CTX_FOR_INIT: u32 = 1 << 8;
pub const CTX_BEFORE_COLON: u32 = 1 << 9;

pub enum SpecifiersOf: u8 { Export, Import }
pub enum SkippedState: u8 { Never, JustBefore, FurtherBack }
pub enum ParseLanguage: u8 { Js, Cjs, Ts, Tsx, Mts, Cts, Dts }

pub fn languageAllowsModuleSyntax(lang: ParseLanguage): bool {
    return lang != .Cjs && lang != .Cts;
}

pub fn languageIsTypeScript(lang: ParseLanguage): bool {
    return lang == .Ts || lang == .Tsx || lang == .Mts || lang == .Cts || lang == .Dts;
}

pub struct PeekResult {
    tok: T,
    has_newline: bool,
}

pub struct LabelEntry {
    start: u32,
    end: u32,
    is_loop: bool,
}

pub struct ExportSpan {
    start: u32,
    end: u32,
}

pub struct StmtParserHooks {
    start: *const fn (*!) u32,
    token: *const fn (*!) T,
    peek: *const fn (*!) PeekResult,
    newline_before: *const fn (*!) bool,
    next: *const fn (*!) void,
    pass_keyword: *const fn (*!) void,
    pass_open_brace: *const fn (*!) void,
    eat: *const fn (*!, T) bool,
    eat_infix: *const fn (*!, T) bool,
    eat_separator: *const fn (*!, T) bool,
    eat_suffix: *const fn (*!, T) bool,
    expect: *const fn (*!, T) bool,
    semicolon: *const fn (*!) bool,
    enter: *const fn (*!) bool,
    leave: *const fn (*!) void,
    list_base: *const fn (*!) usize,
    push: *const fn (*!, Id) void,
    add: *const fn (*!, K, T, u32, u32, [4]Id) Id,
    add_list: *const fn (*!, K, u32, u32, usize) Id?,
    take_list: *const fn (*!, Id, usize) Id?,
    flag: *const fn (*!, Id, u32) void,
    leaf: *const fn (*!, K) Id,
    expression: *const fn (*!) Id?,
    expression_in_brackets: *const fn (*!) Id?,
    assignment: *const fn (*!) Id?,
    binding_pattern: *const fn (*!) Id?,
    binding_name: *const fn (*!) Id?,
    word: *const fn (*!) Id?,
    string: *const fn (*!) Id?,
    to_target: *const fn (*!, Id) bool,
    function: *const fn (*!, u32, u32) Id?,
    class: *const fn (*!, u32, u32) Id?,
    decorators: *const fn (*!) Id?,
    optional_type_annotation: *const fn (*!) Id?,
    optional_type_parameters: *const fn (*!, u32) Id?,
    type_name: *const fn (*!) Id?,
    ty: *const fn (*!) Id?,
    heritage: *const fn (*!) bool,
    type_members: *const fn (*!, K) Id?,
    is_too_high: *const fn (*!) bool,
    skip_to: *const fn (*!, u32) void,
    forget_past: *const fn (*!) void,
    snapshot_pos: *const fn (*!) u32,
    rewind_pos: *const fn (*!, u32) void,
}

pub struct StmtParser {
    ctx_ptr: *!,
    hooks: *const StmtParserHooks!,
    tree: *Tree!,
    src: []const u8,
    language: ParseLanguage = .Tsx,
    ctx: u32 = 0,
    depth: u32 = 0,
    budget: u32 = 32,
    links: u32 = 0,
    shorthand_defaults: u32 = 0,
    first_label: usize = 0,
    may_be_too_high: bool = false,
    is_unsure: bool = false,
    has_module_syntax: bool = false,
    has_default_export: bool = false,
    has_skipped_export: bool = false,
    semicolons_as_needed: bool = false,
    skipped: SkippedState = .Never,
    labels: OwnedList<LabelEntry> = OwnedList<LabelEntry>.init(),
    exports: OwnedList<ExportSpan> = OwnedList<ExportSpan>.init(),

    fn start(): u32 { return unsafe { _.hooks.start(_.ctx_ptr) }; }
    fn token(): T { return unsafe { _.hooks.token(_.ctx_ptr) }; }
    fn peek(): PeekResult { return unsafe { _.hooks.peek(_.ctx_ptr) }; }
    fn newlineBefore(): bool { return unsafe { _.hooks.newline_before(_.ctx_ptr) }; }
    fn next(*_) { unsafe { _.hooks.next(_.ctx_ptr); } }
    fn passKeyword(*_) { unsafe { _.hooks.pass_keyword(_.ctx_ptr); } }
    fn eat(*_, tok: T): bool { return unsafe { _.hooks.eat(_.ctx_ptr, tok) }; }
    fn eatInfix(*_, tok: T): bool { return unsafe { _.hooks.eat_infix(_.ctx_ptr, tok) }; }
    fn eatSeparator(*_, tok: T): bool { return unsafe { _.hooks.eat_separator(_.ctx_ptr, tok) }; }
    fn eatSuffix(*_, tok: T): bool { return unsafe { _.hooks.eat_suffix(_.ctx_ptr, tok) }; }
    fn expect(*_, tok: T): bool { return unsafe { _.hooks.expect(_.ctx_ptr, tok) }; }
    fn semicolon(*_): bool { return unsafe { _.hooks.semicolon(_.ctx_ptr) }; }
    fn listBase(): usize { return unsafe { _.hooks.list_base(_.ctx_ptr) }; }
    fn push(*_, id: Id) { unsafe { _.hooks.push(_.ctx_ptr, id); } }
    fn has(bit: u32): bool { return (_.ctx & bit) != 0; }
    fn node(id: Id): Node { return unsafe { _.tree.node(id) }; }
    fn kind(id: Id): K { return unsafe { _.tree.kind(id) }; }

    fn sliceSpan(s: u32, e: u32): []const u8 {
        const si: usize = @intCast(s);
        const ei: usize = @intCast(e);
        if (si > _.src.len || ei > _.src.len || si > ei) return [];
        return _.src[si..ei];
    }

    fn text(id: Id): []const u8 {
        const n = _.node(id);
        return _.sliceSpan(n.start, n.end);
    }

    fn add(*_, k: K, op: T, flags: u32, start_pos: u32, children: [4]Id): Id {
        return unsafe { _.hooks.add(_.ctx_ptr, k, op, flags, start_pos, children) };
    }

    fn add1(*_, k: K, start_pos: u32, a: Id): Id {
        return _.add(k, .Unknown, 0, start_pos, [a, NONE, NONE, NONE]);
    }

    fn add2(*_, k: K, start_pos: u32, a: Id, b: Id): Id {
        return _.add(k, .Unknown, 0, start_pos, [a, b, NONE, NONE]);
    }

    fn flag(*_, id: Id, f: u32) { unsafe { _.hooks.flag(_.ctx_ptr, id, f); } }
    fn leaf(*_, k: K): Id { return unsafe { _.hooks.leaf(_.ctx_ptr, k) }; }
    fn addList(*_, k: K, flags: u32, start_pos: u32, base: usize): Id? {
        return unsafe { _.hooks.add_list(_.ctx_ptr, k, flags, start_pos, base) };
    }
    fn takeList(*_, id: Id, base: usize): Id? {
        return unsafe { _.hooks.take_list(_.ctx_ptr, id, base) };
    }

    fn nextOnLine(*_): bool {
        _.passKeyword();
        return !_.newlineBefore();
    }

    fn requireTypeScript(): bool { return languageIsTypeScript(_.language); }

    /// Replaces the tree with that of the next top-level statement.
    fn topLevelStatement(*_, allows_directive: bool): Id? {
        unsafe { _.tree.clear(); }
        unsafe { _.hooks.forget_past(_.ctx_ptr); }
        _.ctx = CTX_MODULE_ITEM;
        if (languageAllowsModuleSyntax(_.language)) _.ctx |= CTX_AWAIT;
        if (_.language == .Dts) _.ctx = CTX_MODULE_ITEM | CTX_AMBIENT;
        _.links = 0;
        _.may_be_too_high = false;
        const id = _.listItem(allows_directive) ?? return null;
        if (_.may_be_too_high && unsafe { _.hooks.is_too_high(_.ctx_ptr) }) return null;
        return id;
    }

    fn movePastSkipped(*_): bool {
        const is_after = _.skipped == .JustBefore;
        if (is_after) _.skipped = .FurtherBack;
        return is_after;
    }

    fn listItem(*_, allows_directive: bool): Id? {
        const outer_unsure = _.is_unsure;
        const outer_defaults = _.shorthand_defaults;
        _.is_unsure = _.movePastSkipped();
        _.shorthand_defaults = 0;

        const before_pos = unsafe { _.hooks.snapshot_pos(_.ctx_ptr) };
        let id: Id = NONE;
        if (parsed := _.statement(true)) {
            if (_.shorthand_defaults == 0) {
                id = parsed;
            } else {
                id = _.skipStatement(before_pos) ?? return null;
            }
        } else {
            id = _.skipStatement(before_pos) ?? return null;
        }

        const n = _.node(id);
        if (n.kind == .ExprStmt && _.kind(n.a) == .Str) {
            _.flag(id, Flag.ODD);
            if (allows_directive && !_.node(n.a).has(Flag.PARENS)) {
                unsafe { _.tree.nodes.sliceMut()[id].kind = .Directive; }
            } else {
                _.is_unsure = true;
            }
        }
        const t = _.text(id);
        if (allows_directive && t.len > 0 && (t[0] == '"' || t[0] == '\'') && _.kind(id) != .Directive) {
            _.is_unsure = true;
        }
        if (_.is_unsure) _.flag(id, Flag.UNSURE);
        _.is_unsure = outer_unsure;
        _.shorthand_defaults = outer_defaults;
        return id;
    }

    /// Indentation-based recovery when a top-level statement cannot be settled-parsed.
    fn skipStatement(*_, before_pos: u32): Id? {
        unsafe { _.hooks.rewind_pos(_.ctx_ptr, before_pos); }
        if (_.budget == 0) return null;
        const start_pos = _.start();
        const start_usz: usize = @intCast(start_pos);
        if (start_usz > _.src.len) return null;
        const text_before = _.src[0..start_usz];
        let line_start: usize = 0;
        if (nl := std.mem.lastIndexOfScalar(u8, text_before, '\n')) { line_start = nl + 1; }
        const indentation = text_before[line_start..];
        for (b of indentation) { if (b != ' ' && b != '\t') return null; }

        let at = start_usz;
        while (true) {
            const nl_rel = std.mem.indexOfScalarPos(u8, _.src, at, '\n') ?? return null;
            at = nl_rel + 1;
            const rest = _.src[at..];
            if (std.mem.startsWith(u8, rest, indentation)) {
                const after_ind = rest[indentation.len..];
                if (after_ind.len == 0 || std.ascii.isAlphabetic(after_ind[0])) break;
            } else if (rest.len == 0 || rest[0] != '\n') {
                break;
            }
        }
        const raw_text = _.src[start_usz..at];
        const trimmed = std.mem.trimRight(u8, raw_text, " \t\r\n");
        if (_.depth == 0 && std.mem.indexOf(u8, trimmed, "export") != null) {
            if (!languageIsTypeScript(_.language) || std.mem.indexOf(u8, trimmed, "default") != null) {
                _.has_skipped_export = true;
            }
        }
        unsafe { _.hooks.skip_to(_.ctx_ptr, start_pos + @as(u32, @intCast(trimmed.len))); }
        _.skipped = .JustBefore;
        _.is_unsure = true;
        const id = _.add1(.Empty, start_pos, NONE);
        _.flag(id, Flag.COMMENT);
        return id;
    }

    fn statements(*_, init_allows_directive: bool): bool {
        let allows_dir = init_allows_directive;
        while (true) {
            const tok = _.token();
            if (tok == .CloseBrace || tok == .Case || tok == .Default || tok == .Eof) break;
            const id = _.listItem(allows_dir) ?? return false;
            allows_dir = allows_dir && _.kind(id) == .Directive;
            _.push(id);
        }
        return true;
    }

    fn block(*_, blk_kind: K): Id? {
        const start_pos = _.start();
        const base = _.listBase();
        if (!_.expect(.OpenBrace)) return null;
        if (!_.statements(blk_kind == .Body)) return null;
        if (!_.eatSuffix(.CloseBrace)) return null;
        _.is_unsure = _.is_unsure || _.movePastSkipped();
        return _.addList(blk_kind, 0, start_pos, base);
    }

    fn blockWithoutLabels(*_, blk_kind: K): Id? {
        const outer = _.first_label;
        _.first_label = _.labels.len();
        const blk = _.block(blk_kind);
        _.first_label = outer;
        return blk;
    }

    fn findLabel(name_id: Id): bool? {
        const name_bytes = _.text(name_id);
        let i = _.first_label;
        while (i < _.labels.len()) : (i += 1) {
            const entry = _.labels.slice()[i];
            if (std.mem.eql(u8, _.sliceSpan(entry.start, entry.end), name_bytes)) {
                return entry.is_loop;
            }
        }
        return null;
    }

    fn statement(*_, is_in_list: bool): Id? {
        if (!unsafe { _.hooks.enter(_.ctx_ptr) }) return null;
        const outer = _.ctx;
        _.ctx &= ~(CTX_MODULE_ITEM | CTX_CASE_ITEM);
        const res = _.statementInner(is_in_list, outer);
        _.ctx = outer;
        unsafe { _.hooks.leave(_.ctx_ptr); }
        return res;
    }

    fn isBeforeWordOrString(): bool {
        const p = _.peek();
        return p.tok == .Ident || p.tok == .Str || p.tok == .OpenBrace;
    }

    fn keywordAndCondition(*_): Id? {
        _.passKeyword();
        if (!_.expect(.OpenParen)) return null;
        const test_expr = unsafe { _.hooks.expression_in_brackets(_.ctx_ptr) } ?? return null;
        if (!_.eatSeparator(.CloseParen)) return null;
        return test_expr;
    }

    fn loopBody(*_): Id? {
        const saved = _.ctx;
        _.ctx |= CTX_BREAK | CTX_CONTINUE;
        const body = _.statement(false);
        _.ctx = saved;
        return body;
    }

    fn ambientStatement(*_, start_pos: u32, is_module_item: bool): Id? {
        if (!is_module_item) return null;
        const is_top = _.depth == 1;
        return switch (_.token()) {
            .Export => _.parseExport(start_pos),
            .Import => _.parseImport(start_pos),
            .Interface, .Type => _.declaration(start_pos, 0),
            .Declare => if (is_top) _.declaration(start_pos, 0) else null,
            else => if (is_top) null else _.declaration(start_pos, 0),
        };
    }

    fn statementInner(*_, is_in_list: bool, outer: u32): Id? {
        const start_pos = _.start();
        const tok = _.token();
        const is_module_item = (outer & CTX_MODULE_ITEM) != 0;
        const allows_using = is_in_list
            && (outer & CTX_CASE_ITEM) == 0
            && (!is_module_item || (_.depth == 1 && _.has_module_syntax));

        if (_.has(CTX_AMBIENT)) return _.ambientStatement(start_pos, is_module_item);

        switch (tok) {
            .Const, .Let, .Var, .Function, .Class, .Enum => {
                if (!is_in_list && tok != .Var) return null;
                return _.declaration(start_pos, 0);
            },
            .Async => {
                const p = _.peek();
                if (p.tok == .Function && !p.has_newline) {
                    if (!is_in_list) return null;
                    return _.declaration(start_pos, 0);
                }
            },
            .Type, .Interface, .Abstract, .Declare, .Namespace, .Module => {
                if (_.isBeforeWordOrString()) {
                    if (!is_in_list) return null;
                    return _.declaration(start_pos, 0);
                }
            },
            .Using => {
                if (_.isBeforeWordOrString()) {
                    if (!allows_using) return null;
                    return _.usingDeclaration(start_pos, tok);
                }
            },
            .Await => {
                if (_.peek().tok == .Using) {
                    if (!allows_using || !_.has(CTX_AWAIT)) return null;
                    if (!_.nextOnLine()) return null;
                    return _.usingDeclaration(start_pos, tok);
                }
            },
            .Global, .Component, .Hook => {
                if (_.isBeforeWordOrString()) return null;
            },
            .Return => {
                if (!_.has(CTX_RETURN)) return null;
                _.passKeyword();
                const nt = _.token();
                const has_ended = nt == .Semicolon || nt == .CloseBrace || nt == .Eof;
                const arg: Id = if (has_ended || _.newlineBefore())
                    NONE
                else
                    (unsafe { _.hooks.expression(_.ctx_ptr) } ?? return null);
                if (!_.semicolon()) return null;
                return _.add1(.Return, start_pos, arg);
            },
            .If => {
                const test_expr = _.keywordAndCondition() ?? return null;
                const yes = _.statement(false) ?? return null;
                const no: Id = if (_.eat(.Else)) (_.statement(false) ?? return null) else NONE;
                return _.add(.If, .Unknown, 0, start_pos, [test_expr, yes, no, NONE]);
            },
            .OpenBrace => return _.block(.Block),
            .For => return _.forStatement(start_pos),
            .While => {
                const test_expr = _.keywordAndCondition() ?? return null;
                const body = _.loopBody() ?? return null;
                return _.add2(.While, start_pos, test_expr, body);
            },
            .Do => {
                _.next();
                const body = _.loopBody() ?? return null;
                if (_.token() != .While) return null;
                const test_expr = _.keywordAndCondition() ?? return null;
                if (!_.semicolon()) return null;
                return _.add2(.DoWhile, start_pos, body, test_expr);
            },
            .Throw => {
                _.passKeyword();
                if (_.newlineBefore()) return null;
                const arg = unsafe { _.hooks.expression(_.ctx_ptr) } ?? return null;
                if (!_.semicolon()) return null;
                return _.add1(.Throw, start_pos, arg);
            },
            .Break, .Continue => {
                const stmt_k: K = if (tok == .Break) .Break else .Continue;
                const needs: u32 = if (tok == .Break) CTX_BREAK else CTX_CONTINUE;
                _.passKeyword();
                let label: Id = NONE;
                if (_.token() == .Ident && !_.newlineBefore()) {
                    label = _.leaf(.Ident);
                    const is_loop = _.findLabel(label) ?? return null;
                    if (!is_loop && stmt_k != .Break) return null;
                }
                if (label == NONE && !_.has(needs)) return null;
                if (!_.semicolon()) return null;
                return _.add1(stmt_k, start_pos, label);
            },
            .At => {
                if (!is_in_list) return null;
                return _.decoratedStatement(start_pos, is_module_item);
            },
            .Try => return _.tryStatement(start_pos),
            .Switch => return _.switchStatement(start_pos),
            .Debugger => {
                _.next();
                if (!_.semicolon()) return null;
                return _.add1(.Debugger, start_pos, NONE);
            },
            .Semicolon => {
                if (is_in_list) _.is_unsure = true;
                return _.leaf(.Empty);
            },
            .Export => {
                if (!is_module_item || !languageAllowsModuleSyntax(_.language)) return null;
                if (_.depth == 1) _.has_module_syntax = true;
                return _.parseExport(start_pos);
            },
            .Import => {
                const ptok = _.peek().tok;
                if (ptok != .OpenParen && ptok != .Dot) {
                    if (!is_module_item || !languageAllowsModuleSyntax(_.language)) return null;
                    if (_.depth == 1) _.has_module_syntax = true;
                    return _.parseImport(start_pos);
                }
            },
            else => {},
        }

        const e = unsafe { _.hooks.expression(_.ctx_ptr) } ?? return null;
        if (!_.semicolon()) return null;
        return _.add1(.ExprStmt, start_pos, e);
    }

    fn decoratedStatement(*_, start_pos: u32, is_module_item: bool): Id? {
        const decs = unsafe { _.hooks.decorators(_.ctx_ptr) } ?? return null;
        const tok = _.token();
        let stmt_id: Id = NONE;
        if (tok == .Class || tok == .Abstract) {
            stmt_id = _.declaration(_.start(), 0) ?? return null;
        } else if (tok == .Export) {
            if (!is_module_item || !languageAllowsModuleSyntax(_.language)) return null;
            if (_.depth == 1) _.has_module_syntax = true;
            const exp_id = _.parseExport(_.start()) ?? return null;
            const cls = _.node(_.node(exp_id).a);
            if (cls.kind != .Class || !cls.has(Flag.DECLARATION) || cls.has(Flag.DECLARE)) return null;
            stmt_id = exp_id;
        } else {
            return null;
        }
        return _.add2(.Decorated, start_pos, decs, stmt_id);
    }

    fn declaration(*_, start_pos: u32, flags_in: u32): Id? {
        const tok = _.token();
        switch (tok) {
            .Const => {
                if (_.peek().tok == .Enum) {
                    _.next();
                    return _.enumDeclaration(start_pos, flags_in | Flag.CONST);
                }
                const base = _.listBase();
                if (!_.declarators(false)) return null;
                if (!_.semicolon()) return null;
                const id = _.add(.Var, tok, flags_in, start_pos, [NONE, NONE, NONE, NONE]);
                return _.takeList(id, base);
            },
            .Let, .Var => {
                const base = _.listBase();
                if (!_.declarators(false)) return null;
                if (!_.semicolon()) return null;
                const id = _.add(.Var, tok, flags_in, start_pos, [NONE, NONE, NONE, NONE]);
                return _.takeList(id, base);
            },
            .Async, .Function => {
                let flags = flags_in | Flag.DECLARATION;
                if (tok == .Async) {
                    flags |= Flag.ASYNC;
                    if (!_.nextOnLine() || _.token() != .Function) return null;
                }
                const id = unsafe { _.hooks.function(_.ctx_ptr, start_pos, flags) } ?? return null;
                if (_.node(id).a == NONE) return null;
                return id;
            },
            .Class, .Abstract => {
                let flags = flags_in | Flag.DECLARATION;
                if (tok == .Abstract) {
                    flags |= Flag.ABSTRACT;
                    if (!_.requireTypeScript() || !_.nextOnLine() || _.token() != .Class) return null;
                }
                const id = unsafe { _.hooks.class(_.ctx_ptr, start_pos, flags) } ?? return null;
                if (_.node(id).a == NONE) return null;
                return id;
            },
            .Enum => return _.enumDeclaration(start_pos, flags_in),
            .Type => return _.typeAlias(start_pos, flags_in),
            .Interface => return _.interfaceDecl(start_pos, flags_in),
            .Namespace, .Module => return _.moduleDeclaration(start_pos, flags_in),
            .Global => return if ((flags_in & Flag.DECLARE) != 0) _.moduleDeclaration(start_pos, flags_in) else null,
            .Declare => {
                if ((flags_in & Flag.DECLARE) != 0 || !_.requireTypeScript() || _.depth != 1) return null;
                if (!_.nextOnLine()) return null;
                const saved = _.ctx;
                _.ctx = CTX_AMBIENT;
                const res = _.declaration(start_pos, flags_in | Flag.DECLARE);
                _.ctx = saved;
                return res;
            },
            else => return null,
        }
    }

    fn usingDeclaration(*_, start_pos: u32, keyword: T): Id? {
        const base = _.listBase();
        while (true) {
            if (!_.nextOnLine()) return null;
            const d_start = _.start();
            const tok = _.token();
            if (tok != .Ident && tok != .Get && tok != .Set && tok != .Out && tok != .Hook) return null;
            const name = _.leaf(.Ident);
            const ty = unsafe { _.hooks.optional_type_annotation(_.ctx_ptr) } ?? return null;
            if (!_.eatInfix(.Eq)) return null;
            const val = unsafe { _.hooks.assignment(_.ctx_ptr) } ?? return null;
            const id = _.add(.Declarator, .Unknown, 0, d_start, [name, ty, val, NONE]);
            _.push(id);
            if (_.token() != .Comma) break;
            _.is_unsure = true;
        }
        if (!_.semicolon()) return null;
        const id = _.add(.Var, keyword, 0, start_pos, [NONE, NONE, NONE, NONE]);
        return _.takeList(id, base);
    }

    fn declarators(*_, is_in_for: bool): bool {
        const keyword = _.token();
        _.passKeyword();
        while (true) {
            const d_start = _.start();
            const pattern = unsafe { _.hooks.binding_pattern(_.ctx_ptr) } ?? return false;
            const is_name = _.kind(pattern) == .Ident;
            let flags: u32 = 0;
            if (_.token() == .Bang && !_.newlineBefore()) {
                if (!is_name || is_in_for || keyword == .Const || _.has(CTX_AMBIENT)) return false;
                _.next();
                if (_.token() != .Colon) return false;
                flags = Flag.DEFINITE;
            }
            const ty = unsafe { _.hooks.optional_type_annotation(_.ctx_ptr) } ?? return false;
            let val: Id = NONE;
            if (_.eatInfix(.Eq)) {
                if (flags != 0 || _.has(CTX_AMBIENT)) return false;
                val = unsafe { _.hooks.assignment(_.ctx_ptr) } ?? return false;
            } else if (_.has(CTX_AMBIENT)) {
                if (!is_name) return false;
            } else if (keyword == .Const || !is_name) {
                if (!is_in_for || (_.token() != .In && _.token() != .Of)) return false;
            }
            const id = _.add(.Declarator, .Unknown, flags, d_start, [pattern, ty, val, NONE]);
            _.push(id);
            if (!_.eat(.Comma)) return true;
        }
    }

    fn forStatement(*_, start_pos: u32): Id? {
        _.next();
        let flags: u32 = 0;
        if (_.eat(.Await)) {
            if ((!_.has(CTX_RETURN) && !_.has_module_syntax) || !_.has(CTX_AWAIT)) return null;
            flags = Flag.ASYNC;
        }
        if (!_.expect(.OpenParen)) return null;
        const init_start = _.start();
        const first = _.token();
        const saved = _.ctx;
        _.ctx |= CTX_NO_IN | CTX_FOR_INIT;
        let init_id: Id = NONE;
        if (first == .Semicolon) {
            init_id = NONE;
        } else if (first == .Const || first == .Let || first == .Var) {
            const base = _.listBase();
            if (!_.declarators(true)) { _.ctx = saved; return null; }
            const vid = _.add(.Var, first, 0, init_start, [NONE, NONE, NONE, NONE]);
            if (taken := _.takeList(vid, base)) {
                init_id = taken;
            } else {
                _.ctx = saved;
                return null;
            }
        } else if (first == .Async || first == .Using || first == .Await || first == .Of) {
            _.ctx = saved;
            return null;
        } else {
            if (expr := unsafe { _.hooks.expression(_.ctx_ptr) }) {
                init_id = expr;
            } else {
                _.ctx = saved;
                return null;
            }
        }
        _.ctx = saved;

        const tok = _.token();
        if (tok == .In || tok == .Of) {
            if (_.kind(init_id) == .Var) {
                const items = unsafe { _.tree.list(init_id) };
                if (items.len != 1) return null;
                const only = _.node(items[0]);
                if (only.b != NONE || only.c != NONE) return null;
                if (tok != .Of && _.kind(only.a) != .Ident) return null;
            } else {
                if (!unsafe { _.hooks.to_target(_.ctx_ptr, init_id) }) return null;
            }
            _.next();
            const for_k: K = if (tok == .Of) .ForOf else .ForIn;
            const right: Id = if (tok == .Of)
                (unsafe { _.hooks.assignment(_.ctx_ptr) } ?? return null)
            else
                (unsafe { _.hooks.expression(_.ctx_ptr) } ?? return null);
            if (flags != 0 && for_k != .ForOf) return null;
            if (!_.expect(.CloseParen)) return null;
            const body = _.loopBody() ?? return null;
            return _.add(for_k, .Unknown, flags, start_pos, [init_id, right, body, NONE]);
        }

        if (flags != 0 || !_.expect(.Semicolon)) return null;
        const test_expr: Id = if (_.token() == .Semicolon) NONE else (unsafe { _.hooks.expression(_.ctx_ptr) } ?? return null);
        if (!_.expect(.Semicolon)) return null;
        const update_expr: Id = if (_.token() == .CloseParen) NONE else (unsafe { _.hooks.expression(_.ctx_ptr) } ?? return null);
        if (!_.expect(.CloseParen)) return null;
        const body = _.loopBody() ?? return null;
        return _.add(.For, .Unknown, 0, start_pos, [init_id, test_expr, update_expr, body]);
    }

    fn tryStatement(*_, start_pos: u32): Id? {
        _.next();
        const blk = _.block(.Block) ?? return null;
        let handler: Id = NONE;
        let finalizer: Id = NONE;
        const catch_start = _.start();
        if (_.eat(.Catch)) {
            let param: Id = NONE;
            if (_.eat(.OpenParen)) {
                const p_start = _.start();
                const pat = unsafe { _.hooks.binding_pattern(_.ctx_ptr) } ?? return null;
                const ty = unsafe { _.hooks.optional_type_annotation(_.ctx_ptr) } ?? return null;
                if (ty != NONE) {
                    const ty_op = _.node(ty).op;
                    if (ty_op != .Any && ty_op != .UnknownWord) return null;
                }
                param = _.add2(.Param, p_start, pat, ty);
                if (!_.expect(.CloseParen)) return null;
            }
            const c_body = _.block(.Block) ?? return null;
            handler = _.add2(.Catch, catch_start, param, c_body);
        }
        if (_.eat(.Finally)) {
            finalizer = _.block(.Block) ?? return null;
        }
        if (handler == NONE && finalizer == NONE) return null;
        return _.add(.Try, .Unknown, 0, start_pos, [blk, handler, finalizer, NONE]);
    }

    fn switchStatement(*_, start_pos: u32): Id? {
        const disc = _.keywordAndCondition() ?? return null;
        if (!_.expect(.OpenBrace)) return null;
        const base = _.listBase();
        let has_default = false;
        while (!_.eat(.CloseBrace)) {
            const c_start = _.start();
            let test_id: Id = NONE;
            if (_.eat(.Default)) {
                if (has_default) return null;
                has_default = true;
            } else {
                if (!_.expect(.Case)) return null;
                const s1 = _.ctx;
                _.ctx |= CTX_BEFORE_COLON;
                if (expr := unsafe { _.hooks.expression(_.ctx_ptr) }) {
                    test_id = expr;
                } else {
                    _.ctx = s1;
                    return null;
                }
                _.ctx = s1;
            }
            if (!_.expect(.Colon)) return null;
            const c_base = _.listBase();
            const s2 = _.ctx;
            _.ctx |= CTX_BREAK | CTX_CASE_ITEM;
            const ok = _.statements(false);
            _.ctx = s2;
            if (!ok) return null;
            const case_id = _.add1(.Case, c_start, test_id);
            if (_.takeList(case_id, c_base) == null) return null;
            _.push(case_id);
        }
        const id = _.add1(.Switch, start_pos, disc);
        return _.takeList(id, base);
    }

    fn sourceSpec(*_): Id? {
        if (!_.eatInfix(.From)) return null;
        return unsafe { _.hooks.string(_.ctx_ptr) };
    }

    fn endWithAttributes(*_, k: K, op: T, flags: u32, start_pos: u32, children: [4]Id): Id? {
        const base = _.listBase();
        if (_.token() == .With && !_.newlineBefore()) {
            if (flags != 0) return null;
            _.next();
            if (!_.expect(.OpenBrace) || !_.expect(.Type) || !_.expect(.Colon)) return null;
            const val = unsafe { _.hooks.string(_.ctx_ptr) } ?? return null;
            _.push(val);
            if (!_.expect(.CloseBrace)) return null;
        }
        if (!_.semicolon()) return null;
        const id = _.add(k, op, flags, start_pos, children);
        return _.takeList(id, base);
    }

    fn parseImport(*_, start_pos: u32): Id? {
        _.passKeyword();
        let flags: u32 = 0;
        let def_id: Id = NONE;
        let ns_id: Id = NONE;
        let specs_id: Id = NONE;
        if (_.token() == .Str) {
            const src_id = unsafe { _.hooks.string(_.ctx_ptr) } ?? return null;
            return _.endWithAttributes(.Import, .Str, 0, start_pos, [NONE, NONE, NONE, src_id]);
        }
        if (_.token() == .Type) {
            if (!_.requireTypeScript()) return null;
            _.passKeyword();
            const nt = _.token();
            if (nt == .From || nt == .Comma || nt == .Eq) return null;
            flags = Flag.TYPE_ONLY;
        }
        if (_.token() != .OpenBrace && _.token() != .Star) {
            def_id = unsafe { _.hooks.binding_name(_.ctx_ptr) } ?? return null;
        }
        if (def_id == NONE || (flags == 0 && _.eatSeparator(.Comma))) {
            if (_.eat(.Star)) {
                if (!_.eatInfix(.As)) return null;
                ns_id = unsafe { _.hooks.binding_name(_.ctx_ptr) } ?? return null;
            } else {
                specs_id = _.parseSpecifiers(.Import, flags) ?? return null;
            }
        }
        const src_id = _.sourceSpec() ?? return null;
        return _.endWithAttributes(.Import, .Unknown, flags, start_pos, [def_id, ns_id, specs_id, src_id]);
    }

    fn parseSpecifiers(*_, owner: SpecifiersOf, outer_flags: u32): Id? {
        const start_pos = _.start();
        const base = _.listBase();
        if (_.token() != .OpenBrace) return null;
        unsafe { _.hooks.pass_open_brace(_.ctx_ptr); }
        while (!_.eat(.CloseBrace)) {
            const s_start = _.start();
            let s_flags: u32 = 0;
            if (_.token() == .Type && _.peek().tok == .Ident) {
                _.passKeyword();
                if (outer_flags != 0 || _.token() == .As || !_.requireTypeScript()) return null;
                s_flags = Flag.TYPE_ONLY;
            }
            const tok = _.token();
            const name_id = unsafe { _.hooks.word(_.ctx_ptr) } ?? return null;
            let alias_id: Id = NONE;
            if (_.eatInfix(.As)) {
                alias_id = if (owner == .Import)
                    (unsafe { _.hooks.binding_name(_.ctx_ptr) } ?? return null)
                else
                    (unsafe { _.hooks.word(_.ctx_ptr) } ?? return null);
            }
            const spec_id = _.add(.Specifier, tok, s_flags, s_start, [name_id, alias_id, NONE, NONE]);
            _.push(spec_id);
            if (!_.eat(.Comma)) {
                if (!_.expect(.CloseBrace)) return null;
                break;
            }
        }
        return _.addList(.Specifiers, 0, start_pos, base);
    }

    fn parseExport(*_, start_pos: u32): Id? {
        _.passKeyword();
        let flags: u32 = 0;
        if (_.token() == .Type) {
            const pt = _.peek().tok;
            if (pt == .OpenBrace || pt == .Star) {
                if (!_.requireTypeScript()) return null;
                _.passKeyword();
                flags = Flag.TYPE_ONLY;
            }
        }
        const tok = _.token();
        if (tok == .Star) {
            if (_.depth != 1) return null;
            _.next();
            const name_id: Id = if (_.eatInfix(.As)) (unsafe { _.hooks.word(_.ctx_ptr) } ?? return null) else NONE;
            const src_id = _.sourceSpec() ?? return null;
            if (!_.semicolon()) return null;
            return _.add(.ExportAll, .Unknown, flags, start_pos, [name_id, NONE, NONE, src_id]);
        }
        if (tok == .OpenBrace) {
            if (_.depth != 1) return null;
            const specs = _.parseSpecifiers(.Export, flags) ?? return null;
            const src_id: Id = if (_.token() == .From) (_.sourceSpec() ?? return null) else NONE;
            if (!_.semicolon()) return null;
            return _.add(.ExportNamed, .Unknown, flags, start_pos, [NONE, NONE, specs, src_id]);
        }
        if (tok == .Default) {
            if (_.depth != 1 || _.has(CTX_AMBIENT) || _.has_default_export) return null;
            _.has_default_export = true;
            _.next();
            const val = _.defaultExport() ?? return null;
            return _.add1(.ExportDefault, start_pos, val);
        }
        const decl = _.declaration(_.start(), 0) ?? return null;
        const dn = _.node(decl);
        if (dn.kind == .Module && dn.op != .Namespace) return null;
        return _.add1(.Export, start_pos, decl);
    }

    fn defaultExport(*_): Id? {
        const d_start = _.start();
        const tok = _.token();
        if (tok == .Function) return unsafe { _.hooks.function(_.ctx_ptr, d_start, Flag.DECLARATION) };
        if (tok == .Async && _.peek().tok == .Function && !_.peek().has_newline) {
            _.next();
            return unsafe { _.hooks.function(_.ctx_ptr, d_start, Flag.DECLARATION | Flag.ASYNC) };
        }
        if (tok == .Class) return unsafe { _.hooks.class(_.ctx_ptr, d_start, Flag.DECLARATION) };
        if ((tok == .Abstract || tok == .Interface) && _.peek().tok == .Ident) return _.declaration(d_start, 0);
        const e = unsafe { _.hooks.assignment(_.ctx_ptr) } ?? return null;
        if (!_.semicolon()) return null;
        return e;
    }

    fn typeAlias(*_, start_pos: u32, flags: u32): Id? {
        if (!_.requireTypeScript() || !_.nextOnLine()) return null;
        const name = unsafe { _.hooks.type_name(_.ctx_ptr) } ?? return null;
        const tparams = unsafe { _.hooks.optional_type_parameters(_.ctx_ptr, Flag.IN | Flag.OUT) } ?? return null;
        if (!_.eatInfix(.Eq) || _.token() == .Intrinsic) return null;
        const t = unsafe { _.hooks.ty(_.ctx_ptr) } ?? return null;
        if (!_.semicolon()) return null;
        return _.add(.TypeAlias, .Unknown, flags, start_pos, [name, tparams, t, NONE]);
    }

    fn interfaceDecl(*_, start_pos: u32, flags: u32): Id? {
        if (!_.requireTypeScript() || !_.nextOnLine()) return null;
        const name = unsafe { _.hooks.type_name(_.ctx_ptr) } ?? return null;
        const tparams = unsafe { _.hooks.optional_type_parameters(_.ctx_ptr, Flag.IN | Flag.OUT) } ?? return null;
        const base = _.listBase();
        if (_.token() == .Extends) {
            if (!unsafe { _.hooks.heritage(_.ctx_ptr) }) return null;
        }
        const body = unsafe { _.hooks.type_members(_.ctx_ptr, .TypeBody) } ?? return null;
        const id = _.add(.Interface, .Unknown, flags, start_pos, [name, tparams, body, NONE]);
        return _.takeList(id, base);
    }

    fn enumDeclaration(*_, start_pos: u32, flags: u32): Id? {
        if (!_.requireTypeScript()) return null;
        _.next();
        const name = unsafe { _.hooks.type_name(_.ctx_ptr) } ?? return null;
        const base = _.listBase();
        if (!_.expect(.OpenBrace)) return null;
        let needs_val = false;
        while (!_.eat(.CloseBrace)) {
            const m_start = _.start();
            let m_name: Id = NONE;
            if (_.token() == .Str) {
                m_name = unsafe { _.hooks.string(_.ctx_ptr) } ?? return null;
                const mt = _.text(m_name);
                if (mt.len < 2 || !std.ascii.isAlphabetic(mt[1]) || mt[1] == 'I' || mt[1] == 'N') return null;
            } else {
                m_name = unsafe { _.hooks.word(_.ctx_ptr) } ?? return null;
            }
            const val: Id = if (_.eat(.Eq)) (unsafe { _.hooks.assignment(_.ctx_ptr) } ?? return null) else NONE;
            if (val == NONE && needs_val) return null;
            const vk = _.kind(val);
            needs_val = vk != .None && vk != .Num;
            _.push(_.add2(.EnumMember, m_start, m_name, val));
            if (!_.eat(.Comma)) {
                if (!_.expect(.CloseBrace)) return null;
                break;
            }
        }
        const id = _.add(.Enum, .Unknown, flags, start_pos, [name, NONE, NONE, NONE]);
        return _.takeList(id, base);
    }

    fn moduleDeclaration(*_, start_pos: u32, flags: u32): Id? {
        if (!_.requireTypeScript()) return null;
        const keyword = _.token();
        let name: Id = NONE;
        if (keyword == .Global) {
            _.next();
        } else if (keyword == .Module) {
            if ((flags & Flag.DECLARE) == 0 || !_.nextOnLine()) return null;
            name = unsafe { _.hooks.string(_.ctx_ptr) } ?? return null;
        } else {
            if (_.has(CTX_RETURN | CTX_BREAK) || !_.nextOnLine()) return null;
            name = unsafe { _.hooks.type_name(_.ctx_ptr) } ?? return null;
        }
        const saved = _.ctx;
        _.ctx = (_.ctx & CTX_AMBIENT) | CTX_MODULE_ITEM;
        const body = _.block(.ModuleBlock);
        _.ctx = saved;
        const body_id = body ?? return null;
        return _.add(.Module, keyword, flags, start_pos, [name, body_id, NONE, NONE]);
    }

    ~init() {
        _.labels.~init();
        _.exports.~init();
    }
}
