// Source: bun-v1.5.0 src/sema/module_format/decide.rs | Eco: standalone
//! Decides whether a module is ESM or CommonJS from transpiler marks, syntax, bindings, and statements.

pub type ExprId = u32;
pub type StmtId = u32;
pub type PatId = u32;
pub type SymbolId = u32;
pub type CaseId = u32;
pub type ImportId = u32;

pub const STMT_NONE: StmtId = 0xFFFF_FFFF;
pub const CJS_EVIDENCE_NONE: u8 = 0;
pub const CJS_EVIDENCE_MODULE: u8 = 1 << 0;
pub const CJS_EVIDENCE_EXPORTS: u8 = 1 << 1;
pub const CJS_EVIDENCE_WITH_STATEMENT: u8 = 1 << 2;
pub const CJS_EVIDENCE_TOP_LEVEL_RETURN: u8 = 1 << 3;
pub const FLAG_AMBIENT: u32 = 1 << 0;

pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum EsmSyntax: u8 { None, ImportOnly, ExportOrTopLevelAwait }
pub enum CommonJsVariable: u8 { Module, Exports, Require, Filename, Dirname }
pub enum VarKind: u8 { Var, Let, Const }
pub enum BinOp: u8 { Comma, Other }

pub union(enum) Binding { Symbol: SymbolId, CommonJs: CommonJsVariable, Other: void }
pub union(enum) Decl { Var: PatId, Other: void }
pub union(enum) Parent { None: void, File: void, Stmt: StmtId, Case: CaseId, Other: void }
pub struct AssignInfo { target: ExprId = 0, value: ExprId = 0 }
pub struct BinaryInfo { op: BinOp = .Other, left: ExprId = 0, right: ExprId = 0 }
pub union(enum) ExprKind { Ident: void, Dot: ExprId, Index: ExprId, Unwrap: ExprId, Assign: AssignInfo, Binary: BinaryInfo, Other: void }
pub union(enum) StmtKind { Expr: ExprId, If: void, While: void, DoWhile: void, Return: void, With: void, ExportAssign: void, Import: ImportId, Other: void }
pub union(enum) PatKind { Missing: void, Ident: void, Children: []const PatId }
pub struct VarDeclInfo { kind: VarKind = .Var, flags: u32 = 0, pat: PatId = 0 }
pub struct IdentBinding { ident: ExprId = 0, binding: Binding = .Other }
pub struct RedeclaredVar { symbol: SymbolId = 0, variable: CommonJsVariable = .Module }
pub struct FoldError { evidence: u8 = 0, stmt: StmtId = 0 }

pub struct FormatByDeclaredType {
    esm: ModuleFormat = .Esm,
    commonjs: ModuleFormat = .CommonJs,
    unknown: ModuleFormat = .Esm,
    static fn decidedByText(format: ModuleFormat): FormatByDeclaredType {
        return FormatByDeclaredType{ esm: format, commonjs: format, unknown: format };
    }
}

pub struct FormatDecision {
    formats: FormatByDeclaredType = FormatByDeclaredType{},
    error_val: FoldError? = null,
}

struct VariableUses { evidence: u8 = CJS_EVIDENCE_NONE, uses_require_or_path: bool = false }

struct DeclaringScope {
    symbol: SymbolId = 0,
    variable: CommonJsVariable = .Module,
    start: u32 = 0,
    end: u32 = 0,
    has_live_declaration: bool = false,
    is_taken_for_variable_of_file: bool = false,
}

struct ScopeList {
    ptr: ([*]DeclaringScope!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const DeclaringScope { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]DeclaringScope = undefined; return e[0..0]; }
    fn mutSlice(*_): []DeclaringScope { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]DeclaringScope = undefined; return e[0..0]; }
    fn push(*_, item: DeclaringScope) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (_.ptr != null) std.heap.c_allocator.realloc(_.ptr.?[0.._.cap_val], nc) catch @panic("OOM")
                    else std.heap.c_allocator.alloc(DeclaringScope, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn sortByStart(*_) {
        let items = _.mutSlice();
        let i: usize = 1;
        while (i < items.len) : (i += 1) {
            const key = items[i];
            let j = i;
            while (j > 0 && items[j - 1].start > key.start) { items[j] = items[j - 1]; j -= 1; }
            items[j] = key;
        }
    }
    ~init() { unsafe { if (p := _.ptr) { std.heap.c_allocator.free(p[0.._.cap_val]); _.ptr = null; _.len_val = 0; _.cap_val = 0; } } }
}

