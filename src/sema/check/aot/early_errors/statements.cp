// Source: bun-v1.5.0 src/sema/check/aot/early_errors/statements.rs | Eco: standalone
//! Statement-level early grammar and syntax error checks (loops, modifiers, module syntax, import attributes, body declarations).

pub type FileId = u32;
pub type StmtId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type VarDeclId = u32;
pub type PropId = u32;
pub type ParamId = u32;
pub type Atom = u32;
pub type NodeId = u32;

pub const NO_LENGTH: u32 = 0xFFFF_FFFF;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_DEFAULT: u32 = 1 << 1;
pub const FLAG_ASYNC: u32 = 1 << 2;
pub const FLAG_GENERATOR: u32 = 1 << 3;
pub const EXPR_TEMPLATE_LITERAL: u32 = 1 << 0;
pub const EXPR_PARENTHESIZED: u32 = 1 << 1;
pub const RARE_DECLARATION_AS_BODY: u32 = 1 << 0;

pub enum ForLoop: u8 { In, Of }
pub enum Kind: u8 { VariableStatement, ForStatement, ForInStatement, ForOfStatement }
pub union(enum) BodyDeclaration { Function: FnId, Class: void }
pub union(enum) Parent { None: void, File: void, Module: StmtId, Stmt: StmtId?, Other: void }

pub struct Span {
    start: u32 = 0,
    len: u32 = 0,
    fn isEmpty(): bool { return _.len == 0; }
}

pub struct StmtModifierEntry { stmt: StmtId, modifiers: Span }
pub struct ForParts { init: StmtId?, body: StmtId }
pub struct ForInParts { left: StmtId, body: StmtId }
pub struct ForOfParts { left: StmtId, is_await: bool, body: StmtId }
pub struct IfParts { yes: StmtId, no: StmtId }
pub union(enum) ExprKind { Missing: void, String: Atom, Object: Span, Other: void }
pub struct StmtMeta { kind: StmtKind, start: u32, loc_end: u32, node: NodeId }
pub struct ClassMeta { has_name: bool, flags: u32, start: u32 }
pub struct ErrorRange { start: u32, end: u32 }

pub union(enum) StmtKind {
    Var: Span,
    For: ForParts,
    ForIn: ForInParts,
    ForOf: ForOfParts,
    While: StmtId,
    DoWhile: StmtId,
    With: StmtId,
    If: IfParts,
    Return: void,
    Break: void,
    Continue: void,
    Labeled: Atom,
    Throw: ExprId,
    Try: ParamId?,
    Fn: FnId,
    Class: ClassId,
    Import: void,
    ExportNamed: void,
    ExportStar: void,
    ExportDefault: void,
    Module: void,
    ImportEquals: void,
    ExportAssign: void,
    ExportAsNamespace: void,
    Expr: ExprId,
    Other: void,
}

