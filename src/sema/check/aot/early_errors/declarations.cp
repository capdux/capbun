// Source: bun-v1.5.0 src/sema/check/aot/early_errors/declarations.rs | Eco: standalone

pub type FileId = u32; pub type Node = u32; pub type ExprId = u32; pub type StmtId = u32;
pub type PatId = u32; pub type FnId = u32; pub type ClassId = u32; pub type ExportSpecId = u32;
pub type ImportId = u32; pub type SymbolId = u32; pub type Sym = u32; pub type Atom = u32;
pub type Flags = u32; pub type SymFlags = u32;

pub const FLAGS_DEFAULT: Flags = 1 << 0; pub const SYM_VALUE: SymFlags = 1 << 0;
pub const SYM_EXPORT_VALUE: SymFlags = 1 << 1; pub const ATOM_DEFAULT: Atom = 1;
pub struct Span { file: FileId, start: u32, end: u32 }
pub struct TextRange { start: u32, end: u32 }
pub enum DiagnosticClass: u8 { EarlyError, TypeScriptGrammar }
pub enum BindingKind: u8 { Const, Import, Other }
pub enum ExprTag: u8 { Dot, Index, Unary, Other }
pub enum UnOp: u8 { Delete, Other }
pub enum Chain: u8 { No, Optional }
pub enum VarKind: u8 { Var, Let, Const }

pub union(enum) Decl {
    ExportExpr: StmtId, Fn: FnId, Class: ClassId, ExportSpec: ExportSpecId,
    Var: PatId, Require: PatId, ImportDefault: ImportId, ImportNamespace: ImportId,
    ImportSpec: u32, ImportEquals: u32, Other: u32,
}
pub union(enum) Binding { Free, Symbol: SymbolId, Arguments: u32, CommonJs: u32 }
pub union(enum) DiagnosticArg { None, Sym: Sym, Atom: Atom }
pub union(enum) ExprKind { Ident: Atom, String: Atom, Dot: DotExpr, Index: IndexExpr, Unary: UnaryExpr, Other }

pub struct DotExpr { obj: ExprId, chain: Chain, name: Atom }
pub struct IndexExpr { obj: ExprId, chain: Chain, index: ExprId }
pub struct UnaryExpr { op: UnOp, operand: ExprId }
pub struct EarlyRedeclaration { earlier: Decl, later: Decl }
pub struct Redeclaration { decl: Decl, symbol: SymbolId }
pub struct RuntimeStore { target: ExprId, symbol: SymbolId }
pub struct DeclSymPair { decl: Decl, sym: Sym }
pub struct SymStartEntry { sym: Sym, start: u32 }
pub struct TargetCode { expr: ExprId, code: u32 }
pub struct ExportInfo { stmt: StmtId, has_module_specifier: bool, type_only: bool, items: []const ExportSpecId }
pub struct ExportSpecInfo { local: Atom, local_pos: u32, type_only: bool }
struct StarRef { expr: ExprId, name: Atom }

