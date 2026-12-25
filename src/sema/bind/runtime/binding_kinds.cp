// Source: bun-v1.5.0 src/sema/bind/runtime/binding_kinds.rs | Eco: standalone
//! Records and classifies runtime binding kinds for declared symbols.

pub type SymbolId = u32;
pub type PatId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type StmtId = u32;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;

pub enum BindingKind: u8 {
    NoBinding = 0, Var = 1, Let = 2, Const = 3, Parameter = 4, Function = 5,
    FunctionName = 6, Class = 7, Import = 8, SimpleCatchParameter = 9, TypeScriptContainer = 10,

    fn rank(): u8 { return @intFromEnum(_); }
    static fn max(a: BindingKind, b: BindingKind): BindingKind { return if (a.rank() >= b.rank()) a else b; }
}

pub enum DeclarationKind: u8 {
    Var, Parameter, TopLevelFunction, BlockFunction, Lexical, Import,
    SimpleCatchParameter, Enum, Namespace, ImportEquals, ImplicitBlockFunction,
    BlockScopedRequire, NoBinding,
}

pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum FnKind: u8 { Expr, Decl, Other }
pub enum ClassOwner: u8 { Stmt, Expr }
pub union(enum) Decl {
    Var: PatId, Param: PatId, Require: PatId, Fn: FnId, Class: ClassId,
    Enum: u32, Module: u32, EnumMember: u32, ExportExpr: StmtId, Other: u32,
}
pub struct DeclSlice { start: u32 = 0, len: u32 = 0 }
pub struct HirFileView { fn_kinds: []const FnKind = [], stmt_is_export_default: []const bool = [] }

pub type OptVarKind = VarKind?;
pub type OptSymbolId = SymbolId?;
pub const ExportedValueFn = *const fn (*!?, SymbolId) SymbolId;
pub const VariableKindFn = *const fn (*!?, PatId) OptVarKind;
pub const DeclarationKindFn = *const fn (*!?, Decl) DeclarationKind;
pub const DeclaredBindingSymFn = *const fn (*!?, Decl) OptSymbolId;

pub struct BoundBuilderView {
    ctx: *!? = null,
    first_appended_symbol: u32 = 0,
    binding_kinds: []BindingKind = [],
    valueless_symbols: []const u64 = [],
    symbol_decls: []const DeclSlice = [],
    decl_pool: []const Decl = [],
    class_owner: []const ClassOwner = [],
    enum_member_symbol: []const SymbolId = [],
    exported_value_fn: ExportedValueFn,
    variable_kind_fn: VariableKindFn,
    declaration_kind_fn: DeclarationKindFn,
    declared_binding_sym_fn: DeclaredBindingSymFn,
}

fn hasBit(words: []const u64, index: usize): bool {
    const word = index / 64;
    if (word >= words.len) return false;
    const shift: u6 = @intCast(index % 64);
    return ((words[word] >> shift) & 1) != 0;
}

pub fn recordBindingKind(bound: *BoundBuilderView, symbol: SymbolId, kind: BindingKind) {
    const idx: usize = @intCast(symbol);
    bound.binding_kinds[idx] = BindingKind.max(bound.binding_kinds[idx], kind);
}

pub fn recordDeclaredBindingKinds(hir: HirFileView, bound: *BoundBuilderView) {
    let index: u32 = 0;
    while (index < bound.first_appended_symbol) : (index += 1) {
        const symbol: SymbolId = index;
        recordBindingKind(bound, symbol, declaredBindingKind(hir, bound.*, symbol));
        const exported = bound.exported_value_fn(bound.ctx, symbol);
        if (exported != symbol) {
            recordBindingKind(bound, exported, declaredBindingKindOf(hir, bound.*, symbol, exported));
        }
    }
}

pub fn variableBindingKind(hir: HirFileView, bound: BoundBuilderView, pat: PatId): BindingKind {
    * = hir;
    const vk = bound.variable_kind_fn(bound.ctx, pat) ?? return .NoBinding;
    return switch (vk) { .Var => .Var, .Let => .Let, .Const, .Using, .AwaitUsing => .Const };
}

fn declaredBindingKind(hir: HirFileView, bound: BoundBuilderView, symbol: SymbolId): BindingKind {
    return declaredBindingKindOf(hir, bound, symbol, symbol);
}

fn declaredBindingKindOf(hir: HirFileView, bound: BoundBuilderView, listing: SymbolId, binding: SymbolId): BindingKind {
    if (hasBit(bound.valueless_symbols, @as(usize, @intCast(binding)))) return .NoBinding;
    let highest: BindingKind = .NoBinding;
    const slice = bound.symbol_decls[@as(usize, @intCast(listing))];
    const s: usize = @intCast(slice.start);
    for (decl of bound.decl_pool[s .. s + @as(usize, @intCast(slice.len))]) {
        const kind = declarationBindingKind(hir, bound, decl);
        if (kind.rank() > highest.rank() && runtimeSymbol(bound, decl) == binding) highest = kind;
    }
    return highest;
}

pub fn declarationBindingKind(hir: HirFileView, bound: BoundBuilderView, decl: Decl): BindingKind {
    return switch (bound.declaration_kind_fn(bound.ctx, decl)) {
        .Var => .Var,
        .Parameter => .Parameter,
        .TopLevelFunction, .BlockFunction => .Function,
        .Lexical => lexicalBindingKind(hir, bound, decl),
        .Import => .Import,
        .SimpleCatchParameter => .SimpleCatchParameter,
        .Enum, .Namespace, .ImportEquals => typescriptBindingKind(decl),
        .ImplicitBlockFunction, .BlockScopedRequire => .NoBinding,
        .NoBinding => exportedBindingKind(hir, decl),
    };
}

fn lexicalBindingKind(hir: HirFileView, bound: BoundBuilderView, decl: Decl): BindingKind {
    return switch (decl) {
        .Var pat => variableBindingKind(hir, bound, pat),
        .Param pat => variableBindingKind(hir, bound, pat),
        .Require pat => variableBindingKind(hir, bound, pat),
        .Fn f => switch (hir.fn_kinds[@as(usize, @intCast(f))]) {
            .Expr => .FunctionName, .Decl => .Function, .Other => .NoBinding,
        },
        .Class c => switch (bound.class_owner[@as(usize, @intCast(c))]) { .Stmt => .Class, .Expr => .NoBinding },
        else => .NoBinding,
    };
}

fn typescriptBindingKind(decl: Decl): BindingKind {
    return switch (decl) {
        .Enum, .Module => .TypeScriptContainer,
        .Var, .Param, .Require, .Fn, .Class => .NoBinding,
        else => .Const,
    };
}

fn isDefaultExport(hir: HirFileView, statement: StmtId): bool {
    const idx: usize = @intCast(statement);
    return idx < hir.stmt_is_export_default.len && hir.stmt_is_export_default[idx];
}

fn exportedBindingKind(hir: HirFileView, decl: Decl): BindingKind {
    return switch (decl) {
        .EnumMember => .Const,
        .ExportExpr stmt => if (isDefaultExport(hir, stmt)) .Let else .NoBinding,
        else => .NoBinding,
    };
}

fn runtimeSymbol(bound: BoundBuilderView, decl: Decl): SymbolId {
    return switch (decl) {
        .EnumMember member => bound.enum_member_symbol[@as(usize, @intCast(member))],
        else => bound.declared_binding_sym_fn(bound.ctx, decl) ?? SYMBOL_NONE,
    };
}
