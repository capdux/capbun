// Source: bun-v1.5.0 src/sema/parser/parser/js_syntax.rs | Eco: standalone
//! `checkJSSyntax`: TypeScript-only syntax is parsed in a JavaScript file too, and reported as an error.

pub type StmtId = u32;
pub type ExprId = u32;
pub type FnId = u32;
pub type TypeNodeId = u32;
pub type ModifierId = u32;
pub type Flags = u32;

pub const FLAG_EXPORT: Flags = 1 << 0;
pub const FLAG_STATIC: Flags = 1 << 1;
pub const FLAG_ACCESSOR: Flags = 1 << 2;
pub const FLAG_ASYNC: Flags = 1 << 3;
pub const FLAG_DEFAULT: Flags = 1 << 4;
pub const FLAG_REPARSED: Flags = 1 << 5;
pub const FLAGS_JAVASCRIPT: Flags = FLAG_EXPORT | FLAG_STATIC | FLAG_ACCESSOR | FLAG_ASYNC | FLAG_DEFAULT | FLAG_REPARSED;

pub enum DiagnosticKind: u8 { Js, Other }
pub enum PropKind: u8 { Method, Other }
pub enum MemberKind: u8 { Property, Method, IndexSignature, Constructor, Other }

pub struct TextRange { start: u32 = 0, end: u32 = 0 }
pub struct Span { start: u32 = 0, len: u32 = 0 }
pub struct DeclError { at: TextRange, code: u32, what: []const u8 }
pub struct DecoratorPos { index: usize, range: TextRange }

pub union(enum) ModifierKind {
    Decorator: ExprId,
    Keyword: Flags,
}

pub struct Modifier { kind: ModifierKind, pos: u32 }

pub union(enum) StmtKind {
    Fn: FnId,
    Var: u32,
    Class: u32,
    Import: u32,
    ExportNamed: u32,
    ExportStar: bool,
    ExportDefault: u32,
    ImportEquals: u32,
    ExportAssign: u32,
    Interface: u32,
    Module: u32,
    Enum: u32,
    TypeAlias: u32,
    Other,
}

pub struct StmtInfo { kind: StmtKind, start: u32, end: u32 }
pub struct PropInfo { kind: PropKind, postfix_token: u32, value: ExprId, start: u32, end: u32 }
pub struct MemberInfo { kind: MemberKind, func: FnId, start: u32, end: u32, modifiers: Span }

pub struct JsFileView {
    ctx: *!? = null,
    fn_has_body: *const fn (*!?, FnId) bool,
    import_type_only: *const fn (*!?, u32) bool,
    export_named_type_only: *const fn (*!?, u32) bool,
    interface_name_pos: *const fn (*!?, u32) u32,
    module_name_pos: *const fn (*!?, u32) u32,
    module_specifies_module: *const fn (*!?, u32) bool,
    module_is_ident_name: *const fn (*!?, u32) bool,
    enum_name_pos: *const fn (*!?, u32) u32,
    type_alias_name_pos: *const fn (*!?, u32) u32,
    type_bounds: *const fn (*!?, TypeNodeId) TextRange?,
    type_id_at: *const fn (*!?, Span, u32) TypeNodeId,
    modifier_list: *const fn (*!?, Span) []const Modifier,
    modifier_text: *const fn (*!?, Flags) []const u8,
    end_of_expr: *const fn (*!?, ExprId) u32,
    stmt_get: *const fn (*!?, StmtId) StmtInfo?,
    stmt_modifiers: *const fn (*!?, StmtId) Span,
    is_external_module_indicator: *const fn (*!?, StmtId) bool,
    expr_fn_without_body: *const fn (*!?, ExprId) bool,
    fn_exists_without_body: *const fn (*!?, FnId) bool,
}