pub struct VecBuf<T> {
    ptr: ([*]T)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn slice_mut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]T = undefined; return e[0..0]; }
    fn push(*_, item: T) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 8 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(T, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct HirDeclsView {
    ctx: *!? = null, is_js: *const fn (*!?) bool, node_of_decl: *const fn (*!?, Decl) Node,
    pat_range: *const fn (*!?, PatId) TextRange, expr_kind: *const fn (*!?, ExprId) ExprKind,
    expr_pos: *const fn (*!?, ExprId) u32, name_pos: *const fn (*!?, ExprId) u32,
    is_in_known_evaluation: *const fn (*!?, u32) bool, has_namespace_import: *const fn (*!?) bool,
    skip_type_assertions: *const fn (*!?, ExprId) ExprId, exports: *const fn (*!?) []const ExportInfo,
    export_spec: *const fn (*!?, ExportSpecId) ExportSpecInfo, is_export_default_stmt: *const fn (*!?, StmtId) bool,
    fn_flags: *const fn (*!?, FnId) Flags, class_flags: *const fn (*!?, ClassId) Flags,
    export_spec_exported: *const fn (*!?, ExportSpecId) Atom, var_decl_kind: *const fn (*!?, u32) VarKind,
}

pub struct BoundDeclsView {
    ctx: *!? = null, file_symbol: SymbolId,
    early_redeclarations: *const fn (*!?) []const EarlyRedeclaration,
    redeclarations: *const fn (*!?) []const Redeclaration, stores: *const fn (*!?) []const RuntimeStore,
    binding_kind: *const fn (*!?, SymbolId) BindingKind, symbol_parent: *const fn (*!?, SymbolId) SymbolId?,
    symbol_decls: *const fn (*!?, SymbolId) []const Decl, binding_of_expr: *const fn (*!?, ExprId) Binding,
    is_reached: *const fn (*!?, ExprId) bool, has_assignment_target: *const fn (*!?, HirDeclsView, ExprId) bool,
    is_parent_none_of_stmt: *const fn (*!?, StmtId) bool, exported_binding: *const fn (*!?, ExportSpecId) Binding,
    root_var_decl: *const fn (*!?, PatId) u32?,
}

pub struct FilesDeclsView {
    ctx: *!? = null, builds_executable: bool, allows_es_module_mark: bool,
    is_type_only_import_or_export: *const fn (*!?, FileId, Decl) bool, sym_of: *const fn (*!?, FileId, SymbolId) Sym,
    sym_flags: *const fn (*!?, Sym) SymFlags, is_from_external_library: *const fn (*!?, FileId) bool,
}

pub struct DeclEarlyErrorChecker {
    ctx: *!? = null, files: FilesDeclsView,
    hir_of: *const fn (*!?, FileId) HirDeclsView, bound_of: *const fn (*!?, FileId) BoundDeclsView,
    add_decl_name_early_error: *const fn (*!?, FileId, Decl, u32) bool, early_error_at: *const fn (*!?, Span, u32, DiagnosticArg),
    symbols_of_alias_decls: *const fn (*!?, FileId) []const DeclSymPair, is_erased_syntax: *const fn (*!?, FileId, Node) bool,
    get_error_range_for_node: *const fn (*!?, FileId, Node) TextRange, is_left_to_loader: *const fn (*!?, FileId) bool,
    span_of_token: *const fn (*!?, FileId, u32) Span, exprs_of_tag: *const fn (*!?, FileId, ExprTag) []const ExprId,
    check_local_export_names: *const fn (*!?, FileId),

    fn check_redeclaration_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        for (entry of bound.early_redeclarations(bound.ctx)) {
            let code: u32 = 2300;
            if (is_default_export(hir, entry.earlier) && is_default_export(hir, entry.later)) code = 2528;
            else if (is_block_scoped(hir, bound, entry.earlier) || is_block_scoped(hir, bound, entry.later)) code = 2451;
            if (!_.add_decl_name_early_error(_.ctx, file, entry.later, code)) _.early_error_at(Span{ file: file, start: 0, end: 0 }, 2528, .None);
        }
    }
    fn check_import_redeclaration_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        if (hir.is_js(hir.ctx)) return;
        const bound = _.bound_of(_.ctx, file);
        let declarations = VecBuf<DeclSymPair>{};
        for (pair of _.symbols_of_alias_decls(_.ctx, file)) declarations.push(pair);
        for (rej of bound.redeclarations(bound.ctx)) declarations.push(DeclSymPair{ decl: rej.decl, sym: _.files.sym_of(_.files.ctx, file, rej.symbol) });
        const values = SYM_VALUE | SYM_EXPORT_VALUE;
        let first_of_file = VecBuf<SymStartEntry>{};
        for (pair of declarations.slice()) {
            const is_type_only = _.files.is_type_only_import_or_export(_.files.ctx, file, pair.decl);
            const is_of_file = switch (pair.decl) {
                .ImportEquals => !is_type_only,
                else => (_.files.sym_flags(_.files.ctx, pair.sym) & values) != 0 && !is_import_decl(pair.decl)
                    && !_.is_erased_syntax(_.ctx, file, hir.node_of_decl(hir.ctx, pair.decl)),
            };
            if (is_of_file) record_min_start(*first_of_file, pair.sym, _.get_error_range_for_node(_.ctx, file, hir.node_of_decl(hir.ctx, pair.decl)).start);
        }
        for (pair of declarations.slice()) {
            if (!is_import_decl(pair.decl) || _.files.is_type_only_import_or_export(_.files.ctx, file, pair.decl)) continue;
            if (first := find_min_start(first_of_file.slice(), pair.sym)) {
                const r = _.get_error_range_for_node(_.ctx, file, hir.node_of_decl(hir.ctx, pair.decl));
                if (first < r.start) _.early_error_at(Span{ file: file, start: r.start, end: r.end }, 2440, .{ Sym: pair.sym });
            }
        }
    }
    fn is_javascript_of_package(file: FileId): bool {
        const hir = _.hir_of(_.ctx, file);
        return hir.is_js(hir.ctx) && _.files.is_from_external_library(_.files.ctx, file);
    }
    fn check_constant_assignment_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        const is_bundled = _.files.builds_executable && !_.is_left_to_loader(_.ctx, file) && !_.is_javascript_of_package(file);
        for (store of bound.stores(bound.ctx)) {
            let name: Atom = 0;
            switch (hir.expr_kind(hir.ctx, store.target)) { .Ident => |n| { name = n; }, else => continue }
            const pos = hir.expr_pos(hir.ctx, store.target);
            if (hir.is_in_known_evaluation(hir.ctx, pos)) continue;
            let code: u32 = 0;
            switch (bound.binding_kind(bound.ctx, store.symbol)) {
                .Const => {
                    if (!has_decl_in_text(hir, bound.symbol_decls(bound.ctx, store.symbol))) continue;
                    const container = bound.symbol_parent(bound.ctx, store.symbol);
                    if (!is_bundled && !(container != null && container.? != bound.file_symbol)) continue;
                    code = 2588;
                },
                .Import => { if (!is_bundled) continue; code = 2632; },
                .Other => continue,
            }
            _.early_error_at(_.span_of_token(_.ctx, file, pos), code, .{ Atom: name });
        }
    }

    fn check_namespace_member_assignment_early_errors(*_, file: FileId) {
        const hir = _.hir_of(_.ctx, file);
        const bound = _.bound_of(_.ctx, file);
        if (_.files.allows_es_module_mark || _.is_left_to_loader(_.ctx, file)
            || _.is_javascript_of_package(file) || !hir.has_namespace_import(hir.ctx)) return;
        let targets = VecBuf<TargetCode>{};
        for (e of _.exprs_of_tag(_.ctx, file, .Dot)) {
            if (bound.is_reached(bound.ctx, e) && bound.has_assignment_target(bound.ctx, hir, e)) targets.push(TargetCode{ expr: e, code: 2540 });
        }
        for (e of _.exprs_of_tag(_.ctx, file, .Index)) {
            if (bound.is_reached(bound.ctx, e) && bound.has_assignment_target(bound.ctx, hir, e)) targets.push(TargetCode{ expr: e, code: 2540 });
        }
        for (e of _.exprs_of_tag(_.ctx, file, .Unary)) {
            switch (hir.expr_kind(hir.ctx, e)) {
                .Unary => |u| {
                    if (u.op == .Delete && bound.is_reached(bound.ctx, e)) {
                        targets.push(TargetCode{ expr: hir.skip_type_assertions(hir.ctx, u.operand), code: 2704 });
                    }
                },
                else => {},
            }
        }
        for (item of targets.slice()) {
            const star = star_of_expr(hir, bound, item.expr) ?? continue;
            if (hir.is_in_known_evaluation(hir.ctx, hir.expr_pos(hir.ctx, item.expr))) continue;
            let at_pos: u32 = 0;
            let member_name: Atom? = null;
            switch (hir.expr_kind(hir.ctx, item.expr)) {
                .Dot => |d| { at_pos = hir.name_pos(hir.ctx, item.expr); member_name = d.name; },
                .Index => |idx| {
                    switch (hir.expr_kind(hir.ctx, idx.index)) {
                        .String => |s| { at_pos = hir.expr_pos(hir.ctx, idx.index); member_name = s; },
                        else => { at_pos = hir.expr_pos(hir.ctx, star.expr); },
                    }
                },
                else => continue,
            }
            const at = _.span_of_token(_.ctx, file, at_pos);
            if (mn := member_name) {
                if (item.code == 2540) _.early_error_at(at, item.code, .{ Atom: mn });
                else _.early_error_at(at, item.code, .None);
            } else {
                _.early_error_at(at, 2632, .{ Atom: star.name });
            }
        }
    }

    fn check_export_early_errors(*_, file: FileId) {
        _.check_local_export_names(_.ctx, file);
        const hir = _.hir_of(_.ctx, file);
        if (!hir.is_js(hir.ctx)) return;
        const bound = _.bound_of(_.ctx, file);
        for (exp of hir.exports(hir.ctx)) {
            if (exp.has_module_specifier || exp.type_only || bound.is_parent_none_of_stmt(bound.ctx, exp.stmt)) continue;
            for (item of exp.items) {
                const spec = hir.export_spec(hir.ctx, item);
                if (spec.type_only) continue;
                switch (bound.exported_binding(bound.ctx, item)) {
                    .Free => _.early_error_at(Span{ file: file, start: spec.local_pos, end: 0 }, 2661, .{ Atom: spec.local }),
                    .Symbol, .Arguments, .CommonJs => {},
                }
            }
        }
    }
}

