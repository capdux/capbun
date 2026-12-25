// Source: bun-v1.5.0 src/sema/check/aot/early_errors.rs | Eco: standalone

pub type FileId = u32;

pub enum FileKind: u8 {
    Declaration,
    Json,
    Code,
}

pub struct HirHeader {
    kind: FileKind = .Code,
    has_parse_diagnostics: bool = false,
}

pub const HirHeaderFn = *const fn (*!?, FileId) HirHeader;
pub const EarlyErrorPassFn = *const fn (*!?, FileId) void;
pub const StrictModePassFn = *const fn (*!?, FileId, bool) void;

/// Early-error pass dispatcher mirroring `Checker::check_early_errors`.
pub struct EarlyErrorChecker {
    ctx: *!? = null,
    hir_header: HirHeaderFn,
    check_redeclaration: EarlyErrorPassFn,
    check_import_redeclaration: EarlyErrorPassFn,
    check_constant_assignment: EarlyErrorPassFn,
    check_namespace_member_assignment: EarlyErrorPassFn,
    check_export: EarlyErrorPassFn,
    check_statement: EarlyErrorPassFn,
    check_function: EarlyErrorPassFn,
    check_class: EarlyErrorPassFn,
    check_binding_pattern: EarlyErrorPassFn,
    check_reserved_name: EarlyErrorPassFn,
    check_strict_mode: StrictModePassFn,
    check_strict_mode_statements: EarlyErrorPassFn,
    check_eval_or_arguments: EarlyErrorPassFn,
    check_expression: EarlyErrorPassFn,
    check_typescript_syntax: EarlyErrorPassFn,

    fn check_early_errors(*_, file: FileId) {
        const hdr = _.hir_header(_.ctx, file);
        if (hdr.kind == .Declaration || hdr.kind == .Json) return;
        _.check_redeclaration(_.ctx, file);
        _.check_import_redeclaration(_.ctx, file);
        _.check_constant_assignment(_.ctx, file);
        _.check_namespace_member_assignment(_.ctx, file);
        _.check_export(_.ctx, file);
        _.check_statement(_.ctx, file);
        _.check_function(_.ctx, file);
        _.check_class(_.ctx, file);
        _.check_binding_pattern(_.ctx, file);
        _.check_reserved_name(_.ctx, file);
        _.check_strict_mode(_.ctx, file, !hdr.has_parse_diagnostics);
        _.check_strict_mode_statements(_.ctx, file);
        _.check_eval_or_arguments(_.ctx, file);
        _.check_expression(_.ctx, file);
        _.check_typescript_syntax(_.ctx, file);
    }
}
