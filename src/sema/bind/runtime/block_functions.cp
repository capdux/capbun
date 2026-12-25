// Source: bun-v1.5.0 src/sema/bind/runtime/block_functions.rs | Eco: standalone
//! Annex B block-scoped function hoisting and inner class name bindings.

pub type Atom = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type StmtId = u32;
pub type ScopeId = u32;
pub type SymbolId = u32;
pub type ModifierId = u32;

pub const ATOM_NONE: Atom = 0;
pub const ATOM_ARGUMENTS: Atom = 1;
pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;

pub const RARE_DECLARATION_AS_BODY: u32 = 1 << 0;
pub const FLAG_AMBIENT: u32 = 1 << 0;
pub const FLAG_TYPE_ONLY: u32 = 1 << 1;
pub const FLAG_ASYNC: u32 = 1 << 2;
pub const FLAG_GENERATOR: u32 = 1 << 3;

pub const SYM_FUNCTION: u32 = 1 << 0;
pub const SYM_PARAMETER: u32 = 1 << 1;
pub const SYM_FUNCTION_SCOPED_VAR: u32 = 1 << 2;
pub const SYM_CLASS: u32 = 1 << 3;

pub enum FnKind: u8 { Decl, Other }
pub enum FunctionPosition: u8 { TopLevel, Block, ImplicitBlock }
pub enum DeclarationKind: u8 { Var, Lexical, Import, ImportEquals, BlockFunction, SimpleCatchParameter, Other }
pub enum BindingKind: u8 { Var, Function, ClassInnerName }
pub enum ClassOwnerKind: u8 { Stmt, Expr }
pub enum ModifierKind: u8 { Decorator, Other }

pub union(enum) StmtKind { Labeled: StmtId, Fn: FnId, ExportAssign: void, Other: void }
pub union(enum) FnOwner { Stmt: StmtId, Other: void }
pub union(enum) ScopeKind { File: void, Fn: FnId, VarOther: void, Block: void }
pub union(enum) CodeUnit { File: void, Function: FnId }
pub union(enum) Binding { Symbol: SymbolId, Arguments: CodeUnit, CommonJs: void, Free: void }
pub union(enum) Decl { Fn: FnId, Class: ClassId, Other: void }

pub struct FnInfo { kind: FnKind = .Other, has_body: bool = false, name: Atom = ATOM_NONE, flags: u32 = 0, owner: FnOwner = .Other }
pub struct ImportEqualsInfo { is_require: bool = false, flags: u32 = 0 }
pub struct ScopeInfo { kind: ScopeKind = .Block, parent: ScopeId = SCOPE_NONE }
pub struct ClassInfo { name: Atom = ATOM_NONE, flags: u32 = 0, modifiers: []const ModifierId = [] }
pub struct Declaration { decl: Decl, kind: DeclarationKind }
pub struct VisibleBinding { symbol: SymbolId, kind: DeclarationKind }
pub struct ScopeAndPos { scope: ScopeId, pos: FunctionPosition }
pub struct AnnexBFunction { function: FnId, block_symbol: SymbolId, var_symbol: SymbolId, arguments_of: CodeUnit? }
pub struct ParameterVarCopy { function: FnId, parameter: SymbolId, variable: SymbolId }

pub fn hasBit(words: []const u64, idx: usize): bool {
    const w = idx / 64;
    if (w >= words.len) return false;
    const shift: u6 = @intCast(idx % 64);
    return ((words[w] >> shift) & 1) != 0;
}

pub fn isVarScope(kind: ScopeKind): bool {
    return switch (kind) { .File, .Fn _, .VarOther => true, .Block => false };
}

