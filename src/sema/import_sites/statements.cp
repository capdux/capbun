// Source: bun-v1.5.0 src/sema/import_sites/statements.rs | Eco: standalone
//! Scans top-level import/export statements, import-equals declarations, and fast name-only import sites.

pub type Atom = u32;
pub type ExprId = u32;
pub type StmtId = u32;
pub type ImportId = u32;
pub type ImportSpecId = u32;
pub type ImportEqualsId = u32;
pub type ExportId = u32;
pub type ExportSpecId = u32;
pub type ModuleId = u32;
pub type SymbolId = u32;
pub type OptAtom = Atom?;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_TYPE_ONLY: u32 = 1 << 1;
pub const KNOWN_TYPE: Atom = 1;
pub const KNOWN_MACRO: Atom = 2;
pub const KNOWN_BUN_BUNDLE: Atom = 3;
pub const MOST_EXPRS: usize = 20_000;

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const new_cap: usize = if (_.cap == 0) 8 else _.cap * 2;
            const mem = unsafe { std.heap.page_allocator.alloc(T, new_cap) } catch return;
            if (old := _.ptr) {
                if (_.len > 0) unsafe { std.mem.copyForwards(T, mem[0.._.len], old[0.._.len]); }
                unsafe { std.heap.page_allocator.free(old[0.._.cap]); }
            }
            _.ptr = mem.ptr; _.cap = new_cap;
        }
        if (_.ptr != null) { unsafe { _.ptr.?[_.len] = item; } _.len += 1; }
    }
    fn appendSlice(*_, items: []const T) { for (it of items) _.push(it); }
    fn resizeFill(*_, count: usize, fill: T) {
        if (count == 0) { _.len = 0; return; }
        const mem = unsafe { std.heap.page_allocator.alloc(T, count) } catch return;
        if (old := _.ptr) { unsafe { std.heap.page_allocator.free(old[0.._.cap]); } }
        @memset(mem, fill);
        _.ptr = mem.ptr; _.len = count; _.cap = count;
    }
    ~init() { if (p := _.ptr) { unsafe { std.heap.page_allocator.free(p[0.._.cap]); } _.ptr = null; _.len = 0; _.cap = 0; } }
}

pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub enum FoldErrorKind: u8 { MacroInExportStar, MacroInExportFrom }
pub union(enum) NodeData { Stmt: StmtId, Expr: ExprId }
pub struct FoldError { kind: FoldErrorKind = .MacroInExportStar, node: NodeData = NodeData{ Stmt: NONE_ID } }
pub union(enum) ImportSiteKind { Import: ImportId, ExportFrom: ExportId, ExportStar: StmtId, ImportEquals: ImportEqualsId }
pub union(enum) ImportSpecifier { Constant: Atom, Dynamic }

pub struct ImportSite {
    kind: ImportSiteKind, specifier: ImportSpecifier, specifier_node: ExprId = NONE_ID,
    attributes: ExprId = NONE_ID, consults_resolver: bool = true, is_host_value: bool = false,
}

pub struct SitePair { kind: ImportSiteKind, spec: Atom = NONE_ID }
pub union(enum) ImportEqualsTarget { Require: Atom, Entity }
pub union(enum) Parent { Module: ModuleId, Other }
pub union(enum) Decl { ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId }
pub union(enum) PatKind { Ident: Atom, Other }
pub enum PropKeyKind: u8 { Name, Computed }
pub enum FnBodyKind: u8 { None, Present }
pub struct ExportStarInfo { spec: Atom = NONE_ID, type_only: bool = false }
pub union(enum) StmtKind { Import: ImportId, ExportNamed: ExportId, ExportStar: ExportStarInfo, ImportEquals: ImportEqualsId, Other }
pub union(enum) ExprKind { Ident: Atom, Dot: ExprId, Other }
pub union(enum) TypeNodeKind { Typeof: ExprId, Heritage: ExprId, Other }