/// Returns the error for the declaration `stmt` as a whole: its range, code and argument.
pub fn js_declaration_error(file: JsFileView, stmt: StmtInfo): DeclError? {
    const whole = TextRange{ start: stmt.start, end: stmt.end };
    return switch (stmt.kind) {
        .Fn f => if (!file.fn_has_body(file.ctx, f)) DeclError{ at: whole, code: 8017, what: "" } else null,
        .Import i => if (file.import_type_only(file.ctx, i)) DeclError{ at: whole, code: 8006, what: "import type" } else null,
        .ExportNamed e => if (file.export_named_type_only(file.ctx, e)) DeclError{ at: whole, code: 8006, what: "export type" } else null,
        .ExportStar type_only => if (type_only) DeclError{ at: whole, code: 8006, what: "export type" } else null,
        .ImportEquals => DeclError{ at: whole, code: 8002, what: "" },
        .ExportAssign => DeclError{ at: whole, code: 8003, what: "" },
        .Interface i => DeclError{ at: TextRange{ start: file.interface_name_pos(file.ctx, i), end: 0 }, code: 8006, what: "interface" },
        .Module m => {
            const label: []const u8 = if (file.module_specifies_module(file.ctx, m)) "module" else "namespace";
            return DeclError{ at: TextRange{ start: file.module_name_pos(file.ctx, m), end: 0 }, code: 8006, what: label };
        }
        .Enum e => DeclError{ at: TextRange{ start: file.enum_name_pos(file.ctx, e), end: 0 }, code: 8006, what: "enum" },
        .TypeAlias a => DeclError{ at: TextRange{ start: file.type_alias_name_pos(file.ctx, a), end: 0 }, code: 8008, what: "" },
        else => null,
    };
}

pub struct JsSyntaxParser {
    ctx: *!? = null,
    file: JsFileView,
    is_javascript: bool = false,
    is_oxc: bool = false,
    src: []const u8 = "",
    has_type_ctx_fn: *const fn (*!?) bool,
    is_flow_fn: *const fn (*!?) bool,
    has_failed_fn: *const fn (*!?) bool,
    fail_fn: *const fn (*!?),
    flag_fn: *const fn (*!?, DiagnosticKind, u32, TextRange, []const u8),
    push_related_diag_fn: *const fn (*!?, TextRange, u32, TextRange, u32),
    inc_module_stmts_fn: *const fn (*!?),

    /// `jsErrorAtRange`. An end of 0 means the end of the token at the start.
    fn js_error(*_, at: TextRange, code: u32, what: []const u8) {
        if (_.is_javascript && !_.has_type_ctx_fn(_.ctx) && !_.is_flow_fn(_.ctx)) {
            _.flag_fn(_.ctx, .Js, code, at, what);
        }
    }

    /// `js_error` at a type.
    fn js_error_at_type(*_, ty: TypeNodeId, code: u32) {
        _.js_error_at_types(ty, ty, code);
    }

    fn js_error_at_types(*_, first: TypeNodeId, last: TypeNodeId, code: u32) {
        if (f := _.file.type_bounds(_.file.ctx, first)) {
            if (l := _.file.type_bounds(_.file.ctx, last)) {
                _.js_error(TextRange{ start: f.start, end: l.end }, code, "");
            }
        }
    }

    /// Reports type arguments.
    fn check_js_type_arguments(*_, list: Span) {
        if (_.is_javascript && list.len > 0) {
            const first = _.file.type_id_at(_.file.ctx, list, 0);
            const last = _.file.type_id_at(_.file.ctx, list, list.len - 1);
            _.js_error_at_types(first, last, 8011);
        }
    }

    /// Reports modifiers not in `ModifierFlagsJavaScript`. Also runs `check_js_decorators` if set.
    fn check_js_modifiers(*_, list: Span, decorators: bool) {
        const mods = _.file.modifier_list(_.file.ctx, list);
        let index: usize = 0;
        while (index < mods.len) : (index += 1) {
            const m = mods[index];
            switch (m.kind) {
                .Keyword flag => {
                    if ((FLAGS_JAVASCRIPT & flag) == 0) {
                        _.js_error(TextRange{ start: m.pos, end: 0 }, 8009, _.file.modifier_text(_.file.ctx, flag));
                    }
                }
                .Decorator => {}
            }
        }
        if (decorators) _.check_js_decorators(list, false);
    }