fn record_min_start(buf: *VecBuf<SymStartEntry>, sym: Sym, start: u32) {
    for (*e of buf.slice_mut()) { if (e.sym == sym) { if (start < e.start) e.start = start; return; } }
    buf.push(SymStartEntry{ sym: sym, start: start });
}
fn find_min_start(entries: []const SymStartEntry, sym: Sym): u32? {
    for (e of entries) { if (e.sym == sym) return e.start; }
    return null;
}
fn star_of_expr(hir: HirDeclsView, bound: BoundDeclsView, expr: ExprId): StarRef? {
    let raw_obj: ExprId = 0; let chain: Chain = .Optional;
    switch (hir.expr_kind(hir.ctx, expr)) {
        .Dot => |d| { raw_obj = d.obj; chain = d.chain; },
        .Index => |idx| { raw_obj = idx.obj; chain = idx.chain; },
        else => return null,
    }
    if (chain != .No) return null;
    const obj = hir.skip_type_assertions(hir.ctx, raw_obj);
    let name: Atom = 0;
    switch (hir.expr_kind(hir.ctx, obj)) { .Ident => |n| { name = n; }, else => return null }
    let sym_id: SymbolId = 0;
    switch (bound.binding_of_expr(bound.ctx, obj)) { .Symbol => |s| { sym_id = s; }, else => return null }
    for (d of bound.symbol_decls(bound.ctx, sym_id)) {
        switch (d) { .ImportNamespace => return StarRef{ expr: obj, name: name }, else => {} }
    }
    return null;
}
fn is_import_decl(decl: Decl): bool { return switch (decl) { .ImportDefault, .ImportNamespace, .ImportSpec => true, else => false }; }
fn has_decl_in_text(hir: HirDeclsView, decls: []const Decl): bool {
    for (d of decls) {
        switch (d) {
            .Var => |pat| { const r = hir.pat_range(hir.ctx, pat); if (r.start != r.end) return true; },
            .Require => |pat| { const r = hir.pat_range(hir.ctx, pat); if (r.start != r.end) return true; },
            else => return true,
        }
    }
    return false;
}
fn is_default_export(hir: HirDeclsView, decl: Decl): bool {
    return switch (decl) {
        .ExportExpr => |s| hir.is_export_default_stmt(hir.ctx, s),
        .Fn => |f| (hir.fn_flags(hir.ctx, f) & FLAGS_DEFAULT) != 0,
        .Class => |c| (hir.class_flags(hir.ctx, c) & FLAGS_DEFAULT) != 0,
        .ExportSpec => |x| hir.export_spec_exported(hir.ctx, x) == ATOM_DEFAULT,
        else => false,
    };
}
fn is_block_scoped(hir: HirDeclsView, bound: BoundDeclsView, decl: Decl): bool {
    return switch (decl) {
        .Class => true,
        .Var => |pat| if (d := bound.root_var_decl(bound.ctx, pat)) hir.var_decl_kind(hir.ctx, d) != .Var else false,
        .Require => |pat| if (d := bound.root_var_decl(bound.ctx, pat)) hir.var_decl_kind(hir.ctx, d) != .Var else false,
        else => false,
    };
}