pub struct StmtHost {
    ctx: *!? = null,
    stmt_count: *const fn (*!?, FileId) u32,
    modifiers_of_stmts: *const fn (*!?, FileId) []const StmtModifierEntry,
    parent_of_stmt: *const fn (*!?, FileId, StmtId) Parent,
    stmt_meta: *const fn (*!?, FileId, StmtId) StmtMeta,
    expr_kind: *const fn (*!?, FileId, ExprId) ExprKind,
    expr_pos: *const fn (*!?, FileId, ExprId) u32,
    expr_flags: *const fn (*!?, FileId, ExprId) u32,
    param_init: *const fn (*!?, FileId, ParamId) ExprId?,
    class_meta: *const fn (*!?, FileId, ClassId) ClassMeta,
    has_default_stmt_modifier: *const fn (*!?, FileId, StmtId) bool,
    fn_flags: *const fn (*!?, FileId, FnId) u32,
    var_decl_flags: *const fn (*!?, FileId, VarDeclId) u32,
    prop_value: *const fn (*!?, FileId, PropId) ExprId?,
    is_in_jsdoc: *const fn (*!?, FileId, u32) bool,
    is_js: *const fn (*!?, FileId) bool,
    rare_syntax: *const fn (*!?, FileId) u32,
    is_in_known_evaluation: *const fn (*!?, FileId, u32) bool,
    is_strict_mode_code: *const fn (*!?, FileId, NodeId) bool,
    is_for_async_of: *const fn (*!?, FileId, StmtId) bool,
    statement_import_attributes: *const fn (*!?, FileId, StmtId) ExprId?,
    start_of: *const fn (*!?, FileId, ExprId) u32,
    end_of_expr: *const fn (*!?, FileId, ExprId) u32,
    error_range_of_stmt: *const fn (*!?, FileId, StmtId) ErrorRange,
    check_grammar_modifiers_of_statement: *const fn (*!?, FileId, StmtId),
    check_grammar_variable_statement: *const fn (*!?, FileId, StmtId, Span),
    check_grammar_variable_declaration_list: *const fn (*!?, FileId, StmtId, Span),
    check_grammar_variable_declaration: *const fn (*!?, FileId, VarDeclId, Kind),
    check_grammar_for_in_or_for_of_statement: *const fn (*!?, FileId, StmtId, StmtId),
    check_for_await_in_class_static_block: *const fn (*!?, FileId, StmtId),
    check_grammar_return_statement: *const fn (*!?, FileId, StmtId),
    check_grammar_break_or_continue_statement: *const fn (*!?, FileId, StmtId),
    check_grammar_duplicate_label: *const fn (*!?, FileId, StmtId, Atom),
    check_module_syntax_in_namespace: *const fn (*!?, FileId, StmtId, u32),
    check_typescript_statement_position: *const fn (*!?, FileId, StmtId),
    check_loop_target_early_errors: *const fn (*!?, FileId, ExprId, ForLoop),
    early_grammar_error_at: *const fn (*!?, FileId, u32, u32, u32),
    early_grammar_error_on_node: *const fn (*!?, FileId, ExprId, u32),
    early_error_at: *const fn (*!?, FileId, u32, u32, u32, ([]const u8)?),
}

pub fn statementParent(host: StmtHost, file: FileId, s: StmtId): StmtId? {
    return switch (host.parent_of_stmt(host.ctx, file, s)) {
        .Stmt p => p,
        else => null,
    };
}

pub fn isLoopHead(host: StmtHost, file: FileId, s: StmtId): bool {
    const parent = statementParent(host, file, s) ?? return false;
    return switch (host.stmt_meta(host.ctx, file, parent).kind) {
        .For f => f.init != null && f.init.? == s,
        .ForIn f => f.left == s,
        .ForOf f => f.left == s,
        else => false,
    };
}

pub struct StmtChecker {
    host: StmtHost,

    fn checkStatementEarlyErrors(*_, file: FileId) {
        const ctx = _.host.ctx;
        const count = _.host.stmt_count(ctx, file);
        const mod_entries = _.host.modifiers_of_stmts(ctx, file);
        let mod_idx: usize = 0;
        let s: StmtId = 0;
        while (s < count) : (s += 1) {
            while (mod_idx < mod_entries.len && mod_entries[mod_idx].stmt < s) mod_idx += 1;
            if (_.host.parent_of_stmt(ctx, file, s) == .None) continue;
            if (mod_idx < mod_entries.len
                && mod_entries[mod_idx].stmt == s
                && !mod_entries[mod_idx].modifiers.isEmpty())
            {
                _.host.check_grammar_modifiers_of_statement(ctx, file, s);
            }
            _.checkStatementSyntax(file, s);
        }
    }

