// Source: bun-v1.5.0 src/sema/check/services/visited.rs | Eco: standalone

pub type FileId = u32; pub type Node = u32; pub type ExprId = u32; pub type StmtId = u32;
pub type PatId = u32; pub type PatPropId = u32; pub type FnId = u32; pub type ClassId = u32;
pub type InterfaceId = u32; pub type AliasId = u32; pub type EnumId = u32; pub type EnumMemberId = u32;
pub type ModuleId = u32; pub type ImportId = u32; pub type ImportEqualsId = u32; pub type ImportSpecId = u32;
pub type ExportSpecId = u32; pub type MemberId = u32; pub type PropId = u32; pub type ParamId = u32;
pub type TypeParamId = u32; pub type TypeNodeId = u32; pub type NameId = u32; pub type ParenId = u32;
pub type SymbolId = u32; pub type SymFlags = u32;

pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const SYM_TRANSIENT: SymFlags = 1 << 0;

pub struct ExprIndex { expr: ExprId, index: u32 }
pub struct ExprPair { element: ExprId, tag: ExprId }
pub struct DeclSym { decl: Decl, symbol: SymbolId }
pub struct TypeIndex { ty: TypeNodeId, index: u32 }
pub struct ImportEqualsIndex { id: ImportEqualsId, index: u32 }
pub struct PartRow { part: Part, row: Node }
pub struct SymbolEntry { flags: SymFlags, decls: []const Decl }

pub enum Kind: u8 {
    OmittedExpression, HeritageClause, ShorthandPropertyAssignment,
    ExternalModuleReference, ImportAttribute, NullKeyword, Other,
}
pub enum Part: u8 {
    Qualified, Name, BindingsName, PropertyName, NameLiteral,
    Literal, Operand, Label, Namespace, LocalName, Other,
}

pub union(enum) Decl {
    Fn: FnId, Class: ClassId, Interface: InterfaceId, Alias: AliasId, Enum: EnumId,
    EnumMember: EnumMemberId, Module: ModuleId, ImportEquals: ImportEqualsId,
    ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId,
    ExportSpec: ExportSpecId, ExportStarAs: StmtId, UmdGlobal: StmtId, TypeParam: TypeParamId,
}

pub union(enum) VisitedKind {
    Expression: ExprId, Parenthesized: ExprIndex, AccessName: ExprId, ModuleSpecifier: ExprId,
    ImportPhaseName: ExprId, ConstOfAsConst: ExprId, JsxIntrinsicTagName: ExprPair, JsxNamespacedNamePart,
    DeclarationName: DeclSym, SpecifierPropertyName: DeclSym, MemberName: MemberId, PropertyName: PropId,
    ImportAttributeName: PropId, BindingName: PatId, BindingPropertyName: PatPropId, ThisParameter: FnId,
    LiteralInMemberName: MemberId, LiteralInPropertyName: PropId, LiteralInBindingPropertyName: PatPropId,
    LiteralInEnumMemberName: EnumMemberId, LiteralType: TypeNodeId, LiteralTypeOperand: TypeNodeId,
    Label: StmtId, TypeReferenceName: TypeIndex, HeritageClauseName: TypeIndex,
    HeritageClauseQualifiedName: TypeIndex, ImportTypeQualifierName: TypeIndex,
    ImportEqualsName: ImportEqualsIndex, TypePredicateParameter: TypeNodeId,
}

pub union(enum) NodeData {
    Expr: ExprId, Stmt: StmtId, Paren: ParenId, Pat: PatId, Param: ParamId, Prop: PropId,
    Member: MemberId, EnumMember: EnumMemberId, TypeParam: TypeParamId, ImportSpec: ImportSpecId,
    ExportSpec: ExportSpecId, PatProp: PatPropId, Type: TypeNodeId, Name: NameId, Part: PartRow, Other,
}

pub union(enum) ExprKind { Ident, AsConst, ImportCall, Fn: FnId, Class: ClassId, Other }
pub union(enum) StmtKind {
    Fn: FnId, Class: ClassId, Interface: InterfaceId, TypeAlias: AliasId, Enum: EnumId,
    Module: ModuleId, ImportEquals: ImportEqualsId, Import: ImportId, ExportAsNamespace, Other,
}
pub union(enum) TypeNodeKind { Ref: u32, Import: u32, Other }

