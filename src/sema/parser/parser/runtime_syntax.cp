// Source: bun-v1.5.0 src/sema/parser/parser/runtime_syntax.rs | Eco: standalone
//! Runtime-oriented parser helpers: directives, strictness, template parts, regexes, and side tables.

pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type Flags = u32;

pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const ATOM_EMPTY: Atom = 0;
pub const ATOM_USE_STRICT: Atom = 1;

pub const CTX_TOP_LEVEL: u32 = 1 << 0;
pub const CTX_STRICT: u32 = 1 << 1;

pub const EXPR_FLAG_NONE: u32 = 0;
pub const EXPR_FLAG_OPTIONAL_CHAIN_LINK: u32 = 1 << 0;
pub const EXPR_FLAG_PRIVATE_NAME: u32 = 1 << 1;
pub const EXPR_FLAG_PARENTHESIZED: u32 = 1 << 2;
pub const EXPR_FLAG_TEMPLATE_LITERAL: u32 = 1 << 3;

pub const RARE_DIRECTIVE_IN_FUNCTION: u32 = 1 << 0;
pub const FLAG_ASYNC: Flags = 1 << 3;

pub enum Prologue: u8 { Directives, None, NoneInModuleBlock }
pub enum Strictness: u8 { Sloppy, BySyntax }
pub enum Chain: u8 { None, Start, Continue }
pub enum TokenKind: u8 { Regex, Other }
pub enum DiagnosticKind: u8 { Checker, JsDoc, Parse, Grammar }
pub enum DiagnosticClass: u8 { Semantic, TypeScriptGrammar, EarlyError }

pub struct CodeDialect { is_ecmascript: bool = true }
pub struct TemplatePart { cooked: Atom? = null, raw: Atom = ATOM_EMPTY }
pub const EMPTY_TEMPLATE_PART: TemplatePart = TemplatePart{ cooked: ATOM_EMPTY, raw: ATOM_EMPTY };

pub fn class_in_comment(kind: DiagnosticKind): DiagnosticClass {
    return switch (kind) {
        .Checker => .Semantic,
        else => .TypeScriptGrammar,
    };
}

pub fn pragma_error_kind(recovers: bool, is_compiled_javascript: bool): DiagnosticKind? {
    if (is_compiled_javascript) return .JsDoc;
    if (recovers) return .Parse;
    return null;
}

pub struct RegexParts { pattern: Atom, flags: Atom }
pub union(enum) ExprKind { Call: u32, String: Atom, Regex: RegexParts, Other }
pub struct ExprNode { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0, flags: u32 = EXPR_FLAG_NONE }
pub struct CallNode { chain: Chain = .None }
pub struct DirectiveStmt { expr: ExprId, raw: Atom }
pub union(enum) StmtKind { Expr: ExprId, Directive: DirectiveStmt, Import: u32, Other }
pub struct StmtNode { kind: StmtKind = .Other, start: u32 = 0, end: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub union(enum) FnBody { Block: IdSpan, Expr: ExprId, None }
pub struct FuncNode { body: FnBody = .None, strictness: Strictness = .Sloppy, start: u32 = 0 }
pub struct MemberNode { start: u32 = 0, end: u32 = 0 }
pub struct ModifierNode { is_keyword: bool = false, flags: Flags = 0, pos: u32 = 0 }
pub struct IndexedU32 { key: u32, val: u32 }
pub struct IndexedPair { key: u32, val: ExprId }
pub struct DiagnosticEntry { kind: DiagnosticKind, cls: DiagnosticClass, code: u32, start: u32, end: u32 }

pub struct RuntimeSyntaxParser {
    context: u32 = 0,
    is_ecmascript: bool = true,
    lx_is_ecmascript: bool = true,
    has_top_level_await: bool = false,
    compiles: bool = false,
    is_js_file: bool = false,
    rare_syntax: u32 = 0,
    strictness: Strictness = .Sloppy,
    lx_src: []const u8 = "",
    lx_start: u32 = 0,
    lx_text: []const u8 = "",
    lx_has_escape: bool = false,
    lx_atom: Atom = ATOM_EMPTY,
    current_token: TokenKind = .Other,
    current_pos: u32 = 0,
    failed: bool = false,
    calls: []const CallNode = [],
    exprs: []ExprNode = [],
    stmts: []StmtNode = [],
    fns: []const FuncNode = [],
    members: []const MemberNode = [],
    modifiers: []const ModifierNode = [],
    import_attributes: []const IndexedPair = [],
    template_part_starts: []IndexedU32 = [],
    jsx_attribute_texts: []IndexedU32 = [],
    export_star_attributes: []IndexedU32 = [],
    bigint_names: []IndexedU32 = [],
    bigint_names_len: usize = 0,
    ctx: *!? = null,
    kind_flags_fn: *const fn (*!?, ExprKind) u32,
    atom_fn: *const fn (*!?, []const u8) Atom,
    atom_written_fn: *const fn (*!?, usize, usize, bool) Atom,
    template_raw_fn: *const fn (*!?) Atom,
    push_stack_tpl_fn: *const fn (*!?, TemplatePart) void,
    take_tpl_parts_fn: *const fn (*!?, usize, ExprId) void,
    is_erased_stmt_fn: *const fn (*!?, StmtId) bool,
    is_export_decl_fn: *const fn (*!?, StmtId) bool,
    has_transpiled_mark_fn: *const fn (*!?, []const u8) bool,
    skip_type_assertions_fn: *const fn (*!?, ExprId) ExprId,
    has_use_strict_fn: *const fn (*!?, FnBody) bool,
    last_body_stmt_fn: *const fn (*!?, IdSpan) StmtId?,
    retain_non_1127_fn: *const fn (*!?) void,
    push_diagnostic_fn: *const fn (*!?, DiagnosticEntry, []const []const u8) void,