pub struct ImportInfo {
    spec: Atom = NONE_ID, attributes: ExprId = NONE_ID, type_only: bool = false,
    default_local: Atom = NONE_ID, namespace_local: Atom = NONE_ID, named: IdSpan = IdSpan{},
}
pub struct ImportSpecInfo { type_only: bool = false, local: Atom = NONE_ID }
pub struct ImportEqualsInfo { stmt: StmtId = NONE_ID, flags: u32 = 0, target: ImportEqualsTarget = .Entity }
pub struct ExportInfo { spec: Atom = NONE_ID, type_only: bool = false, has_module_specifier: bool = false, items: IdSpan = IdSpan{} }
pub struct ExportSpecInfo { type_only: bool = false, local: Atom = NONE_ID }
pub struct FnInfo { name: Atom = NONE_ID, body: FnBodyKind = .Present, params: IdSpan = IdSpan{} }
pub struct ParamInfo { pat: u32 = NONE_ID, default_expr: ExprId = NONE_ID }
pub struct ClassInfo { name: Atom = NONE_ID, flags: u32 = 0 }
pub struct InterfaceInfo { name: Atom = NONE_ID, extends_span: IdSpan = IdSpan{} }
pub struct AliasInfo { name: Atom = NONE_ID }

pub const ImportAttrFn = *const fn (*const void!, ExprId, Atom) OptAtom;
pub const IsTypeOnlyImportFn = *const fn (*const void!, ImportId) bool;
pub const IsTypeOnlyExportFn = *const fn (*const void!, ExportId) bool;
pub const StmtImportAttrFn = *const fn (*const void!, StmtId) ExprId;
pub const NamesEvalFn = *const fn (*const void!, ExprId) bool;
pub const DeclaredSymFn = *const fn (*const void!, Decl) SymbolId;
pub const ParentOfStmtFn = *const fn (*const void!, StmtId) Parent;
pub const MakesNamespaceFn = *const fn (*const void!, ModuleId) bool;
pub const IsDeadStmtFn = *const fn (*const void!, StmtId) bool;
pub const UsedAnywhereFn = *const fn (*const void!, usize) bool;

pub struct HirFileView {
    ctx: *const void!,
    has_module_syntax: bool = false, has_ts_semantics: bool = false, is_flow: bool = false,
    has_errors: bool = false, has_parse_diagnostics: bool = false, ran_out_of_stack: bool = false,
    has_with_bodies: bool = false, has_decorators: bool = false, has_modules: bool = false,
    has_enums: bool = false, has_jsx: bool = false, body: IdSpan = IdSpan{},
    stmt_ids: []const StmtId = [], stmts: []const StmtKind = [], exprs: []const ExprKind = [],
    imports: []const ImportInfo = [], import_specs: []const ImportSpecInfo = [],
    import_equals: []const ImportEqualsInfo = [], exports: []const ExportInfo = [],
    export_specs: []const ExportSpecInfo = [], pats: []const PatKind = [], fns: []const FnInfo = [],
    params: []const ParamInfo = [], classes: []const ClassInfo = [], members: []const PropKeyKind = [],
    interfaces: []const InterfaceInfo = [], interface_bases: []const u32 = [],
    aliases: []const AliasInfo = [], types: []const TypeNodeKind = [],
    import_attribute: ImportAttrFn, is_type_only_import: IsTypeOnlyImportFn,
    is_type_only_export: IsTypeOnlyExportFn, statement_import_attributes: StmtImportAttrFn,
    names_eval: NamesEvalFn,
}

pub struct BoundView {
    ctx: *const void!, declared_symbol: DeclaredSymFn,
    parent_of_stmt: ParentOfStmtFn, makes_namespace_object: MakesNamespaceFn,
}