    fn checkStatementSyntax(*_, file: FileId, s: StmtId) {
        const ctx = _.host.ctx;
        const meta = _.host.stmt_meta(ctx, file, s);
        switch (meta.kind) {
            .Var decls => {
                if (!isLoopHead(_.host, file, s)) {
                    _.host.check_grammar_variable_statement(ctx, file, s, decls);
                    _.checkVariableDeclarations(file, decls, .VariableStatement);
                }
            }
            .For f => {
                if (init_s := f.init) {
                    switch (_.host.stmt_meta(ctx, file, init_s).kind) {
                        .Var decls => {
                            _.host.check_grammar_variable_declaration_list(ctx, file, init_s, decls);
                            _.checkVariableDeclarations(file, decls, .ForStatement);
                        }
                        else => {}
                    }
                }
            }
            .ForIn f => {
                _.host.check_grammar_for_in_or_for_of_statement(ctx, file, s, f.left);
                _.checkLoopHead(file, s, f.left, .In);
            }
            .ForOf f => {
                _.host.check_grammar_for_in_or_for_of_statement(ctx, file, s, f.left);
                if (f.is_await) _.host.check_for_await_in_class_static_block(ctx, file, s);
                _.checkLoopHead(file, s, f.left, .Of);
            }
            .Return => _.host.check_grammar_return_statement(ctx, file, s),
            .Break, .Continue => _.host.check_grammar_break_or_continue_statement(ctx, file, s),
            .Labeled label => _.host.check_grammar_duplicate_label(ctx, file, s, label),
            .Throw e => {
                if (_.host.expr_kind(ctx, file, e) == .Missing) {
                    _.host.early_grammar_error_at(ctx, file, _.host.expr_pos(ctx, file, e), NO_LENGTH, 1142);
                }
            }
            .Try param_opt => {
                if (param := param_opt) {
                    if (init_expr := _.host.param_init(ctx, file, param)) {
                        _.host.early_grammar_error_at(ctx, file, _.host.start_of(ctx, file, init_expr), 0, 1197);
                    }
                }
            }
            .Fn f => _.checkDeclarationAsBody(file, s, BodyDeclaration{ Function: f }),
            .Class c => {
                _.checkDeclarationAsBody(file, s, .Class);
                const cls = _.host.class_meta(ctx, file, c);
                if (!cls.has_name && (cls.flags & FLAG_DEFAULT) == 0 && !_.host.has_default_stmt_modifier(ctx, file, s)) {
                    _.host.early_grammar_error_at(ctx, file, cls.start, 0, 1211);
                }
            }
            .Import => {
                if (!_.host.is_in_jsdoc(ctx, file, meta.start)) {
                    const code: u32 = if (_.host.is_js(ctx, file)) 1473 else 1232;
                    _.checkModuleSyntaxPosition(file, s, meta.start, code);
                    _.host.check_module_syntax_in_namespace(ctx, file, s, 1147);
                    _.checkImportAttributeValues(file, s);
                }
            }
            .ExportNamed, .ExportStar => {
                const code: u32 = if (_.host.is_js(ctx, file)) 1474 else 1233;
                _.checkModuleSyntaxPosition(file, s, meta.start, code);
                _.host.check_module_syntax_in_namespace(ctx, file, s, 1194);
                _.checkImportAttributeValues(file, s);
            }
            .ExportDefault => {
                _.checkModuleSyntaxPosition(file, s, meta.start, 1258);
                _.host.check_module_syntax_in_namespace(ctx, file, s, 1319);
            }
            .Module => {
                if (!_.host.is_in_jsdoc(ctx, file, meta.start)) _.host.check_typescript_statement_position(ctx, file, s);
            }
            .ImportEquals, .ExportAssign, .ExportAsNamespace => {
                _.host.check_typescript_statement_position(ctx, file, s);
            }
            else => {}
        }
    }

    fn checkVariableDeclarations(*_, file: FileId, decls: Span, list_parent: Kind) {
        const ctx = _.host.ctx;
        let i: u32 = 0;
        while (i < decls.len) : (i += 1) {
            const d: VarDeclId = decls.start + i;
            if ((_.host.var_decl_flags(ctx, file, d) & FLAG_AMBIENT) == 0) {
                _.host.check_grammar_variable_declaration(ctx, file, d, list_parent);
            }
        }
    }

    fn checkLoopHead(*_, file: FileId, s: StmtId, left: StmtId, for_loop: ForLoop) {
        const ctx = _.host.ctx;
        switch (_.host.stmt_meta(ctx, file, left).kind) {
            .Var decls => {
                const parent_kind: Kind = if (for_loop == .In) .ForInStatement else .ForOfStatement;
                _.checkVariableDeclarations(file, decls, parent_kind);
            }
            .Expr target => {
                if (_.host.is_for_async_of(ctx, file, s)) _.host.early_grammar_error_on_node(ctx, file, target, 1106);
                _.host.check_loop_target_early_errors(ctx, file, target, for_loop);
            }
            else => {}
        }
    }

