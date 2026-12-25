// Source: bun-v1.5.0 src/sema/module_format/esm_syntax.rs | Eco: standalone
//! Detects ESM syntax (`import`, `export`, top-level `await`, `import.meta`) in HIR statements and files.

pub type StmtId = u32;
pub type ExprId = u32;

/// Output/detected module format (shared with `module_format.cp`).
pub enum ModuleFormat: u8 {
    Esm,
    CommonJs,
}

/// Strongest ESM syntax observed in a statement or file (`None < ImportOrImportMeta < ExportOrTopLevelAwait`).
pub enum EsmSyntax: u8 {
    None = 0,
    ImportOrImportMeta = 1,
    ExportOrTopLevelAwait = 2,

    fn rank(): u8 {
        return @intFromEnum(_);
    }

    static fn max(a: EsmSyntax, b: EsmSyntax): EsmSyntax {
        return if (a.rank() >= b.rank()) a else b;
    }
}

/// Bitmask for `ExprFlags::WRITTEN_FOR_DEFINE`.
pub const EXPR_FLAG_WRITTEN_FOR_DEFINE: u32 = 1;

/// Minimal statement metadata required by `statementEsmSyntax`.
pub struct HirStmtInfo {
    start: u32 = 0,
    is_import: bool = false,
    is_export_declaration: bool = false,
}

/// Minimal expression metadata required by `fileEsmSyntax`.
pub struct HirExprInfo {
    is_import_meta: bool = false,
    flags: u32 = 0,
}

pub const IsInJsdocFn = *const fn (*!?, u32) bool;
pub const FindMarkedFormatFn = *const fn (*!?, []const u8) ModuleFormat?;
pub const ExprFlagsFn = *const fn (*!?, ExprId) u32;

/// Standalone read-only view of `hir::File` for ESM syntax detection.
pub struct HirFileView {
    ctx: *!? = null,
    text: []const u8 = "",
    body: []const StmtId = [],
    stmts: []const HirStmtInfo = [],
    exprs: []const HirExprInfo = [],
    has_written_top_level_await: bool = false,
    marked_format: ModuleFormat? = null,
    is_in_jsdoc_fn: IsInJsdocFn? = null,
    find_marked_format_fn: FindMarkedFormatFn? = null,
    expr_flags_fn: ExprFlagsFn? = null,

    fn isInJsdoc(offset: u32): bool {
        if (f := _.is_in_jsdoc_fn) return f(_.ctx, offset);
        return false;
    }

    fn findMarkedFormat(): ModuleFormat? {
        if (f := _.find_marked_format_fn) return f(_.ctx, _.text);
        return _.marked_format;
    }

    fn exprFlags(id: ExprId): u32 {
        if (f := _.expr_flags_fn) return f(_.ctx, id);
        const idx: usize = @intCast(id);
        if (idx >= _.exprs.len) return 0;
        return _.exprs[idx].flags;
    }
}

/// Classifies a single top-level statement's ESM syntax contribution.
pub fn statementEsmSyntax(hir: HirFileView, stmt: StmtId): EsmSyntax {
    const idx: usize = @intCast(stmt);
    if (idx >= hir.stmts.len) return .None;
    const entry = hir.stmts[idx];
    if (entry.is_export_declaration) {
        return .ExportOrTopLevelAwait;
    }
    if (!entry.is_import || hir.isInJsdoc(entry.start)) {
        return .None;
    }
    return .ImportOrImportMeta;
}

/// Determines the strongest ESM syntax present across the entire HIR file.
pub fn fileEsmSyntax(hir: HirFileView): EsmSyntax {
    if (marked := hir.findMarkedFormat()) {
        if (marked == .Esm) return .ExportOrTopLevelAwait;
    }
    if (hir.has_written_top_level_await) {
        return .ExportOrTopLevelAwait;
    }
    let strongest: EsmSyntax = .None;
    for (stmt of hir.body) {
        strongest = EsmSyntax.max(strongest, statementEsmSyntax(hir, stmt));
    }
    if (strongest == .None) {
        let id: usize = 0;
        while (id < hir.exprs.len) : (id += 1) {
            const expr = hir.exprs[id];
            const expr_id: ExprId = @intCast(id);
            if (expr.is_import_meta && (hir.exprFlags(expr_id) & EXPR_FLAG_WRITTEN_FOR_DEFINE) == 0) {
                return .ImportOrImportMeta;
            }
        }
    }
    return strongest;
}