pub struct DecisionsView { ctx: *const void!, is_dead_stmt: IsDeadStmtFn }
pub struct ImportUsesView { ctx: *const void!, used_anywhere_contains: UsedAnywhereFn }
pub struct FoldInputsView { preserves_unused_imports: bool = false }
pub struct ScanInputs { hir: HirFileView, bound: BoundView, decisions: DecisionsView }

pub struct StatementSites {
    sites: VecBuf<ImportSite> = VecBuf<ImportSite>{}, first_runtime_import: ImportId? = null,
    has_import_equals_require: bool = false, errors: VecBuf<FoldError> = VecBuf<FoldError>{},
    ~init() { _.sites.~init(); _.errors.~init(); }
}

pub struct SitesByName {
    sites: VecBuf<SitePair> = VecBuf<SitePair>{}, has_free_name: bool = false,
    ~init() { _.sites.~init(); }
}

fn hasMacroType(hir: HirFileView, attributes: ExprId): bool {
    const val_opt = hir.import_attribute(hir.ctx, attributes, KNOWN_TYPE);
    return val_opt != null && val_opt.? == KNOWN_MACRO;
}

pub fn isMacroImport(hir: HirFileView, import_id: ImportId): bool {
    const info = hir.imports[import_id];
    return info.spec != NONE_ID && hasMacroType(hir, info.attributes);
}

pub fn isRuntimeImport(hir: HirFileView, import_id: ImportId): bool {
    const spec = hir.imports[import_id].spec;
    return !hir.is_type_only_import(hir.ctx, import_id) && spec != NONE_ID
        && spec != KNOWN_BUN_BUNDLE && !isMacroImport(hir, import_id);
}

pub fn collectValueImportSymbols(hir: HirFileView, bound: BoundView, import_id: ImportId, out: *VecBuf<SymbolId>) {
    const info = hir.imports[import_id];
    if (info.default_local != NONE_ID) {
        const sym = bound.declared_symbol(bound.ctx, Decl{ ImportDefault: import_id });
        if (sym != NONE_ID) out.push(sym);
    }
    if (info.namespace_local != NONE_ID) {
        const sym = bound.declared_symbol(bound.ctx, Decl{ ImportNamespace: import_id });
        if (sym != NONE_ID) out.push(sym);
    }
    let i = info.named.start;
    const end = info.named.start + info.named.len;
    while (i < end) : (i += 1) {
        if (hir.import_specs[i].type_only) continue;
        const sym = bound.declared_symbol(bound.ctx, Decl{ ImportSpec: i });
        if (sym != NONE_ID) out.push(sym);
    }
}

pub fn scanStatements(inputs: ScanInputs, uses: ImportUsesView?): StatementSites {
    const hir = inputs.hir;
    const bound = inputs.bound;
    const decisions = inputs.decisions;
    let result = StatementSites{};
    let i = hir.body.start;
    const end = hir.body.start + hir.body.len;
    while (i < end) : (i += 1) {
        const stmt = hir.stmt_ids[i];
        if (decisions.is_dead_stmt(decisions.ctx, stmt)) continue;
        const pair_opt = statementSite(hir, bound, stmt, uses);
        if (pair_opt == null) continue;
        const pair = pair_opt.?;
        switch (pair.kind) {
            .Import imp => { if (result.first_runtime_import == null && isRuntimeImport(hir, imp)) result.first_runtime_import = imp; },
            .ImportEquals => result.has_import_equals_require = true,
            else => {},
        }
        const attributes = hir.statement_import_attributes(hir.ctx, stmt);
        if (hasMacroType(hir, attributes)) {
            if (err_kind := macroExportError(pair.kind)) result.errors.push(FoldError{ kind: err_kind, node: NodeData{ Stmt: stmt } });
        }
        result.sites.push(ImportSite{ kind: pair.kind, specifier: ImportSpecifier{ Constant: pair.spec }, attributes: attributes });
    }
    let idx: u32 = 0;
    while (idx < hir.import_equals.len) : (idx += 1) {
        const imp = hir.import_equals[idx];
        switch (bound.parent_of_stmt(bound.ctx, imp.stmt)) {
            .Module ns => {
                if (bound.makes_namespace_object(bound.ctx, ns) && (imp.flags & FLAG_AMBIENT) == 0 && !decisions.is_dead_stmt(decisions.ctx, imp.stmt)) {
                    if (pair := importEqualsSite(hir, idx)) {
                        result.has_import_equals_require = true;
                        result.sites.push(ImportSite{ kind: pair.kind, specifier: ImportSpecifier{ Constant: pair.spec } });
                    }
                }
            },
            .Other => {},
        }
    }
    return move result;
}