pub struct HirDecideView {
    ctx: *!? = null,
    text: []const u8 = "",
    body: []const StmtId = [],
    expr_count: usize = 0,
    stmt_count: usize = 0,
    var_decls: []const VarDeclInfo = [],
    has_written_tla: bool = false,
    has_use_strict: bool = false,
    file_esm: EsmSyntax = .None,
    find_transpiled_mark_fn: (*const fn (*!?, []const u8) usize?)? = null,
    is_marked_cjs_fn: (*const fn (*!?, u8) bool)? = null,
    stmt_esm_syntax_fn: (*const fn (*!?, StmtId) EsmSyntax)? = null,
    expr_kind_fn: (*const fn (*!?, ExprId) ExprKind)? = null,
    expr_pos_fn: (*const fn (*!?, ExprId) u32)? = null,
    stmt_kind_fn: (*const fn (*!?, StmtId) StmtKind)? = null,
    stmt_start_fn: (*const fn (*!?, StmtId) u32)? = null,
    stmt_end_fn: (*const fn (*!?, StmtId) u32)? = null,
    pat_kind_fn: (*const fn (*!?, PatId) PatKind)? = null,
    import_stmt_fn: (*const fn (*!?, ImportId) StmtId)? = null,
    is_runtime_import_fn: (*const fn (*!?, ImportId) bool)? = null,

    fn findTranspiledMark(text: []const u8): usize? { if (f := _.find_transpiled_mark_fn) return f(_.ctx, text); return null; }
    fn isMarkedCommonJs(ch: u8): bool { if (f := _.is_marked_cjs_fn) return f(_.ctx, ch); return false; }
    fn stmtEsmSyntax(stmt: StmtId): EsmSyntax { if (f := _.stmt_esm_syntax_fn) return f(_.ctx, stmt); return .None; }
    fn exprKind(id: ExprId): ExprKind { if (f := _.expr_kind_fn) return f(_.ctx, id); return .Other; }
    fn exprPos(id: ExprId): u32 { if (f := _.expr_pos_fn) return f(_.ctx, id); return 0; }
    fn stmtKind(id: StmtId): StmtKind { if (f := _.stmt_kind_fn) return f(_.ctx, id); return .Other; }
    fn stmtStart(id: StmtId): u32 { if (f := _.stmt_start_fn) return f(_.ctx, id); return 0; }
    fn stmtEnd(id: StmtId): u32 { if (f := _.stmt_end_fn) return f(_.ctx, id); return 0; }
    fn patKind(id: PatId): PatKind { if (f := _.pat_kind_fn) return f(_.ctx, id); return .Missing; }
    fn importStmt(id: ImportId): StmtId { if (f := _.import_stmt_fn) return f(_.ctx, id); return 0; }
    fn isRuntimeImport(id: ImportId): bool { if (f := _.is_runtime_import_fn) return f(_.ctx, id); return false; }
}

pub struct BoundDecideView {
    ctx: *!? = null,
    ident_bindings: []const IdentBinding = [],
    redeclared_cjs: []const RedeclaredVar = [],
    var_stmt: []const StmtId = [],
    case_stmt: []const StmtId = [],
    ns_export_assigns: []const StmtId = [],
    find_main_module_cmp_fn: (*const fn (*!?, ExprId) ExprId?)? = null,
    is_evaluated_ident_fn: (*const fn (*!?, ExprId) bool)? = null,
    binding_fn: (*const fn (*!?, ExprId) Binding)? = null,
    is_appended_symbol_fn: (*const fn (*!?, SymbolId) bool)? = null,
    symbol_decls_fn: (*const fn (*!?, SymbolId) []const Decl)? = null,
    declared_symbol_fn: (*const fn (*!?, PatId) SymbolId)? = null,
    parent_of_stmt_fn: (*const fn (*!?, StmtId) Parent)? = null,

