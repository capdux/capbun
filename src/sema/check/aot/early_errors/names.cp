// Source: bun-v1.5.0 src/sema/check/aot/early_errors/names.rs | Eco: standalone

pub type FileId = u32;
pub type Node = u32;
pub type Atom = u32;
pub type Flags = u32;
pub const NODE_NONE: Node = 0xFFFF_FFFF;
pub const ATOM_AWAIT: Atom = 1;
pub const ATOM_YIELD: Atom = 2;
pub const ATOM_EVAL: Atom = 3;
pub const ATOM_ARGUMENTS: Atom = 4;
pub const FLAGS_ASYNC: Flags = 1 << 0;
pub const FLAGS_GENERATOR: Flags = 1 << 1;

pub enum DiagnosticClass: u8 { EarlyError, TypeScriptGrammar }
pub enum NodeKind: u8 { Other, ArrowFunction, FunctionLike, BinaryExpression, PostfixUnaryExpression, PrefixUnaryExpression }
pub enum NodeDataKind: u8 { Other, Param, StmtEnum, StmtModule, ImportSpec, ImportPart, Expr }

pub struct HirNamesView {
    ctx: *!? = null,
    keyword_identifiers: *const fn (*!?) []const Node,
    is_identifier_name: *const fn (*!?, Node) bool,
    is_ambient: *const fn (*!?, Node) bool,
    text: *const fn (*!?, Node) Atom,
    start: *const fn (*!?, Node) u32,
    is_in_known_evaluation: *const fn (*!?, u32) bool,
    yield_context: *const fn (*!?, Node) bool,
    await_context_ok_true: *const fn (*!?, Node) bool,
    parent: *const fn (*!?, Node) Node,
    kind: *const fn (*!?, Node) NodeKind,
    flags: *const fn (*!?, Node) Flags,
    is_param_without_parens: *const fn (*!?, Node, Node) bool,
    is_evaluated_text: *const fn (*!?, Node) bool,
    data_kind: *const fn (*!?, Node) NodeDataKind,
    name_of: *const fn (*!?, Node) Node,
    is_runtime_decl_name: *const fn (*!?, Node) bool,
    expr_of: *const fn (*!?, Node) u32,
}
pub struct BoundNamesView { ctx: *!? = null, is_store_target: *const fn (*!?, u32) bool }

pub struct NameEarlyErrorChecker {
    ctx: *!? = null,
    hir_of: *const fn (*!?, FileId) HirNamesView,
    bound_of: *const fn (*!?, FileId) BoundNamesView,
    is_in_compile_build: *const fn (*!?, FileId) bool,
    is_compiled_as_commonjs: *const fn (*!?, FileId) bool,
    operator_as_name_error_class: *const fn (*!?, FileId, Node, Flags) DiagnosticClass,
    declaration_name_at: *const fn (*!?, FileId, u32) []const u8,
    early_error_bytes: *const fn (*!?, FileId, Node, u32, []const u8),
    early_error_atom: *const fn (*!?, FileId, Node, u32, Atom),
    is_strict_mode_code: *const fn (*!?, FileId, Node) bool,
    strict_mode_message: *const fn (*!?, FileId, Node, u32, u32, u32) u32,
    fn check_reserved_name_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const is_runtime_module = _.is_in_compile_build(_.ctx, file) && !_.is_compiled_as_commonjs(_.ctx, file);
        for (node of hir.keyword_identifiers(hir.ctx)) {
            if (hir.is_identifier_name(hir.ctx, node) || hir.is_ambient(hir.ctx, node)) continue;
            const atom = hir.text(hir.ctx, node);
            let code: u32 = 0;
            if (atom == ATOM_AWAIT) {
                if (is_runtime_module && !hir.is_in_known_evaluation(hir.ctx, hir.start(hir.ctx, node))) code = 1262;
                else if (is_parameter_of_async_arrow_function(hir, node) || is_in_arrow_parameters_in(hir, node, is_await_context)) code = 1359;
            } else if (atom == ATOM_YIELD) {
                if (hir.yield_context(hir.ctx, node)) {
                    if (_.operator_as_name_error_class(_.ctx, file, node, FLAGS_GENERATOR) == .EarlyError) code = 1359;
                } else if (is_in_arrow_parameters_in(hir, node, is_yield_context)) code = 1359;
            }
            if (code == 0) continue;
            _.early_error_bytes(_.ctx, file, node, code, _.declaration_name_at(_.ctx, file, hir.start(hir.ctx, node)));
        }
    }
    fn check_eval_or_arguments_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        for (name of hir.keyword_identifiers(hir.ctx)) {
            const atom = hir.text(hir.ctx, name);
            if ((atom == ATOM_EVAL || atom == ATOM_ARGUMENTS)
                && (is_enum_namespace_or_import_name(hir, name) || is_indirect_store_target(hir, bound, name))
                && _.is_strict_mode_code(_.ctx, file, name))
            {
                const code = _.strict_mode_message(_.ctx, file, hir.parent(hir.ctx, name), 1210, 1215, 1100);
                _.early_error_atom(_.ctx, file, name, code, atom);
            }
        }
    }
}

fn is_parameter_of_async_arrow_function(hir: HirNamesView, name: Node): bool {
    const param = hir.parent(hir.ctx, name);
    const func = hir.parent(hir.ctx, param);
    return hir.kind(hir.ctx, func) == .ArrowFunction
        && (hir.flags(hir.ctx, func) & FLAGS_ASYNC) != 0
        && hir.is_param_without_parens(hir.ctx, func, param);
}
fn is_await_context(hir: HirNamesView, node: Node): bool { return hir.await_context_ok_true(hir.ctx, node); }
fn is_yield_context(hir: HirNamesView, node: Node): bool { return hir.yield_context(hir.ctx, node); }

fn is_in_arrow_parameters_in(hir: HirNamesView, node: Node, is_ctx: *const fn (HirNamesView, Node) bool): bool {
    let below = node;
    let above = hir.parent(hir.ctx, node);
    while (above != NODE_NONE) {
        const k = hir.kind(hir.ctx, above);
        if (k == .ArrowFunction || k == .FunctionLike) break;
        if (hir.is_evaluated_text(hir.ctx, below)) return false;
        below = above;
        above = hir.parent(hir.ctx, above);
    }
    return above != NODE_NONE && hir.kind(hir.ctx, above) == .ArrowFunction
        && hir.data_kind(hir.ctx, below) == .Param
        && (is_ctx(hir, above) || is_in_arrow_parameters_in(hir, above, is_ctx));
}

fn is_enum_namespace_or_import_name(hir: HirNamesView, name: Node): bool {
    const decl = hir.parent(hir.ctx, name);
    if (hir.name_of(hir.ctx, decl) != name) return false;
    return switch (hir.data_kind(hir.ctx, decl)) {
        .StmtEnum, .StmtModule, .ImportSpec, .ImportPart => hir.is_runtime_decl_name(hir.ctx, decl),
        .Other, .Param, .Expr => false,
    };
}

fn is_indirect_store_target(hir: HirNamesView, bound: BoundNamesView, name: Node): bool {
    if (hir.data_kind(hir.ctx, name) != .Expr) return false;
    const pk = hir.kind(hir.ctx, hir.parent(hir.ctx, name));
    const is_operand = pk == .BinaryExpression || pk == .PostfixUnaryExpression || pk == .PrefixUnaryExpression;
    return bound.is_store_target(bound.ctx, hir.expr_of(hir.ctx, name)) && !is_operand;
}