pub fn findStatementSites(hir: HirFileView, bound: BoundView, uses: ImportUsesView?, out: *VecBuf<SitePair>) {
    std.debug.assert(hir.import_equals.len == 0);
    let i = hir.body.start;
    const end = hir.body.start + hir.body.len;
    while (i < end) : (i += 1) {
        if (pair := statementSite(hir, bound, hir.stmt_ids[i], uses)) out.push(pair);
    }
}

fn containsAtom(slice: []const Atom, needle: Atom): bool { for (item of slice) { if (item == needle) return true; } return false; }
fn positionAtom(slice: []const Atom, needle: Atom): usize? { let i: usize = 0; while (i < slice.len) : (i += 1) { if (slice[i] == needle) return i; } return null; }
fn containsExprId(slice: []const ExprId, needle: ExprId): bool { for (item of slice) { if (item == needle) return true; } return false; }

fn binarySearchExprId(slice: []const ExprId, target: ExprId): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return true;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn rootOfDot(hir: HirFileView, initial: ExprId): ExprId {
    let operand = initial;
    while (true) { switch (hir.exprs[operand]) { .Dot obj => operand = obj, else => return operand } }
}

fn appendImportLocals(hir: HirFileView, info: ImportInfo, out: *VecBuf<Atom>) {
    if (info.default_local != NONE_ID) out.push(info.default_local);
    if (info.namespace_local != NONE_ID) out.push(info.namespace_local);
    let i = info.named.start;
    const end = info.named.start + info.named.len;
    while (i < end) : (i += 1) {
        const spec = hir.import_specs[i];
        if (!spec.type_only && spec.local != NONE_ID) out.push(spec.local);
    }
}