    fn findMainModuleComparison(id: ExprId): ExprId? { if (f := _.find_main_module_cmp_fn) return f(_.ctx, id); return null; }
    fn isEvaluatedIdent(id: ExprId): bool { if (f := _.is_evaluated_ident_fn) return f(_.ctx, id); return false; }
    fn binding(id: ExprId): Binding { if (f := _.binding_fn) return f(_.ctx, id); return .Other; }
    fn isAppendedSymbol(sym: SymbolId): bool { if (f := _.is_appended_symbol_fn) return f(_.ctx, sym); return false; }
    fn symbolDecls(sym: SymbolId): []const Decl { if (f := _.symbol_decls_fn) return f(_.ctx, sym); let e: [0]Decl = undefined; return e[0..0]; }
    fn declaredVarSymbol(pat: PatId): SymbolId { if (f := _.declared_symbol_fn) return f(_.ctx, pat); return 0; }
    fn parentOfStmt(stmt: StmtId): Parent { if (f := _.parent_of_stmt_fn) return f(_.ctx, stmt); return .None; }
}

pub struct DecisionsView {
    ctx: *!? = null,
    has_live_this: bool = false,
    is_dead_expr_fn: (*const fn (*!?, ExprId) bool)? = null,
    is_dead_stmt_fn: (*const fn (*!?, StmtId) bool)? = null,
    fn isDeadExpr(id: ExprId): bool { if (f := _.is_dead_expr_fn) return f(_.ctx, id); return false; }
    fn isDeadStmt(id: StmtId): bool { if (f := _.is_dead_stmt_fn) return f(_.ctx, id); return false; }
}

pub struct ImportScanView {
    first_runtime_import: ImportId? = null,
    has_import_equals_require: bool = false,
    module_require_objects: []const ExprId = [],
}

pub fn findMarkedFormat(hir: HirDecideView): ModuleFormat? {
    if (mark := hir.findTranspiledMark(hir.text)) {
        if (mark < hir.text.len) return if (hir.isMarkedCommonJs(hir.text[mark])) .CommonJs else .Esm;
    }
    return null;
}

pub fn findFormatBySyntax(hir: HirDecideView): ModuleFormat? {
    if (fmt := findMarkedFormat(hir)) return fmt;
    if (hir.has_written_tla) return .Esm;
    for (stmt of hir.body) {
        if (hir.stmtEsmSyntax(stmt) == .ExportOrTopLevelAwait) return .Esm;
    }
    return null;
}

pub fn decideModuleFormat(hir: HirDecideView, bound: BoundDecideView, decisions: DecisionsView, scan: ImportScanView): FormatDecision {
    if (fmt := findFormatBySyntax(hir)) {
        return FormatDecision{ formats: FormatByDeclaredType.decidedByText(fmt), error_val: null };
    }
    const uses = findVariableUses(bound, decisions, scan);
    const evidence = uses.evidence
        | findRedeclaredVariableEvidence(hir, bound, decisions)
        | findStatementEvidence(hir, bound, decisions);
    if (evidence != 0
        && scan.first_runtime_import != null
        && (evidence & (CJS_EVIDENCE_WITH_STATEMENT | CJS_EVIDENCE_TOP_LEVEL_RETURN)) == 0
        && !hasLiveExportAssignment(hir, bound, decisions))
    {
        let assigns = false;
        for (stmt of hir.body) { if (assignsCommonJsExports(hir, bound, stmt)) { assigns = true; break; } }
        if (!assigns) return FormatDecision{ formats: FormatByDeclaredType.decidedByText(.Esm), error_val: null };
    }
    if (evidence != 0) {
        let fold_err: FoldError? = null;
        if (imp := scan.first_runtime_import) fold_err = FoldError{ evidence: evidence, stmt: hir.importStmt(imp) };
        return FormatDecision{ formats: FormatByDeclaredType.decidedByText(.CommonJs), error_val: fold_err };
    }
    if (hir.file_esm == .None && decisions.has_live_this) {
        return FormatDecision{ formats: FormatByDeclaredType.decidedByText(.CommonJs), error_val: null };
    }
    const has_weak = uses.uses_require_or_path || scan.has_import_equals_require || hir.has_use_strict;
    return FormatDecision{
        formats: FormatByDeclaredType{
            esm: .Esm,
            commonjs: if (hir.file_esm == .None) .CommonJs else .Esm,
            unknown: if (has_weak && !hasRuntimeImportStatement(hir)) .CommonJs else .Esm,
        },
        error_val: null,
    };
}