    fn has_context(bit: u32): bool { return (_.context & bit) != 0; }

    fn flags_of(kind: ExprKind): u32 {
        switch (kind) {
            .Call idx => {
                const i: usize = @intCast(idx);
                if (i < _.calls.len && _.calls[i].chain == .Start) return EXPR_FLAG_OPTIONAL_CHAIN_LINK;
            },
            else => {},
        }
        return _.kind_flags_fn(_.ctx, kind);
    }

    fn note_private_name(*_, dot: ExprId, name_pos: u32) {
        const p: usize = @intCast(name_pos);
        const idx: usize = @intCast(dot);
        if (p < _.lx_src.len && _.lx_src[p] == '#' && idx < _.exprs.len) {
            _.exprs[idx].flags |= EXPR_FLAG_PRIVATE_NAME;
        }
    }

    fn note_parentheses(*_, expr_id: ExprId) {
        if (expr_id != EXPR_NONE) {
            const idx: usize = @intCast(expr_id);
            if (idx < _.exprs.len) _.exprs[idx].flags |= EXPR_FLAG_PARENTHESIZED;
        }
    }

    fn regex_kind(*_): ExprKind {
        if (_.current_token != .Regex) {
            return ExprKind{ Regex: RegexParts{ pattern: ATOM_EMPTY, flags: ATOM_EMPTY } };
        }
        const text = _.lx_text;
        const start: usize = @intCast(_.lx_start);
        let close: usize = text.len;
        if (at := std.mem.lastIndexOfScalar(u8, text, '/')) {
            if (at > 0) close = at;
        }
        const well_formed = std.unicode.utf8ValidateSlice(text);
        const pattern = _.atom_written_fn(_.ctx, start + 1, start + close, well_formed);
        const flags: Atom = if (close + 1 < text.len) _.atom_fn(_.ctx, text[close + 1..]) else ATOM_EMPTY;
        return ExprKind{ Regex: RegexParts{ pattern: pattern, flags: flags } };
    }

    fn push_template_part(*_) {
        if (_.failed) { _.push_missing_template_part(); return; }
        const cooked: Atom? = if (!_.lx_has_escape) _.lx_atom else null;
        const raw = _.template_raw_fn(_.ctx);
        _.push_stack_tpl_fn(_.ctx, TemplatePart{ cooked: cooked, raw: raw });
    }

    fn push_missing_template_part(*_) {
        _.push_stack_tpl_fn(_.ctx, EMPTY_TEMPLATE_PART);
    }

    fn take_template_parts(*_, base: usize) {
        const template: ExprId = @intCast(_.exprs.len);
        _.take_tpl_parts_fn(_.ctx, base, template);
    }

    fn take_directive(*_, statement: StmtId): bool {
        const is_of_file = _.has_context(CTX_TOP_LEVEL);
        const s_idx: usize = @intCast(statement);
        if (s_idx >= _.stmts.len) return false;
        const stmt = _.stmts[s_idx];
        const expr_id: ExprId = switch (stmt.kind) {
            .Expr e => e,
            else => return (is_of_file || _.compiles) && !_.is_js_file && _.is_erased_stmt_fn(_.ctx, statement),
        };
        const is_transpiled = _.compiles && !_.has_transpiled_mark_fn(_.ctx, _.lx_src);
        const text_id = if (is_transpiled) _.skip_type_assertions_fn(_.ctx, expr_id) else expr_id;
        const t_idx: usize = @intCast(text_id);
        if (t_idx >= _.exprs.len || _.exprs[t_idx].pos != stmt.start) return false;
        const raw_opt = _.text_of_directive(text_id);
        if (raw_opt == null) return false;
        const raw = raw_opt.?;
        _.stmts[s_idx].kind = StmtKind{ Directive: DirectiveStmt{ expr: expr_id, raw: raw } };
        if (!is_of_file && _.compiles) _.rare_syntax |= RARE_DIRECTIVE_IN_FUNCTION;
        if (raw == ATOM_USE_STRICT && (is_of_file || _.compiles)) _.context |= CTX_STRICT;
        return true;
    }

