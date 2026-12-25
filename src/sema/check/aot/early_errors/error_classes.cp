// Source: bun-v1.5.0 src/sema/check/aot/early_errors/error_classes.rs | Eco: standalone
//! Classification of early errors vs TypeScript grammar vs semantic diagnostics.

pub type FileId = u32;
pub type Node = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type MemberId = u32;
pub type ClassId = u32;
pub type FnId = u32;
pub type Atom = u32;
pub type Flags = u32;

pub const NODE_NONE: Node = 0xFFFF_FFFF;
pub const FN_NONE: FnId = 0xFFFF_FFFF;
pub const ATOM_CONSTRUCTOR: Atom = 1;
pub const ATOM_ASYNC: Atom = 2;
pub const FLAG_STATIC: Flags = 1 << 0;
pub const FLAG_ASYNC: Flags = 1 << 1;
pub const FLAG_GENERATOR: Flags = 1 << 2;

pub enum DiagnosticClass: u8 {
    EarlyError,
    TypeScriptGrammar,
    Semantic,

    static fn early_error_if(cond: bool, fallback: DiagnosticClass): DiagnosticClass {
        return if (cond) .EarlyError else fallback;
    }
}

pub enum NodeKind: u8 {
    Identifier,
    StringLiteral,
    CallExpression,
    ArrowFunction,
    ObjectLiteralExpression,
    Constructor,
    MethodDeclaration,
    GetAccessor,
    SetAccessor,
    PropertyDeclaration,
    ClassStaticBlockDeclaration,
    EnumDeclaration,
    ComputedPropertyName,
    ModuleDeclaration,
    SourceFile,
    Other,
}

pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum MemberKind: u8 { Constructor, Other }
pub enum FnBody: u8 { None, Block, Expr }

pub union(enum) Decl {
    Var: u32,
    Class: ClassId,
    Fn: FnId,
    Member: MemberId,
    ExportSpec: u32,
    ExportStarAs: StmtId,
    ExportExpr: StmtId,
    Other,
}

pub struct FileDecl { file: FileId, decl: Decl }

pub struct HirErrorClassView {
    ctx: *!? = null,
    text: []const u8 = "",
    kind: *const fn (*!?, Node) NodeKind,
    parent: *const fn (*!?, Node) Node,
    name_of: *const fn (*!?, Node) Node,
    node_of_member: *const fn (*!?, MemberId) Node,
    node_of_expr: *const fn (*!?, ExprId) Node,
    node_of_stmt: *const fn (*!?, StmtId) Node,
    expression_of: *const fn (*!?, Node) Node,
    get_super_container: *const fn (*!?, Node) Node,
    get_this_container: *const fn (*!?, Node) Node,
    class_of: *const fn (*!?, Node) ClassId?,
    class_has_extends: *const fn (*!?, ClassId) bool,
    is_static_node: *const fn (*!?, Node) bool,
    is_in_type_query: *const fn (*!?, Node) bool,
    member_is_constructor_atom: *const fn (*!?, MemberId) bool,
    member_flags: *const fn (*!?, MemberId) Flags,
    member_kind: *const fn (*!?, MemberId) MemberKind,
    member_func: *const fn (*!?, MemberId) FnId,
    fn_flags: *const fn (*!?, FnId) Flags,
    fn_body: *const fn (*!?, FnId) FnBody,
    fn_has_body: *const fn (*!?, FnId) bool,
    stmt_for_of_non_await_left: *const fn (*!?, StmtId) StmtId?,
    stmt_expr_target: *const fn (*!?, StmtId) ExprId?,
    expr_is_async_ident: *const fn (*!?, ExprId) bool,
    is_parenthesized: *const fn (*!?, ExprId) bool,
    stmt_labeled_body: *const fn (*!?, StmtId) StmtId?,
    stmt_first_var_kind: *const fn (*!?, StmtId) VarKind?,
    stmt_fn: *const fn (*!?, StmtId) FnId?,
    stmt_is_labeled_early_decl: *const fn (*!?, StmtId) bool,
    stmt_is_export_star_runtime: *const fn (*!?, StmtId) bool,
    stmt_is_export_default: *const fn (*!?, StmtId) bool,
    export_spec_is_runtime: *const fn (*!?, u32) bool,
}