fn binarySearchExpr(sorted: []const ExprId, target: ExprId): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return true;
        if (sorted[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}

fn findVariableUses(bound: BoundDecideView, decisions: DecisionsView, scan: ImportScanView): VariableUses {
    let uses = VariableUses{};
    for (entry of bound.ident_bindings) {
        let variable: CommonJsVariable = .Module;
        switch (entry.binding) { .CommonJs v => { variable = v; }, .Symbol _ => continue, .Other => continue }
        const is_live = !decisions.isDeadExpr(entry.ident);
        switch (variable) {
            .Module => {
                if (cmp := bound.findMainModuleComparison(entry.ident)) { if (!decisions.isDeadExpr(cmp)) uses.uses_require_or_path = true; }
                else if (is_live) {
                    if (binarySearchExpr(scan.module_require_objects, entry.ident)) uses.uses_require_or_path = true
                    else uses.evidence |= CJS_EVIDENCE_MODULE;
                }
            }
            .Exports => { if (is_live) uses.evidence |= CJS_EVIDENCE_EXPORTS; }
            .Require => { if (is_live) uses.uses_require_or_path = true; }
            .Filename => { if (is_live) uses.uses_require_or_path = true; }
            .Dirname => { if (is_live) uses.uses_require_or_path = true; }
        }
    }
    return uses;
}

fn findRedeclaredIndex(redeclared: []const RedeclaredVar, symbol: SymbolId): usize? {
    let lo: usize = 0;
    let hi: usize = redeclared.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (redeclared[mid].symbol == symbol) return mid;
        if (redeclared[mid].symbol < symbol) lo = mid + 1 else hi = mid;
    }
    return null;
}

fn findRedeclaredVariableEvidence(hir: HirDecideView, bound: BoundDecideView, decisions: DecisionsView): u8 {
    const redeclared = bound.redeclared_cjs;
    let evidence: u8 = CJS_EVIDENCE_NONE;
    if (redeclared.len == 0 || hir.file_esm != .None) return evidence;
    const declaring = findScopesThatDeclare(hir, bound, decisions, redeclared);
    let idx: usize = 0;
    while (idx < hir.expr_count) : (idx += 1) {
        const ident = @as(ExprId, @intCast(idx));
        if (!bound.isEvaluatedIdent(ident) || decisions.isDeadExpr(ident)) continue;
        let sym: SymbolId = 0;
        switch (bound.binding(ident)) { .Symbol s => { sym = s; }, .CommonJs _ => continue, .Other => continue }
        const found_opt = findRedeclaredIndex(redeclared, sym);
        if (found_opt == null || bound.isAppendedSymbol(sym)) continue;
        const pos = hir.exprPos(ident);
        const scopes = declaring.slice();
        let taken = true;
        let s_idx = scopes.len;
        while (s_idx > 0) {
            s_idx -= 1;
            if (scopes[s_idx].symbol == sym && pos >= scopes[s_idx].start && pos < scopes[s_idx].end) { taken = scopes[s_idx].is_taken_for_variable_of_file; break; }
        }
        if (taken) evidence |= evidenceOf(redeclared[found_opt.?].variable);
    }
    for (sc of declaring.slice()) { if (sc.is_taken_for_variable_of_file && sc.has_live_declaration) evidence |= evidenceOf(sc.variable); }
    return evidence;
}

fn evidenceOf(variable: CommonJsVariable): u8 {
    switch (variable) {
        .Module => return CJS_EVIDENCE_MODULE, .Exports => return CJS_EVIDENCE_EXPORTS,
        .Require => return CJS_EVIDENCE_NONE, .Filename => return CJS_EVIDENCE_NONE, .Dirname => return CJS_EVIDENCE_NONE,
    }
}