pub struct DeclSymbolMap {
    ptr: ([*]DeclSym)? = null, len: usize = 0, cap: usize = 0,
    fn slice(): []const DeclSym { if (p := _.ptr) return unsafe { p[0.._.len] }; let e: [0]DeclSym = undefined; return e[0..0]; }
    fn push(*_, item: DeclSym) {
        if (_.len == _.cap) {
            const nc: usize = if (_.cap == 0) 16 else _.cap * 2;
            unsafe {
                const mem = if (_.cap == 0) std.heap.c_allocator.alloc(DeclSym, nc) catch @panic("OOM")
                    else std.heap.c_allocator.realloc(_.ptr.?[0.._.cap], nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap = mem.len;
            }
        }
        unsafe { _.ptr.?[_.len] = item; }
        _.len += 1;
    }
    fn get(decl: Decl): SymbolId? {
        const items = _.slice();
        let i = items.len;
        while (i > 0) { i -= 1; if (std.meta.eql(items[i].decl, decl)) return items[i].symbol; }
        return null;
    }
    ~init() { if (_.cap > 0) { if (p := _.ptr) unsafe { std.heap.c_allocator.free(p[0.._.cap]); } } _.ptr = null; _.len = 0; _.cap = 0; }
}

pub struct SymbolLookup {
    ctx: *!? = null, get_fn: *const fn (*!?, Decl) SymbolId?,
    fn get(decl: Decl): SymbolId? { return _.get_fn(_.ctx, decl); }
}

pub struct HirVisitedView {
    ctx: *!? = null, parent: *const fn (*!?, Node) Node, row_of: *const fn (*!?, Node) Node,
    kind: *const fn (*!?, Node) Kind, data: *const fn (*!?, Node) NodeData, name_of: *const fn (*!?, Node) Node,
    is_jsx_tag_name: *const fn (*!?, Node) bool, expr_kind: *const fn (*!?, ExprId) ExprKind,
    stmt_kind: *const fn (*!?, StmtId) StmtKind, type_kind: *const fn (*!?, TypeNodeId) TypeNodeKind,
    import_equals_entity_start: *const fn (*!?, ImportEqualsId) u32?, is_specifier_expr: *const fn (*!?, ExprId) bool,
    parens: *const fn (*!?) []const ExprId, fn_this_param: *const fn (*!?, FnId) ParamId,
    find_non_qualified_ancestor: *const fn (*!?, Node) Node,
}

pub struct BoundVisitedView {
    ctx: *!? = null, symbols: *const fn (*!?) []const SymbolEntry,
    symbol_of_declaration: *const fn (*!?, Decl) SymbolId, param_fn: *const fn (*!?, usize) FnId,
}

pub struct VisitedChecker {
    ctx: *!? = null, hir_of: *const fn (*!?, FileId) HirVisitedView,
    bound_of: *const fn (*!?, FileId) BoundVisitedView, has_jsx_intrinsic_tag_name: *const fn (*!?, FileId, ExprId) bool,

    fn symbols_of_declarations(file: FileId): DeclSymbolMap {
        let symbols = DeclSymbolMap{};
        const bound = _.bound_of(_.ctx, file);
        const all = bound.symbols(bound.ctx);
        let idx: usize = 0;
        while (idx < all.len) : (idx += 1) {
            const entry = all[idx];
            if ((entry.flags & SYM_TRANSIENT) == 0) {
                const id = idx as SymbolId;
                for (decl of entry.decls) symbols.push(DeclSym{ decl: decl, symbol: id });
            }
        }
        return symbols;
    }

    fn visited_kind(file: FileId, node: Node, symbols: SymbolLookup): VisitedKind? {
        const hir = _.hir_of(_.ctx, file);
        if (hir.kind(hir.ctx, node) == .OmittedExpression) return null;
        const bound = _.bound_of(_.ctx, file);
        const parent = hir.parent(hir.ctx, node);
        return switch (hir.data(hir.ctx, node)) {
            .Expr => |e| _.visit_expr(file, hir, node, parent, e),
            .Paren => |p| visit_paren(hir, p),
            .Pat => |pat| visit_pat(hir, bound, parent, pat),
            .Name => |name| in_entity_name(hir, parent, name, false),
            .Part => |pr| visit_part(hir, bound, symbols, node, parent, pr),
            else => null,
        };
    }