pub fn findSitesByName(hir: HirFileView, inputs: FoldInputsView, names: []const Atom): SitesByName? {
    const is_simple = hir.has_module_syntax && !hir.has_with_bodies && !hir.is_flow
        && !hir.has_errors && !hir.has_parse_diagnostics && !hir.ran_out_of_stack
        && hir.exprs.len <= MOST_EXPRS && !hir.has_decorators && !hir.has_modules
        && !hir.has_enums && hir.import_equals.len == 0 && !hir.has_jsx;
    if (!is_simple) return null;
    for (cls of hir.classes) { if ((cls.flags & FLAG_AMBIENT) != 0) return null; }
    for (m of hir.members) { if (m == .Computed) return null; }
    for (f of hir.fns) {
        if (f.body == .None) {
            let p = f.params.start;
            const pend = f.params.start + f.params.len;
            while (p < pend) : (p += 1) {
                const param = hir.params[p];
                if (param.default_expr != NONE_ID || hir.pats[param.pat] != .Ident) return null;
            }
        }
    }
    let imported = VecBuf<Atom>{};
    let imported_types = VecBuf<Atom>{};
    for (imp of hir.imports) {
        if (imp.type_only) { appendImportLocals(hir, imp, *imported_types); } else { appendImportLocals(hir, imp, *imported); }
        let s = imp.named.start;
        const send = imp.named.start + imp.named.len;
        while (s < send) : (s += 1) {
            const spec = hir.import_specs[s];
            if (spec.type_only && spec.local != NONE_ID) imported_types.push(spec.local);
        }
    }
    let idx: usize = 1;
    while (idx < imported.len) : (idx += 1) {
        if (containsAtom(imported.slice()[0..idx], imported.slice()[idx])) return null;
    }
    let deciding = VecBuf<Atom>{};
    deciding.appendSlice(names);
    deciding.appendSlice(imported.slice());
    deciding.appendSlice(imported_types.slice());
    for (pat of hir.pats) {
        switch (pat) { .Ident n => { if (n != NONE_ID && containsAtom(deciding.slice(), n)) return null; }, .Other => {} }
    }
    for (f of hir.fns) { if (f.name != NONE_ID && containsAtom(deciding.slice(), f.name)) return null; }
    for (cls of hir.classes) { if (cls.name != NONE_ID && containsAtom(deciding.slice(), cls.name)) return null; }
    for (iface of hir.interfaces) { if (iface.name != NONE_ID && containsAtom(deciding.slice(), iface.name)) return null; }
    for (al of hir.aliases) { if (al.name != NONE_ID && containsAtom(deciding.slice(), al.name)) return null; }

    let operands_of_types = VecBuf<ExprId>{};
    for (iface of hir.interfaces) {
        let b = iface.extends_span.start;
        const bend = iface.extends_span.start + iface.extends_span.len;
        while (b < bend) : (b += 1) {
            switch (hir.types[hir.interface_bases[b]]) { .Heritage expr => operands_of_types.push(rootOfDot(hir, expr)), else => {} }
        }
    }
    for (tnode of hir.types) {
        switch (tnode) {
            .Typeof expr => operands_of_types.push(rootOfDot(hir, expr)),
            .Heritage expr => {
                const root = rootOfDot(hir, expr);
                switch (hir.exprs[root]) {
                    .Ident n => { if (containsAtom(deciding.slice(), n) && !containsExprId(operands_of_types.slice(), root)) return null; },
                    else => {},
                }
            },
            .Other => {},
        }
    }
    const sort_ctx: void = undefined;
    std.mem.sortUnstable(ExprId, operands_of_types.sliceMut(), sort_ctx, std.sort.asc(ExprId));
    let is_used = VecBuf<bool>{};
    is_used.resizeFill(imported.len, false);
    let used_slice = is_used.sliceMut();
    let has_free_name = false;
    let e_idx: u32 = 0;
    while (e_idx < hir.exprs.len) : (e_idx += 1) {
        if (hir.names_eval(hir.ctx, e_idx)) return null;
        const name = switch (hir.exprs[e_idx]) { .Ident n => n, else => continue };
        if (!containsAtom(deciding.slice(), name) || binarySearchExprId(operands_of_types.slice(), e_idx)) continue;
        if (place := positionAtom(imported.slice(), name)) { used_slice[place] = true; }
        else if (containsAtom(imported_types.slice(), name)) { return null; }
        else { has_free_name = true; }
    }
    for (exp of hir.exports) {
        if (exp.type_only || exp.has_module_specifier) continue;
        let s = exp.items.start;
        const send = exp.items.start + exp.items.len;
        while (s < send) : (s += 1) {
            const spec = hir.export_specs[s];
            if (spec.type_only) continue;
            if (place := positionAtom(imported.slice(), spec.local)) { used_slice[place] = true; }
            else if (containsAtom(deciding.slice(), spec.local)) { return null; }
        }
    }
    const drops_unused = hir.has_ts_semantics && !inputs.preserves_unused_imports;
    let out = SitesByName{ has_free_name: has_free_name };
    let b_idx = hir.body.start;
    const b_end = hir.body.start + hir.body.len;
    while (b_idx < b_end) : (b_idx += 1) {
        const stmt = hir.stmt_ids[b_idx];
        switch (hir.stmts[stmt]) {
            .Import id => {
                const imp = hir.imports[id];
                let dropped = false;
                if (drops_unused) {
                    let locals = VecBuf<Atom>{};
                    appendImportLocals(hir, imp, *locals);
                    if (locals.len > 0) {
                        dropped = true;
                        for (loc of locals.slice()) {
                            if (place := positionAtom(imported.slice(), loc)) { if (used_slice[place]) { dropped = false; break; } }
                        }
                    }
                }
                if (!hir.is_type_only_import(hir.ctx, id) && imp.spec != NONE_ID && !dropped) {
                    out.sites.push(SitePair{ kind: ImportSiteKind{ Import: id }, spec: imp.spec });
                }
            },
            else => { if (pair := statementSiteWithoutNames(hir, stmt)) out.sites.push(pair); },
        }
    }
    return move out;
}