    fn checkDeclarationAsBody(*_, file: FileId, s: StmtId, declaration: BodyDeclaration) {
        if ((_.host.rare_syntax(_.host.ctx, file) & RARE_DECLARATION_AS_BODY) != 0) {
            _.checkDeclarationThatMayBeBody(file, s, declaration);
        }
    }

    fn checkDeclarationThatMayBeBody(*_, file: FileId, s: StmtId, declaration: BodyDeclaration) {
        const ctx = _.host.ctx;
        let outer = s;
        let is_labeled = false;
        while (parent := statementParent(_.host, file, outer)) {
            if (_.host.stmt_meta(ctx, file, parent).kind == .Labeled) {
                outer = parent;
                is_labeled = true;
            } else {
                break;
            }
        }
        const meta = _.host.stmt_meta(ctx, file, s);
        const is_strict_text = _.host.is_in_known_evaluation(ctx, file, meta.start)
            && _.host.is_strict_mode_code(ctx, file, meta.node);
        const enclosing_opt = statementParent(_.host, file, outer);
        if (is_strict_text && is_labeled && enclosing_opt == null) {
            _.host.early_error_at(ctx, file, meta.start, meta.loc_end, 1156, "function");
            return;
        }
        const enclosing = enclosing_opt ?? return;
        const enc_kind = _.host.stmt_meta(ctx, file, enclosing).kind;
        const is_loop_or_with = switch (enc_kind) {
            .For f => f.body == outer,
            .ForIn f => f.body == outer,
            .ForOf f => f.body == outer,
            .While b => b == outer,
            .DoWhile b => b == outer,
            .With b => b == outer,
            else => false,
        };
        const is_if_branch = switch (enc_kind) {
            .If parts => parts.yes == outer || parts.no == outer,
            else => false,
        };
        if (!is_loop_or_with && !is_if_branch && !(is_strict_text && is_labeled)) return;
        switch (declaration) {
            .Function f => {
                const is_err = is_loop_or_with
                    || is_labeled
                    || is_strict_text
                    || (_.host.fn_flags(ctx, file, f) & (FLAG_ASYNC | FLAG_GENERATOR)) != 0;
                if (is_err) _.host.early_error_at(ctx, file, meta.start, meta.loc_end, 1156, "function");
            }
            .Class => {
                const r = _.host.error_range_of_stmt(ctx, file, s);
                _.host.early_error_at(ctx, file, r.start, r.end, 1156, "class");
            }
        }
    }

    fn checkModuleSyntaxPosition(*_, file: FileId, s: StmtId, start: u32, code: u32) {
        const ctx = _.host.ctx;
        const ok = switch (_.host.parent_of_stmt(ctx, file, s)) { .File, .Module => true, else => false };
        if (!ok) _.host.early_grammar_error_at(ctx, file, start, 0, code);
    }

    fn checkImportAttributeValues(*_, file: FileId, s: StmtId) {
        const ctx = _.host.ctx;
        const attrs = _.host.statement_import_attributes(ctx, file, s) ?? return;
        const props = switch (_.host.expr_kind(ctx, file, attrs)) {
            .Object sp => sp,
            else => { return; }
        };
        const not_str_lit = EXPR_TEMPLATE_LITERAL | EXPR_PARENTHESIZED;
        let i: u32 = 0;
        while (i < props.len) : (i += 1) {
            const p: PropId = props.start + i;
            const value = _.host.prop_value(ctx, file, p) ?? continue;
            const kind = _.host.expr_kind(ctx, file, value);
            const is_string = kind == .String && (_.host.expr_flags(ctx, file, value) & not_str_lit) == 0;
            if (!is_string && kind != .Missing) {
                _.host.early_error_at(ctx, file, _.host.start_of(ctx, file, value), _.host.end_of_expr(ctx, file, value), 2858, null);
            }
        }
    }
}