fn findScopesThatDeclare(hir: HirDecideView, bound: BoundDecideView, decisions: DecisionsView, redeclared: []const RedeclaredVar): ScopeList {
    let scopes = ScopeList{};
    let top_syms: [64]SymbolId = undefined;
    let top_len: usize = 0;
    for (rv of redeclared) {
        for (d of bound.symbolDecls(rv.symbol)) {
            switch (d) { .Var _ => {}, .Other => { if (top_len < 64) { top_syms[top_len] = rv.symbol; top_len += 1; } break; } }
        }
    }
    let idx: usize = 0;
    while (idx < hir.var_decls.len && idx < bound.var_stmt.len) : (idx += 1) {
        const decl = hir.var_decls[idx];
        const statement = bound.var_stmt[idx];
        if (decl.kind != .Var || (decl.flags & FLAG_AMBIENT) != 0 || statement == STMT_NONE) continue;
        for (rv of redeclared) {
            if (!declares(hir, bound, decl.pat, rv.symbol)) continue;
            const scope_opt = findScopeBelowFile(hir, bound, statement);
            if (scope_opt == null) {
                if (top_len < 64) { top_syms[top_len] = rv.symbol; top_len += 1; }
                continue;
            }
            const scope = scope_opt.?;
            const start = hir.stmtStart(scope);
            const is_live = !decisions.isDeadStmt(statement);
            let found = false;
            for (*known of scopes.mutSlice()) {
                if (known.symbol == rv.symbol && known.start == start) {
                    known.has_live_declaration = known.has_live_declaration || is_live;
                    found = true;
                    break;
                }
            }
            if (!found) {
                scopes.push(DeclaringScope{
                    symbol: rv.symbol, variable: rv.variable, start: start, end: hir.stmtEnd(scope),
                    has_live_declaration: is_live, is_taken_for_variable_of_file: false,
                });
            }
        }
    }
    scopes.sortByStart();
    for (rv of redeclared) {
        let at_top = false;
        let k: usize = 0;
        while (k < top_len) : (k += 1) { if (top_syms[k] == rv.symbol) { at_top = true; break; } }
        if (!at_top) { for (*first of scopes.mutSlice()) { if (first.symbol == rv.symbol) { first.is_taken_for_variable_of_file = true; break; } } }
    }
    return scopes;
}

fn findScopeBelowFile(hir: HirDecideView, bound: BoundDecideView, stmt_in: StmtId): StmtId? {
    let statement = stmt_in;
    while (true) {
        let parent: StmtId = 0;
        switch (bound.parentOfStmt(statement)) {
            .Stmt p => { parent = p; }
            .Case c => { if (@as(usize, c) < bound.case_stmt.len) return bound.case_stmt[@as(usize, c)]; return null; }
            .None => return null, .File => return null, .Other => return null,
        }
        switch (hir.stmtKind(parent)) {
            .If => { statement = parent; }, .While => { statement = parent; }, .DoWhile => { statement = parent; },
            .Expr _ => return parent, .Return => return parent, .With => return parent,
            .ExportAssign => return parent, .Import _ => return parent, .Other => return parent,
        }
    }
}

fn declares(hir: HirDecideView, bound: BoundDecideView, pattern: PatId, symbol: SymbolId): bool {
    switch (hir.patKind(pattern)) {
        .Missing => return false,
        .Ident => return bound.declaredVarSymbol(pattern) == symbol,
        .Children kids => { for (kid of kids) { if (declares(hir, bound, kid, symbol)) return true; } return false; }
    }
}

fn findStatementEvidence(hir: HirDecideView, bound: BoundDecideView, decisions: DecisionsView): u8 {
    let evidence: u8 = CJS_EVIDENCE_NONE;
    if (hasLiveExportAssignment(hir, bound, decisions)) evidence |= CJS_EVIDENCE_MODULE;
    if (hasWithStatement(hir, bound)) evidence |= CJS_EVIDENCE_WITH_STATEMENT;
    if (hasLiveTopLevelReturn(hir, bound, decisions)) evidence |= CJS_EVIDENCE_TOP_LEVEL_RETURN;
    return evidence;
}

fn isOutsideFunctions(bound: BoundDecideView, stmt_in: StmtId): bool {
    let statement = stmt_in;
    while (true) {
        switch (bound.parentOfStmt(statement)) {
            .Stmt p => { statement = p; }
            .Case c => { if (@as(usize, c) >= bound.case_stmt.len) return false; statement = bound.case_stmt[@as(usize, c)]; }
            .File => return true, .None => return false, .Other => return false,
        }
    }
}

