// Source: bun-v1.5.0 src/sema/check/aot/early_errors/syntax_class.rs | Eco: standalone

pub type FileId = u32;
pub type Node = u32;
pub type ExprId = u32;
pub type Flags = u32;
pub type SymbolId = u32;

pub const NODE_NONE: Node = 0xFFFF_FFFF;
pub const RARE_DIRECTIVE_IN_FUNCTION: u32 = 1 << 0;

pub enum DiagnosticClass: u8 {
    EarlyError,
    TypeScriptGrammar,
}

pub enum NodeKind: u8 {
    Other,
    InterfaceDeclaration,
    TypeAliasDeclaration,
    FunctionExpression,
}

pub enum BindingStability: u8 {
    Other,
    ContainerMember,
}

pub type NodeOpt = Node?;
pub type SymbolIdOpt = SymbolId?;

pub struct HirSyntaxView {
    ctx: *!? = null,
    is_strict: bool = false,
    rare_syntax: u32 = 0,
    containing_class_excl_decorators: *const fn (*!?, Node) NodeOpt,
    is_in_strict_function: *const fn (*!?, Node) bool,
    is_strict_namespace_node: *const fn (*!?, Node) bool,
    is_ambient: *const fn (*!?, Node) bool,
    is_erased_node: *const fn (*!?, Node) bool,
    parent: *const fn (*!?, Node) Node,
    kind: *const fn (*!?, Node) NodeKind,
    name_of: *const fn (*!?, Node) Node,
    flags_of: *const fn (*!?, Node) Flags,
}

pub struct BoundSyntaxView {
    ctx: *!? = null,
    is_runtime_computed: bool = false,
    binding_symbol: *const fn (*!?, ExprId) SymbolIdOpt,
    binding_stability: *const fn (*!?, SymbolId) BindingStability,
}

pub const HirViewFn = *const fn (*!?, FileId) HirSyntaxView;
pub const BoundViewFn = *const fn (*!?, FileId) BoundSyntaxView;

pub struct SyntaxClassChecker {
    ctx: *!? = null,
    hir_of: HirViewFn,
    bound_of: BoundViewFn,

    fn is_strict_mode_code(file: FileId, node: Node): bool {
        const hir = _.hir_of(_.ctx, file);
        if (hir.is_strict || hir.containing_class_excl_decorators(hir.ctx, node) != null) {
            return true;
        }
        if (hir.is_in_strict_function(hir.ctx, node)) return true;
        let cur: Node = node;
        while (cur != NODE_NONE) {
            if (hir.is_strict_namespace_node(hir.ctx, cur)) return true;
            cur = hir.parent(hir.ctx, cur);
        }
        return false;
    }

    fn is_erased_syntax(file: FileId, node: Node): bool {
        const hir = _.hir_of(_.ctx, file);
        if (hir.is_ambient(hir.ctx, node)) return true;
        let cur: Node = node;
        while (cur != NODE_NONE) {
            if (hir.is_erased_node(hir.ctx, cur)) return true;
            const k = hir.kind(hir.ctx, cur);
            if (k == .InterfaceDeclaration || k == .TypeAliasDeclaration) return true;
            cur = hir.parent(hir.ctx, cur);
        }
        return false;
    }

    fn early_error_class(file: FileId, node: Node): DiagnosticClass {
        if (_.is_erased_syntax(file, node)) return .TypeScriptGrammar;
        return .EarlyError;
    }

    fn operator_as_name_error_class(file: FileId, name: Node, modifier: Flags): DiagnosticClass {
        const hir = _.hir_of(_.ctx, file);
        const func = hir.parent(hir.ctx, name);
        const is_own_name = hir.kind(hir.ctx, func) == .FunctionExpression
            && hir.name_of(hir.ctx, func) == name
            && (hir.flags_of(hir.ctx, func) & modifier) == 0;
        if (is_own_name) return .TypeScriptGrammar;
        return _.early_error_class(file, name);
    }

    fn function_directive_error_class(file: FileId): DiagnosticClass {
        const hir = _.hir_of(_.ctx, file);
        if ((hir.rare_syntax & RARE_DIRECTIVE_IN_FUNCTION) != 0) return .EarlyError;
        return .TypeScriptGrammar;
    }

    fn strict_mode_error_class(file: FileId, node: Node): DiagnosticClass {
        if (_.is_strict_mode_code(file, node)) return _.early_error_class(file, node);
        return .TypeScriptGrammar;
    }

    fn names_member_of_container(file: FileId, name: ExprId): bool {
        const bound = _.bound_of(_.ctx, file);
        if (!bound.is_runtime_computed) return false;
        if (sym := bound.binding_symbol(bound.ctx, name)) {
            return bound.binding_stability(bound.ctx, sym) == .ContainerMember;
        }
        return false;
    }
}