    /// `checkJSDecoratorSyntax` for a class declaration or a node with illegal decorators.
    fn check_js_decorators(*_, list: Span, is_class_declaration: bool) {
        if (_.has_failed_fn(_.ctx)) return;
        const modifiers = _.file.modifier_list(_.file.ctx, list);
        let first_dec: DecoratorPos? = null;
        let export_idx: usize? = null;
        let default_idx: usize? = null;
        let idx: usize = 0;
        while (idx < modifiers.len) : (idx += 1) {
            const m = modifiers[idx];
            switch (m.kind) {
                .Decorator e => {
                    if (first_dec == null) {
                        first_dec = DecoratorPos{
                            index: idx,
                            range: TextRange{ start: m.pos, end: _.file.end_of_expr(_.file.ctx, e) },
                        };
                    }
                }
                .Keyword kw => {
                    if (kw == FLAG_EXPORT && export_idx == null) export_idx = idx;
                    if (kw == FLAG_DEFAULT && default_idx == null) default_idx = idx;
                }
            }
        }
        if (first := first_dec) {
            if (!is_class_declaration) {
                if (_.is_flow_fn(_.ctx)) _.fail_fn(_.ctx) else _.js_error(first.range, 1206, "");
                return;
            }
            if (exp_i := export_idx) {
                if (first.index > exp_i) {
                    if (def_i := default_idx) {
                        if (first.index < def_i) _.js_error(first.range, 1206, "");
                    }
                    return;
                }
                let j: usize = exp_i + 1;
                while (j < modifiers.len) : (j += 1) {
                    switch (modifiers[j].kind) {
                        .Decorator e => {
                            const trailing = TextRange{ start: modifiers[j].pos, end: _.file.end_of_expr(_.file.ctx, e) };
                            _.push_related_diag_fn(_.ctx, trailing, 8038, first.range, 1486);
                            return;
                        }
                        .Keyword => {}
                    }
                }
            }
        }
    }

    /// Checks the declaration `id`.
    fn check_js_statement(*_, id: StmtId) {
        if (_.has_failed_fn(_.ctx)) return;
        if (stmt := _.file.stmt_get(_.file.ctx, id)) {
            if (_.is_oxc && _.file.is_external_module_indicator(_.file.ctx, id)) _.inc_module_stmts_fn(_.ctx);
            switch (stmt.kind) {
                .Module m => {
                    if (!_.file.module_is_ident_name(_.file.ctx, m)) return;
                    _.check_js_decorators(_.file.stmt_modifiers(_.file.ctx, id), false);
                }
                .Class => _.check_js_decorators(_.file.stmt_modifiers(_.file.ctx, id), true),
                .Var, .Fn, .Interface, .TypeAlias, .Enum, .ImportEquals, .Import,
                .ExportNamed, .ExportStar, .ExportDefault, .ExportAssign => {
                    _.check_js_decorators(_.file.stmt_modifiers(_.file.ctx, id), false);
                }
                .Other => { return; }
            }
            switch (stmt.kind) {
                .Fn, .Var, .Class => _.check_js_modifiers(_.file.stmt_modifiers(_.file.ctx, id), false),
                else => {}
            }
            if (decl_err := js_declaration_error(_.file, stmt)) {
                _.js_error(decl_err.at, decl_err.code, decl_err.what);
            }
        }
    }

    /// Checks a method or accessor in an object literal.
    fn check_js_object_method(*_, prop: PropInfo, modifiers: Span) {
        if (_.has_failed_fn(_.ctx)) return;
        const idx: usize = @intCast(prop.postfix_token);
        if (prop.kind == .Method && prop.postfix_token != 0 && idx < _.src.len && _.src[idx] == '?') {
            _.js_error(TextRange{ start: prop.postfix_token, end: 0 }, 8009, "?");
        }
        if (_.file.expr_fn_without_body(_.file.ctx, prop.value)) {
            _.js_error(TextRange{ start: prop.start, end: prop.end }, 8017, "");
        }
        _.check_js_modifiers(modifiers, false);
    }

    /// Checks a class member. `question` is the position of the `?` after its name.
    fn check_js_member(*_, member: MemberInfo, question: u32?) {
        if (_.has_failed_fn(_.ctx)) return;
        if ((member.kind == .Property || member.kind == .Method)) {
            if (q := question) _.js_error(TextRange{ start: q, end: 0 }, 8009, "?");
        }
        if (_.file.fn_exists_without_body(_.file.ctx, member.func)) {
            _.js_error(TextRange{ start: member.start, end: member.end }, 8017, "");
        }
        if (member.kind == .IndexSignature) {
            _.check_js_decorators(member.modifiers, false);
        } else {
            _.check_js_modifiers(member.modifiers, member.kind == .Constructor && !_.is_oxc);
        }
    }
}