fn macroExportError(kind: ImportSiteKind): FoldErrorKind? { return switch (kind) { .ExportStar => .MacroInExportStar, .ExportFrom => .MacroInExportFrom, else => null }; }

fn statementSite(hir: HirFileView, bound: BoundView, stmt: StmtId, uses: ImportUsesView?): SitePair? {
    return switch (hir.stmts[stmt]) {
        .Import id => {
            const imp = hir.imports[id];
            const dropped = if (u := uses) isUnusedImport(hir, bound, u, id) else false;
            return if (!hir.is_type_only_import(hir.ctx, id) && imp.spec != NONE_ID && !dropped)
                SitePair{ kind: ImportSiteKind{ Import: id }, spec: imp.spec }
            else
                null;
        },
        else => statementSiteWithoutNames(hir, stmt),
    };
}

fn statementSiteWithoutNames(hir: HirFileView, stmt: StmtId): SitePair? {
    return switch (hir.stmts[stmt]) {
        .ExportNamed id => {
            const exp = hir.exports[id];
            return if (exp.has_module_specifier && !hir.is_type_only_export(hir.ctx, id) && exp.spec != NONE_ID)
                SitePair{ kind: ImportSiteKind{ ExportFrom: id }, spec: exp.spec }
            else
                null;
        },
        .ExportStar star => if (!star.type_only && star.spec != NONE_ID) SitePair{ kind: ImportSiteKind{ ExportStar: stmt }, spec: star.spec } else null,
        .ImportEquals id => importEqualsSite(hir, id),
        else => null,
    };
}

fn isUnusedImport(hir: HirFileView, bound: BoundView, uses: ImportUsesView, import_id: ImportId): bool {
    const info = hir.imports[import_id];
    let has_binding = false;
    if (info.default_local != NONE_ID) {
        const sym = bound.declared_symbol(bound.ctx, Decl{ ImportDefault: import_id });
        if (sym != NONE_ID && uses.used_anywhere_contains(uses.ctx, @intCast(sym))) return false;
        has_binding = true;
    }
    if (info.namespace_local != NONE_ID) {
        const sym = bound.declared_symbol(bound.ctx, Decl{ ImportNamespace: import_id });
        if (sym != NONE_ID && uses.used_anywhere_contains(uses.ctx, @intCast(sym))) return false;
        has_binding = true;
    }
    let i = info.named.start;
    const end = info.named.start + info.named.len;
    while (i < end) : (i += 1) {
        if (hir.import_specs[i].type_only) continue;
        const sym = bound.declared_symbol(bound.ctx, Decl{ ImportSpec: i });
        if (sym != NONE_ID && uses.used_anywhere_contains(uses.ctx, @intCast(sym))) return false;
        has_binding = true;
    }
    return has_binding;
}

fn importEqualsSite(hir: HirFileView, id: ImportEqualsId): SitePair? {
    const imp = hir.import_equals[id];
    return switch (imp.target) {
        .Require spec => if (spec != NONE_ID && (imp.flags & FLAG_TYPE_ONLY) == 0) SitePair{ kind: ImportSiteKind{ ImportEquals: id }, spec: spec } else null,
        .Entity => null,
    };
}