fn hasLiveTopLevelReturn(hir: HirDecideView, bound: BoundDecideView, decisions: DecisionsView): bool {
    let idx: usize = 0;
    while (idx < hir.stmt_count) : (idx += 1) {
        const id = @as(StmtId, @intCast(idx));
        switch (hir.stmtKind(id)) {
            .Return => { if (isOutsideFunctions(bound, id) && !decisions.isDeadStmt(id)) return true; }
            .Expr _ => {}, .If => {}, .While => {}, .DoWhile => {}, .With => {}, .ExportAssign => {}, .Import _ => {}, .Other => {},
        }
    }
    return false;
}

fn assignsCommonJsExports(hir: HirDecideView, bound: BoundDecideView, statement: StmtId): bool {
    let start_expr: ExprId = 0;
    switch (hir.stmtKind(statement)) {
        .Expr e => { start_expr = e; }
        .If => return false, .While => return false, .DoWhile => return false, .Return => return false,
        .With => return false, .ExportAssign => return false, .Import _ => return false, .Other => return false,
    }
    let pending: [64]ExprId = undefined;
    pending[0] = start_expr;
    let len_val: usize = 1;
    while (len_val > 0) {
        len_val -= 1;
        switch (hir.exprKind(pending[len_val])) {
            .Assign a => { if (isInCommonJsExports(hir, bound, a.target)) return true; if (len_val < 64) { pending[len_val] = a.value; len_val += 1; } }
            .Binary b => { if (b.op == .Comma) { if (len_val < 64) { pending[len_val] = b.left; len_val += 1; } if (len_val < 64) { pending[len_val] = b.right; len_val += 1; } } }
            .Ident => {}, .Dot _ => {}, .Index _ => {}, .Unwrap _ => {}, .Other => {},
        }
    }
    return false;
}

fn isInCommonJsExports(hir: HirDecideView, bound: BoundDecideView, target_in: ExprId): bool {
    let target = target_in;
    while (true) {
        switch (hir.exprKind(target)) {
            .Dot obj => { target = obj; }, .Index obj => { target = obj; }, .Unwrap inner => { target = inner; },
            .Ident => { switch (bound.binding(target)) { .CommonJs v => return v == .Module || v == .Exports, .Symbol _ => return false, .Other => return false } }
            .Assign _ => return false, .Binary _ => return false, .Other => return false,
        }
    }
}

fn hasWithStatement(hir: HirDecideView, bound: BoundDecideView): bool {
    let idx: usize = 0;
    while (idx < hir.stmt_count) : (idx += 1) {
        const id = @as(StmtId, @intCast(idx));
        switch (hir.stmtKind(id)) {
            .With => { switch (bound.parentOfStmt(id)) { .None => {}, .File => return true, .Stmt _ => return true, .Case _ => return true, .Other => return true } }
            .Expr _ => {}, .If => {}, .While => {}, .DoWhile => {}, .Return => {}, .ExportAssign => {}, .Import _ => {}, .Other => {},
        }
    }
    return false;
}

fn hasLiveExportAssignment(hir: HirDecideView, bound: BoundDecideView, decisions: DecisionsView): bool {
    for (stmt of hir.body) {
        switch (hir.stmtKind(stmt)) {
            .ExportAssign => { if (!decisions.isDeadStmt(stmt)) return true; }
            .Expr _ => {}, .If => {}, .While => {}, .DoWhile => {}, .Return => {}, .With => {}, .Import _ => {}, .Other => {},
        }
    }
    for (stmt of bound.ns_export_assigns) { if (!decisions.isDeadStmt(stmt)) return true; }
    return false;
}

fn hasRuntimeImportStatement(hir: HirDecideView): bool {
    for (stmt of hir.body) {
        switch (hir.stmtKind(stmt)) {
            .Import imp => { if (hir.isRuntimeImport(imp)) return true; }
            .Expr _ => {}, .If => {}, .While => {}, .DoWhile => {}, .Return => {}, .With => {}, .ExportAssign => {}, .Other => {},
        }
    }
    return false;
}