pub struct BlockFnCtx {
    ctx: *!? = null,
    rare_syntax: u32 = 0,
    has_ts_semantics: bool = false,
    legacy_decorators: bool = false,
    stmts: []const StmtKind = [],
    stmt_scopes: []const ScopeId = [],
    body_stmts: []const StmtId = [],
    fns: []const FnInfo = [],
    fn_symbols: []const SymbolId = [],
    import_equals: []const ImportEqualsInfo = [],
    scopes: []const ScopeInfo = [],
    classes: []const ClassInfo = [],
    class_scopes: []const ScopeId = [],
    class_owners: []const ClassOwnerKind = [],
    class_symbols: []const SymbolId = [],
    modifiers: []const ModifierKind = [],
    commonjs_var_names: []const Atom = [],
    is_sloppy: *const fn (*!?, ScopeId) bool,
    function_position: *const fn (*!?, FnId) FunctionPosition,
    implicit_block_scope: *const fn (*!?, FnId) ScopeId,
    append_binding: *const fn (*!?, ScopeId, Atom, u32, BindingKind, Declaration) SymbolId,
    append_symbol: *const fn (*!?, Atom, u32, BindingKind, Decl, ScopeId) SymbolId,
    record_binding_kind: *const fn (*!?, SymbolId, BindingKind),
    mark_var_stored_by_block_fn: *const fn (*!?, SymbolId),
    push_annex_b: *const fn (*!?, AnnexBFunction),
    push_declared_symbol: *const fn (*!?, Decl, SymbolId),
    hide_symbol: *const fn (*!?, SymbolId),
    symbol_flags: *const fn (*!?, SymbolId) u32,
    symbol_decls: *const fn (*!?, SymbolId) []const Decl,
    declaration_kind: *const fn (*!?, Decl) DeclarationKind,
    has_arguments: *const fn (*!?, FnId) bool,
    is_param_var_copy: *const fn (*!?, SymbolId) bool,
    visible_binding: *const fn (*!?, ScopeId, Atom) VisibleBinding?,
    has_body_variables: *const fn (*!?, ScopeId) bool,
    push_param_var_copy: *const fn (*!?, ParameterVarCopy),
    exported_value: *const fn (*!?, SymbolId) SymbolId,
    push_inner_class_symbol: *const fn (*!?, ClassId, SymbolId),
    symbol_scope: *const fn (*!?, SymbolId) ScopeId,
    push_decorated_class_own: *const fn (*!?, SymbolId, SymbolId),
}

pub fn hasSloppyLabeledFunction(c: BlockFnCtx, strict_scopes: []const u64): bool {
    if ((c.rare_syntax & RARE_DECLARATION_AS_BODY) == 0) return false;
    const n = if (c.stmts.len < c.stmt_scopes.len) c.stmts.len else c.stmt_scopes.len;
    let i: usize = 0;
    while (i < n) : (i += 1) {
        const body_id = switch (c.stmts[i]) { .Labeled b => b, else => continue };
        const scope = c.stmt_scopes[i];
        if (scope == SCOPE_NONE || hasBit(strict_scopes, scope)) continue;
        if (body_id < c.stmts.len) {
            if (switch (c.stmts[body_id]) { .Fn _ => true, else => false }) return true;
        }
    }
    return false;
}

pub fn isBlockFunctionDeclaration(c: BlockFnCtx, f: FnId): bool {
    const info = c.fns[f];
    return info.kind == .Decl && info.has_body && info.name != ATOM_NONE && (info.flags & FLAG_AMBIENT) == 0;
}

fn hasTypescriptCommonjsSyntax(c: BlockFnCtx): bool {
    const erased = FLAG_TYPE_ONLY | FLAG_AMBIENT;
    for (imp of c.import_equals) {
        if (imp.is_require && (imp.flags & erased) == 0) return true;
    }
    for (st of c.body_stmts) {
        if (switch (c.stmts[st]) { .ExportAssign => true, else => false }) return true;
    }
    return false;
}

pub struct BlockFunctionBinder {
    c: BlockFnCtx,