    fn visit_expr(file: FileId, hir: HirVisitedView, node: Node, parent: Node, e: ExprId): VisitedKind {
        const parent_kind = hir.kind(hir.ctx, parent);
        switch (hir.data(hir.ctx, hir.row_of(hir.ctx, parent))) {
            .Expr => |element| {
                if (hir.is_jsx_tag_name(hir.ctx, node) && _.has_jsx_intrinsic_tag_name(_.ctx, file, e)) {
                    return .{ JsxIntrinsicTagName: ExprPair{ element: element, tag: e } };
                }
            },
            .Prop => |p| {
                if (parent_kind == .ShorthandPropertyAssignment && hir.name_of(hir.ctx, parent) == node) {
                    return .{ PropertyName: p };
                }
            },
            else => {},
        }
        if (hir.expr_kind(hir.ctx, e) == .Ident
            && (parent_kind == .ExternalModuleReference || hir.is_specifier_expr(hir.ctx, e)))
        {
            return .{ ModuleSpecifier: e };
        }
        return .{ Expression: e };
    }
}

fn symbol_of(bound: BoundVisitedView, symbols: SymbolLookup, decl: Decl): SymbolId? {
    const owned = bound.symbol_of_declaration(bound.ctx, decl);
    if (owned == SYMBOL_NONE) return symbols.get(decl);
    return owned;
}

fn name_of(bound: BoundVisitedView, symbols: SymbolLookup, decl: Decl): VisitedKind? {
    const sym = symbol_of(bound, symbols, decl) ?? return null;
    return .{ DeclarationName: DeclSym{ decl: decl, symbol: sym } };
}

fn in_entity_name(hir: HirVisitedView, parent: Node, name: NameId, is_access: bool): VisitedKind? {
    const owner = hir.find_non_qualified_ancestor(hir.ctx, parent);
    return switch (hir.data(hir.ctx, owner)) {
        .Type => |t| switch (hir.type_kind(hir.ctx, t)) {
            .Ref => |all_start| {
                const idx = TypeIndex{ ty: t, index: name - all_start };
                if (is_access) return .{ HeritageClauseQualifiedName: idx };
                if (hir.kind(hir.ctx, hir.parent(hir.ctx, owner)) == .HeritageClause) return .{ HeritageClauseName: idx };
                return .{ TypeReferenceName: idx };
            },
            .Import => |all_start| .{ ImportTypeQualifierName: TypeIndex{ ty: t, index: name - all_start } },
            .Other => null,
        },
        .Stmt => |s| switch (hir.stmt_kind(hir.ctx, s)) {
            .ImportEquals => |ie| {
                const all_start = hir.import_equals_entity_start(hir.ctx, ie) ?? return null;
                return .{ ImportEqualsName: ImportEqualsIndex{ id: ie, index: name - all_start } };
            },
            else => null,
        },
        else => null,
    };
}

fn visit_paren(hir: HirVisitedView, p: ParenId): VisitedKind {
    const parens = hir.parens(hir.ctx);
    const idx = p as usize;
    const e = parens[idx];
    let outer: u32 = 0;
    let i = idx + 1;
    while (i < parens.len && parens[i] == e) : (i += 1) outer += 1;
    return .{ Parenthesized: ExprIndex{ expr: e, index: outer } };
}

fn visit_pat(hir: HirVisitedView, bound: BoundVisitedView, parent: Node, pat: PatId): VisitedKind {
    switch (hir.data(hir.ctx, parent)) {
        .Param => |p| {
            const fn_id = bound.param_fn(bound.ctx, p as usize);
            if (hir.fn_this_param(hir.ctx, fn_id) == p) return .{ ThisParameter: fn_id };
        },
        else => {},
    }
    return .{ BindingName: pat };
}

fn visit_part(hir: HirVisitedView, bound: BoundVisitedView, symbols: SymbolLookup, node: Node, parent: Node, pr: PartRow): VisitedKind? {
    const row_data = hir.data(hir.ctx, pr.row);
    switch (pr.part) {
        .Qualified => return switch (row_data) { .Name => |name| in_entity_name(hir, parent, name, true), else => null },
        .Name => return visit_part_name(hir, bound, symbols, parent, row_data),
        .BindingsName => return switch (row_data) {
            .Stmt => |s| switch (hir.stmt_kind(hir.ctx, s)) {
                .Import => |i| name_of(bound, symbols, .{ ImportNamespace: i }),
                else => name_of(bound, symbols, .{ ExportStarAs: s }),
            },
            else => null,
        },
        .PropertyName => return switch (row_data) {
            .ImportSpec => |s| {
                const decl = Decl{ ImportSpec: s };
                const sym = symbol_of(bound, symbols, decl) ?? return null;
                return .{ SpecifierPropertyName: DeclSym{ decl: decl, symbol: sym } };
            },
            .ExportSpec => |s| {
                const decl = Decl{ ExportSpec: s };
                const sym = symbol_of(bound, symbols, decl) ?? return null;
                return .{ SpecifierPropertyName: DeclSym{ decl: decl, symbol: sym } };
            },
            .PatProp => |p| .{ BindingPropertyName: p },
            else => null,
        },
        .NameLiteral => return switch (row_data) {
            .Member => |m| .{ LiteralInMemberName: m },
            .Prop => |p| .{ LiteralInPropertyName: p },
            .PatProp => |p| .{ LiteralInBindingPropertyName: p },
            .EnumMember => |m| .{ LiteralInEnumMemberName: m },
            else => null,
        },
        .Literal => return switch (row_data) {
            .Type => |t| if (hir.kind(hir.ctx, node) != .NullKeyword) .{ LiteralType: t } else null,
            else => null,
        },
        .Operand => return switch (row_data) { .Type => |t| .{ LiteralTypeOperand: t }, else => null },
        .Label => return switch (row_data) { .Stmt => |s| .{ Label: s }, else => null },
        .Namespace, .LocalName => return .JsxNamespacedNamePart,
        .Other => return null,
    }
}

fn visit_part_name(hir: HirVisitedView, bound: BoundVisitedView, symbols: SymbolLookup, parent: Node, row_data: NodeData): VisitedKind? {
    return switch (row_data) {
        .Expr => |e| switch (hir.expr_kind(hir.ctx, e)) {
            .AsConst => .{ ConstOfAsConst: e },
            .ImportCall => .{ ImportPhaseName: e },
            .Fn => |f| name_of(bound, symbols, .{ Fn: f }),
            .Class => |c| name_of(bound, symbols, .{ Class: c }),
            else => .{ AccessName: e },
        },
        .Stmt => |s| switch (hir.stmt_kind(hir.ctx, s)) {
            .Fn => |f| name_of(bound, symbols, .{ Fn: f }),
            .Class => |c| name_of(bound, symbols, .{ Class: c }),
            .Interface => |i| name_of(bound, symbols, .{ Interface: i }),
            .TypeAlias => |a| name_of(bound, symbols, .{ Alias: a }),
            .Enum => |e| name_of(bound, symbols, .{ Enum: e }),
            .Module => |m| name_of(bound, symbols, .{ Module: m }),
            .ImportEquals => |ie| name_of(bound, symbols, .{ ImportEquals: ie }),
            .Import => |i| name_of(bound, symbols, .{ ImportDefault: i }),
            .ExportAsNamespace => {
                const decl = Decl{ UmdGlobal: s };
                const sym = symbol_of(bound, symbols, decl) ?? SYMBOL_NONE;
                return .{ DeclarationName: DeclSym{ decl: decl, symbol: sym } };
            },
            .Other => null,
        },
        .Member => |m| .{ MemberName: m },
        .Prop => |p| if (hir.kind(hir.ctx, parent) == .ImportAttribute) .{ ImportAttributeName: p } else .{ PropertyName: p },
        .EnumMember => |m| name_of(bound, symbols, .{ EnumMember: m }),
        .TypeParam => |p| name_of(bound, symbols, .{ TypeParam: p }),
        .ImportSpec => |s| name_of(bound, symbols, .{ ImportSpec: s }),
        .ExportSpec => |s| name_of(bound, symbols, .{ ExportSpec: s }),
        .Type => |t| .{ TypePredicateParameter: t },
        else => null,
    };
}