pub fn has_literal_property_name(hir: HirErrorClassView, member: MemberId): bool {
    const k = hir.kind(hir.ctx, hir.name_of(hir.ctx, hir.node_of_member(hir.ctx, member)));
    return k == .Identifier || k == .StringLiteral;
}

pub fn is_instance_constructor_name(hir: HirErrorClassView, member: MemberId): bool {
    return hir.member_is_constructor_atom(hir.ctx, member)
        && (hir.member_flags(hir.ctx, member) & FLAG_STATIC) == 0
        && has_literal_property_name(hir, member);
}

fn is_word_at(text: []const u8, pos: usize, word: []const u8): bool {
    return pos + word.len <= text.len && std.mem.eql(u8, text[pos .. pos + word.len], word);
}

fn has_ancestor_before(hir: HirErrorClassView, start: Node, stop: Node, target_kind: NodeKind): bool {
    let cur = start;
    while (cur != NODE_NONE && cur != stop) {
        if (hir.kind(hir.ctx, cur) == target_kind) return true;
        cur = hir.parent(hir.ctx, cur);
    }
    return false;
}

pub struct ErrorClassChecker {
    ctx: *!? = null,
    hir_of: *const fn (*!?, FileId) HirErrorClassView,
    early_error_class_fn: *const fn (*!?, FileId, Node) DiagnosticClass,
    is_compiled_as_commonjs_fn: *const fn (*!?, FileId) bool,
    start_of_expr_fn: *const fn (*!?, FileId, ExprId) u32,
    strict_mode_error_class_fn: *const fn (*!?, FileId, Node) DiagnosticClass,
    is_in_ambient_context_fn: *const fn (*!?, FileDecl) bool,
    class_of_code_fn: *const fn (*!?, u32) DiagnosticClass,

    fn special_constructor_error_class(file: FileId, member: MemberId): DiagnosticClass {
        const hir = _.hir_of(_.ctx, file);
        if (is_instance_constructor_name(hir, member)) {
            return _.early_error_class_fn(_.ctx, file, hir.name_of(hir.ctx, hir.node_of_member(hir.ctx, member)));
        }
        return .Semantic;
    }

    static fn super_early_error_code(hir: HirErrorClassView, sup: Node): u32? {
        const sup_parent = hir.parent(hir.ctx, sup);
        const is_call = hir.kind(hir.ctx, sup_parent) == .CallExpression && hir.expression_of(hir.ctx, sup_parent) == sup;
        let container = hir.get_super_container(hir.ctx, sup);
        while (hir.kind(hir.ctx, container) == .ArrowFunction) {
            container = hir.get_super_container(hir.ctx, container);
        }
        const c_parent = hir.parent(hir.ctx, container);
        const cls = hir.class_of(hir.ctx, c_parent);
        const is_in_object_literal = hir.kind(hir.ctx, c_parent) == .ObjectLiteralExpression;
        const ck = hir.kind(hir.ctx, container);
        const is_legal = if (is_call) (ck == .Constructor && !hir.is_static_node(hir.ctx, container)) else ((cls != null || is_in_object_literal) && switch (ck) {
            .MethodDeclaration, .GetAccessor, .SetAccessor, .PropertyDeclaration, .ClassStaticBlockDeclaration, .Constructor => true,
            else => false,
        });
        if (is_legal && has_ancestor_before(hir, sup, container, .EnumDeclaration)) return 2338;
        if (is_legal) {
            if (is_call) {
                if (c := cls) {
                    if (!hir.class_has_extends(hir.ctx, c)) return 2335;
                }
            }
            return null;
        }
        if (has_ancestor_before(hir, sup, container, .ComputedPropertyName)) return 2466;
        if (is_call) return 2337;
        if (cls == null && !is_in_object_literal) return 2660;
        return 2338;
    }

    static fn super_error_class(hir: HirErrorClassView, sup: Node): DiagnosticClass {
        return DiagnosticClass.early_error_if(ErrorClassChecker.super_early_error_code(hir, sup) != null, .Semantic);
    }