    fn hoistBlockFunctions(*_) {
        const are_hoisted = !hasTypescriptCommonjsSyntax(_.c);
        let idx: usize = 0;
        while (idx < _.c.fns.len) : (idx += 1) {
            const f: FnId = @intCast(idx);
            const sp = _.functionDeclarationPosition(f) ?? continue;
            let block_symbol: SymbolId = SYMBOL_NONE;
            let start: ScopeId = SCOPE_NONE;
            switch (sp.pos) {
                .TopLevel => continue,
                .Block => {
                    block_symbol = _.c.fn_symbols[idx];
                    start = _.c.scopes[sp.scope].parent;
                },
                .ImplicitBlock => {
                    block_symbol = _.createImplicitBlockSymbol(f);
                    start = sp.scope;
                },
            }
            const is_plain = (_.c.fns[idx].flags & (FLAG_ASYNC | FLAG_GENERATOR)) == 0;
            if (!is_plain || !are_hoisted || !_.c.is_sloppy(_.c.ctx, sp.scope)) continue;
            const target = _.findAnnexBTarget(f, start) ?? continue;
            let var_symbol: SymbolId = block_symbol;
            let args_of: CodeUnit? = null;
            switch (target) {
                .Symbol sym => var_symbol = sym,
                .Arguments unit => args_of = unit,
                .CommonJs, .Free => continue,
            }
            if (args_of == null) {
                _.c.record_binding_kind(_.c.ctx, var_symbol, .Var);
                _.c.mark_var_stored_by_block_fn(_.c.ctx, var_symbol);
            }
            _.c.push_annex_b(_.c.ctx, AnnexBFunction{
                function: f,
                block_symbol: block_symbol,
                var_symbol: var_symbol,
                arguments_of: args_of,
            });
        }
    }

    fn functionDeclarationPosition(f: FnId): ScopeAndPos? {
        if (!isBlockFunctionDeclaration(_.c, f)) return null;
        const st = switch (_.c.fns[f].owner) { .Stmt s => s, .Other => return null };
        if (st >= _.c.stmt_scopes.len) return null;
        const scope = _.c.stmt_scopes[st];
        if (scope == SCOPE_NONE) return null;
        return ScopeAndPos{ scope: scope, pos: _.c.function_position(_.c.ctx, f) };
    }

    fn createImplicitBlockSymbol(*_, f: FnId): SymbolId {
        const name = _.c.fns[f].name;
        const scope = _.c.implicit_block_scope(_.c.ctx, f);
        std.debug.assert(scope != SCOPE_NONE);
        const decl = Decl{ Fn: f };
        const block_sym = _.c.append_binding(_.c.ctx, scope, name, SYM_FUNCTION, .Function, Declaration{ decl: decl, kind: .BlockFunction });
        _.c.push_declared_symbol(_.c.ctx, decl, block_sym);
        const declared = _.c.fn_symbols[f];
        if (_.c.symbol_decls(_.c.ctx, declared).len == 1) _.c.hide_symbol(_.c.ctx, declared);
        return block_sym;
    }

    fn blocksAnnexBVar(symbol: SymbolId): bool {
        if ((_.c.symbol_flags(_.c.ctx, symbol) & SYM_PARAMETER) != 0) return true;
        for (d of _.c.symbol_decls(_.c.ctx, symbol)) {
            const k = _.c.declaration_kind(_.c.ctx, d);
            if (k == .Lexical || k == .Import || k == .ImportEquals) return true;
        }
        return false;
    }

    fn findOwnerOfArguments(scope: ScopeId, declared: SymbolId?): CodeUnit? {
        const owner: CodeUnit = switch (_.c.scopes[scope].kind) {
            .File => CodeUnit.File,
            .Fn func => if (_.c.has_arguments(_.c.ctx, func)) CodeUnit{ Function: func } else return null,
            else => return null,
        };
        if (sym := declared) {
            for (d of _.c.symbol_decls(_.c.ctx, sym)) {
                if (_.c.declaration_kind(_.c.ctx, d) != .Var) return null;
            }
            if (_.c.is_param_var_copy(_.c.ctx, sym)) return null;
        }
        return owner;
    }