    fn text_of_directive(*_, expr_id: ExprId): Atom? {
        const idx: usize = @intCast(expr_id);
        if (idx >= _.exprs.len) return null;
        const node = _.exprs[idx];
        switch (node.kind) {
            .String => {},
            else => return null,
        }
        if ((node.flags & (EXPR_FLAG_PARENTHESIZED | EXPR_FLAG_TEMPLATE_LITERAL)) != 0) return null;
        const lo: usize = @as(usize, node.pos) + 1;
        const hi: usize = if (node.end > 0) @as(usize, node.end - 1) else 0;
        const slice = if (lo <= hi && hi <= _.lx_src.len) _.lx_src[lo..hi] else "";
        return _.atom_fn(_.ctx, slice);
    }

    fn strictness_of_body(body: FnBody): Strictness {
        if (_.has_context(CTX_STRICT)
            || (_.compiles && (_.rare_syntax & RARE_DIRECTIVE_IN_FUNCTION) != 0 && _.has_use_strict_fn(_.ctx, body)))
        {
            return .BySyntax;
        }
        return .Sloppy;
    }

    fn is_module_declaration(statement: StmtId): bool {
        if (_.is_export_decl_fn(_.ctx, statement)) return true;
        const idx: usize = @intCast(statement);
        if (!_.is_js_file || idx >= _.stmts.len) return false;
        return switch (_.stmts[idx].kind) {
            .Import => true,
            else => false,
        };
    }

    fn set_file_strictness(*_, has_module_declaration: bool) {
        if (has_module_declaration) {
            _.strictness = .BySyntax;
            return;
        }
        if (!_.has_top_level_await) _.retain_non_1127_fn(_.ctx);
        _.strictness = if (_.has_context(CTX_STRICT)) .BySyntax else .Sloppy;
    }

    fn is_strict_at(pos: u32): bool {
        if (_.strictness == .BySyntax || _.has_top_level_await) return true;
        for (func of _.fns) {
            switch (func.body) {
                .Block span => {
                    if (func.strictness == .BySyntax && func.start <= pos) {
                        if (last_id := _.last_body_stmt_fn(_.ctx, span)) {
                            const idx: usize = @intCast(last_id);
                            if (idx < _.stmts.len && pos < _.stmts[idx].end) return true;
                        }
                    }
                },
                else => {},
            }
        }
        for (m of _.members) {
            if (pos >= m.start && pos < m.end) return true;
        }
        return false;
    }

    fn sort_runtime_side_tables(*_) {
        sort_indexed_if_unsorted(_.template_part_starts);
        sort_indexed_if_unsorted(_.jsx_attribute_texts);
        sort_indexed_if_unsorted(_.export_star_attributes);
        const bn = _.bigint_names[0.._.bigint_names_len];
        sort_indexed_if_unsorted(bn);
        _.bigint_names_len = dedup_indexed(bn);
    }

    fn text_start_after_modifiers(base: usize): u32 {
        if (base >= _.modifiers.len) return _.current_pos;
        let i: usize = _.modifiers.len;
        while (i > base) {
            i -= 1;
            const m = _.modifiers[i];
            if (m.is_keyword && m.flags == FLAG_ASYNC) return m.pos;
        }
        return _.current_pos;
    }

    fn attributes_since(base: usize): ExprId {
        if (base >= _.import_attributes.len) return EXPR_NONE;
        return _.import_attributes[_.import_attributes.len - 1].val;
    }

    fn flag_early_error(*_, code: u32, start: u32, end: u32, args: []const []const u8) {
        _.push_diagnostic_fn(_.ctx, DiagnosticEntry{ kind: .Grammar, cls: .EarlyError, code: code, start: start, end: end }, args);
    }

    fn flag_with_class(*_, kind: DiagnosticKind, cls: DiagnosticClass, code: u32, start: u32, end: u32) {
        _.push_diagnostic_fn(_.ctx, DiagnosticEntry{ kind: kind, cls: cls, code: code, start: start, end: end }, []);
    }

    fn enter_typescript_dialect(*_): CodeDialect {
        const outer = CodeDialect{ is_ecmascript: _.is_ecmascript };
        _.is_ecmascript = false;
        _.lx_is_ecmascript = false;
        return outer;
    }

    fn leave_typescript_dialect(*_, outer: CodeDialect) {
        _.is_ecmascript = outer.is_ecmascript;
        _.lx_is_ecmascript = outer.is_ecmascript;
    }
}

fn is_sorted_indexed(items: []const IndexedU32): bool {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        if (items[i - 1].key > items[i].key) return false;
    }
    return true;
}

fn less_indexed(_: void, a: IndexedU32, b: IndexedU32): bool {
    return a.key < b.key;
}

fn sort_indexed_if_unsorted(items: []IndexedU32) {
    if (is_sorted_indexed(items)) return;
    const empty_ctx: void = undefined;
    std.sort.pdq(IndexedU32, items, empty_ctx, less_indexed);
}

fn dedup_indexed(items: []IndexedU32): usize {
    if (items.len == 0) return 0;
    let out: usize = 1;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        if (items[i].key != items[out - 1].key) {
            items[out] = items[i];
            out += 1;
        }
    }
    return out;
}