    fn is_new_target_outside_function(file: FileId, e: ExprId): bool {
        const hir = _.hir_of(_.ctx, file);
        let container = hir.get_this_container(hir.ctx, hir.node_of_expr(hir.ctx, e));
        while (true) {
            const k = hir.kind(hir.ctx, container);
            if (k != .ModuleDeclaration && k != .EnumDeclaration) break;
            container = hir.get_this_container(hir.ctx, container);
        }
        return hir.kind(hir.ctx, container) == .SourceFile && !_.is_compiled_as_commonjs_fn(_.ctx, file);
    }

    static fn is_in_class_initializer(hir: HirErrorClassView, node: Node): bool {
        const k = hir.kind(hir.ctx, hir.get_this_container(hir.ctx, node));
        return (k == .PropertyDeclaration || k == .ClassStaticBlockDeclaration) && !hir.is_in_type_query(hir.ctx, node);
    }

    fn is_for_async_of(file: FileId, statement: StmtId): bool {
        const hir = _.hir_of(_.ctx, file);
        if (left := hir.stmt_for_of_non_await_left(hir.ctx, statement)) {
            if (target := hir.stmt_expr_target(hir.ctx, left)) {
                return hir.expr_is_async_ident(hir.ctx, target)
                    && !hir.is_parenthesized(hir.ctx, target)
                    && is_word_at(hir.text, @intCast(_.start_of_expr_fn(_.ctx, file, target)), "async");
            }
        }
        return false;
    }

    fn strict_mode_statement_error_class(file: FileId, statement: StmtId): DiagnosticClass {
        const hir = _.hir_of(_.ctx, file);
        if (body := hir.stmt_labeled_body(hir.ctx, statement)) return _.labeled_declaration_error_class(file, body);
        return _.strict_mode_error_class_fn(_.ctx, file, hir.node_of_stmt(hir.ctx, statement));
    }

    fn labeled_declaration_error_class(file: FileId, body: StmtId): DiagnosticClass {
        const hir = _.hir_of(_.ctx, file);
        if (vk := hir.stmt_first_var_kind(hir.ctx, body)) {
            return if (vk == .Var) .TypeScriptGrammar else .EarlyError;
        }
        if (func := hir.stmt_fn(hir.ctx, body)) {
            const is_async_or_gen = (hir.fn_flags(hir.ctx, func) & (FLAG_ASYNC | FLAG_GENERATOR)) != 0;
            return DiagnosticClass.early_error_if(is_async_or_gen, .TypeScriptGrammar);
        }
        if (hir.stmt_is_labeled_early_decl(hir.ctx, body)) return .EarlyError;
        return .TypeScriptGrammar;
    }

    fn is_instance_constructor_implementation(declaration: FileDecl): bool {
        const hir = _.hir_of(_.ctx, declaration.file);
        const matches_ctor = switch (declaration.decl) {
            .Member member => hir.member_kind(hir.ctx, member) == .Constructor
                && (hir.member_flags(hir.ctx, member) & FLAG_STATIC) == 0
                && hir.member_func(hir.ctx, member) != FN_NONE
                && hir.fn_has_body(hir.ctx, hir.member_func(hir.ctx, member)),
            else => false,
        };
        return matches_ctor && !_.is_in_ambient_context_fn(_.ctx, declaration);
    }

    fn duplicate_implementation_class(declarations: []const FileDecl, declaration: FileDecl, code: u32): DiagnosticClass {
        let ctor_count: usize = 0;
        if (code == 2392 && _.is_instance_constructor_implementation(declaration)) {
            for (item of declarations) {
                if (_.is_instance_constructor_implementation(item)) ctor_count += 1;
            }
        }
        return DiagnosticClass.early_error_if(ctor_count > 1, _.class_of_code_fn(_.ctx, code));
    }

    fn is_runtime_export_declaration(declaration: FileDecl): bool {
        const hir = _.hir_of(_.ctx, declaration.file);
        const is_export = switch (declaration.decl) {
            .Var, .Class => true,
            .Fn func => hir.fn_body(hir.ctx, func) != .None,
            .ExportSpec spec => hir.export_spec_is_runtime(hir.ctx, spec),
            .ExportStarAs stmt => hir.stmt_is_export_star_runtime(hir.ctx, stmt),
            .ExportExpr stmt => hir.stmt_is_export_default(hir.ctx, stmt),
            else => false,
        };
        return is_export && !_.is_in_ambient_context_fn(_.ctx, declaration);
    }
}