    fn findAnnexBTarget(*_, f: FnId, start: ScopeId): Binding? {
        const name = _.c.fns[f].name;
        let scope = start;
        while (true) {
            if (scope == SCOPE_NONE || scope >= _.c.scopes.len) return null;
            if (isVarScope(_.c.scopes[scope].kind)) break;
            if (vis := _.c.visible_binding(_.c.ctx, scope, name)) {
                if (vis.kind != .SimpleCatchParameter) return null;
            }
            scope = _.c.scopes[scope].parent;
        }
        let is_wrapper = false;
        if (switch (_.c.scopes[scope].kind) { .File => true, else => false }) {
            for (param_name of _.c.commonjs_var_names) {
                if (param_name == name) { is_wrapper = true; break; }
            }
        }
        const vis = _.c.visible_binding(_.c.ctx, scope, name);
        const sym_opt: SymbolId? = if (v := vis) v.symbol else null;
        if (name == ATOM_ARGUMENTS) {
            if (owner := _.findOwnerOfArguments(scope, sym_opt)) {
                switch (owner) {
                    .Function func => {
                        if (_.c.has_body_variables(_.c.ctx, scope)) {
                            const variable = _.appendHoistedVariable(f, scope);
                            _.c.push_param_var_copy(_.c.ctx, ParameterVarCopy{
                                function: func,
                                parameter: SYMBOL_NONE,
                                variable: variable,
                            });
                            return Binding{ Symbol: variable };
                        }
                    },
                    .File => {},
                }
                return Binding{ Arguments: owner };
            }
        }
        if (sym := sym_opt) {
            if (!is_wrapper && !_.blocksAnnexBVar(sym)) {
                return Binding{ Symbol: _.c.exported_value(_.c.ctx, sym) };
            }
            return null;
        }
        const variable = _.appendHoistedVariable(f, scope);
        if (!is_wrapper) return Binding{ Symbol: variable };
        return null;
    }

    fn appendHoistedVariable(*_, f: FnId, scope: ScopeId): SymbolId {
        const decl = Decl{ Fn: f };
        return _.c.append_binding(_.c.ctx, scope, _.c.fns[f].name, SYM_FUNCTION_SCOPED_VAR, .Var, Declaration{ decl: decl, kind: .Var });
    }

    fn createClassBindings(*_) {
        let idx: usize = 0;
        while (idx < _.c.classes.len) : (idx += 1) {
            const cls = _.c.classes[idx];
            const scope = _.c.class_scopes[idx];
            if (scope == SCOPE_NONE || cls.name == ATOM_NONE || (cls.flags & FLAG_AMBIENT) != 0) continue;
            const id: ClassId = @intCast(idx);
            const inner: SymbolId = switch (_.c.class_owners[idx]) {
                .Stmt => _.c.append_binding(_.c.ctx, scope, cls.name, SYM_CLASS, .ClassInnerName, Declaration{
                    decl: Decl{ Class: id },
                    kind: .Lexical,
                }),
                .Expr => {
                    const sym = _.c.class_symbols[idx];
                    _.c.record_binding_kind(_.c.ctx, sym, .ClassInnerName);
                    return sym;
                },
            };
            _.c.push_inner_class_symbol(_.c.ctx, id, inner);
            const has_legacy = _.c.has_ts_semantics && _.c.legacy_decorators;
            let has_dec = false;
            for (m of cls.modifiers) { if (_.c.modifiers[m] == .Decorator) { has_dec = true; break; } }
            if (has_legacy || !has_dec) continue;
            const sym_scope = _.c.symbol_scope(_.c.ctx, inner);
            const own_sym = _.c.append_symbol(_.c.ctx, cls.name, SYM_CLASS, .ClassInnerName, Decl{ Class: id }, sym_scope);
            _.c.push_decorated_class_own(_.c.ctx, inner, own_sym);
        }
    }
}
