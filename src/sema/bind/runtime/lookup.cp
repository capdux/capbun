// Source: bun-v1.5.0 src/sema/bind/runtime/lookup.rs | Eco: standalone
//! Runtime lexical scope lookup, evaluation visibility, and direct-mapped recent-lookup cache.

pub type ScopeId = u32;
pub type SymbolId = u32;
pub type FnId = u32;
pub type EnumId = u32;
pub type ModuleId = u32;
pub type ClassId = u32;
pub type InterfaceId = u32;
pub type Atom = u32;
pub type TableId = u32;
pub type Decl = u32;
pub type OptSymbolId = SymbolId?;
pub type OptGlobalCode = GlobalCode?;

pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const ATOM_ARGUMENTS: Atom = 1;
pub const ATOM_DEFAULT: Atom = 2;
pub const ATOM_MODULE: Atom = 3;
pub const ATOM_EXPORTS: Atom = 4;
pub const ATOM_REQUIRE: Atom = 5;
pub const ATOM_FILENAME: Atom = 6;
pub const ATOM_DIRNAME: Atom = 7;

pub const SYM_TYPE_PARAMETER: u32 = 1 << 0;
pub const SYM_PARAMETER: u32 = 1 << 1;
pub const SYM_ENUM_MEMBER: u32 = 1 << 2;
pub const SYM_VALUE: u32 = 1 << 3;
pub const SYM_ALIAS: u32 = 1 << 4;
pub const SYM_MODULE_MEMBER: u32 = 1 << 5;
pub const SYM_VARIABLE: u32 = 1 << 6;
pub const SYM_EXPORT_ONLY: u32 = 1 << 7;

pub enum CommonJsVariable: u8 {
    Module, Exports, Require, Filename, Dirname,

    fn atomName(): Atom {
        return switch (_) {
            .Module => ATOM_MODULE, .Exports => ATOM_EXPORTS, .Require => ATOM_REQUIRE,
            .Filename => ATOM_FILENAME, .Dirname => ATOM_DIRNAME,
        };
    }
}

pub const COMMONJS_VARIABLES: [5]CommonJsVariable = [
    CommonJsVariable.Module, CommonJsVariable.Exports, CommonJsVariable.Require,
    CommonJsVariable.Filename, CommonJsVariable.Dirname,
];

pub union(enum) CodeUnit { File, Function: FnId }
pub union(enum) Binding { Free, Symbol: SymbolId, Arguments: CodeUnit, CommonJs: CommonJsVariable }
pub union(enum) ScopeKind {
    File, Block, Fn: FnId, Param: FnId, With: u32, Class: ClassId,
    Interface: InterfaceId, Module: ModuleId, Enum: EnumId,
    ClassDecorators: ClassId, FieldInitializer: u32,
}
pub enum GlobalCode: u8 {
    Script, Module,
    fn isScript(): bool { return _ == .Script; }
}
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, StaticBlock }
pub enum ModuleFormat: u8 { Esm, CommonJs }
pub enum DeclarationKind: u8 {
    NoBinding, ImplicitBlockFunction, BlockScopedRequire, Var,
    TopLevelFunction, Lexical, Parameter, Other,
}

pub struct Scope { kind: ScopeKind = .Block, parent: ScopeId = SCOPE_NONE, symbol: SymbolId = SYMBOL_NONE, locals: TableId = 0 }
pub struct DeclRange { start: u32 = 0, len: u32 = 0 }
pub struct SymbolInfo { parent: SymbolId = SYMBOL_NONE, flags: u32 = 0, exports: TableId = 0, decls: DeclRange = DeclRange{} }
pub struct AppendedEntry { scope: ScopeId = SCOPE_NONE, name: Atom = 0, symbol: SymbolId = SYMBOL_NONE }
pub struct SymbolPair { key: u32 = 0, symbol: SymbolId = SYMBOL_NONE }
pub struct ParamVarCopy { variable: SymbolId = SYMBOL_NONE }
pub struct GlobalCodeEntry { func: FnId = 0, code: GlobalCode = .Script }
pub struct Found { binding: Binding = .Free, scope: ScopeId = SCOPE_NONE, entered_from: ScopeKind = .Block, dynamic_scope: ScopeId = SCOPE_NONE }
pub struct RecentEntry { valid: bool = false, scope: ScopeId = SCOPE_NONE, name: Atom = 0, found: Found = Found{} }

pub struct DynamicScopesView {
    ctx: *!? = null,
    scopes: []const u64 = [],
    parameter_eval_scopes: []const u64 = [],
    may_declare_fn: *const fn (*!?, ScopeId, Atom) bool,
    is_in_only_eval_fn: *const fn (*!?, ScopeId, u32) bool,

    fn mayDeclare(scope: ScopeId, name: Atom): bool { return _.may_declare_fn(_.ctx, scope, name); }
    fn isInOnlyEval(scope: ScopeId, pos: u32): bool { return _.is_in_only_eval_fn(_.ctx, scope, pos); }
}

pub struct HirView {
    ctx: *!? = null,
    has_known_evaluations: bool = false,
    fn_kinds: []const FnKind = [],
    enum_names: []const Atom = [],
    marked_format: ModuleFormat? = null,
    is_in_known_evaluation_fn: *const fn (*!?, u32) bool,
    is_among_parameters_fn: *const fn (*!?, FnId, ScopeKind, u32) bool,

    fn isInKnownEvaluation(pos: u32): bool { return _.is_in_known_evaluation_fn(_.ctx, pos); }
    fn isAmongParameters(func: FnId, from_kind: ScopeKind, pos: u32): bool {
        return _.is_among_parameters_fn(_.ctx, func, from_kind, pos);
    }
}

pub struct BoundView {
    ctx: *!? = null,
    file_symbol: SymbolId = SYMBOL_NONE,
    has_commonjs_indicator: bool = false,
    scopes: []const Scope = [],
    symbols: []const SymbolInfo = [],
    decls_pool: []const Decl = [],
    nested_names: []const u64 = [],
    valueless_symbols: []const u64 = [],
    container_parameters: []const SymbolPair = [],
    parameter_var_copies: []const ParamVarCopy = [],
    runtime_parent_scope_fn: *const fn (*!?, ScopeId) ScopeId,
    is_outside_body_variables_fn: *const fn (*!?, Binding) bool,
    find_in_table_fn: *const fn (*!?, TableId, Atom) OptSymbolId,
    exported_value_fn: *const fn (*!?, SymbolId) SymbolId,
    is_block_binding_fn: *const fn (*!?, ScopeKind, SymbolId) bool,
    is_external_module_fn: *const fn (*!?, ScopeId) bool,
    has_arguments_fn: *const fn (*!?, FnId) bool,
    declaration_kind_fn: *const fn (*!?, Decl) DeclarationKind,
}

pub struct RuntimeScopesView {
    ctx: *!? = null,
    appended_names: []const u64 = [],
    appended_bindings: []const AppendedEntry = [],
    body_variables: []const SymbolPair = [],
    is_scope_binding_fn: *const fn (*!?, SymbolId) bool,

    fn getAppended(scope: ScopeId, name: Atom): SymbolId? {
        for (entry of _.appended_bindings) {
            if (entry.scope == scope && entry.name == name) return entry.symbol;
        }
        return null;
    }
}

pub struct RecentLookups {
    enabled: bool = false,
    entries: [256]RecentEntry = [RecentEntry{}; 256],

    static fn create(lookup: Lookup): RecentLookups {
        const can_cache = !lookup.hir.has_known_evaluations
            && lookup.dynamic.scopes.len == 0
            && lookup.dynamic.parameter_eval_scopes.len == 0;
        return RecentLookups{ enabled: can_cache };
    }

    fn find(*_, lookup: Lookup, start: ScopeId, name: Atom, pos: u32): Found {
        if (!_.enabled) return lookup.find(start, name, pos);
        const key: u64 = ((start as u64) << 32) | (name as u64);
        const fib: u64 = ((0x9E37_79B9 as u64) << 32) | (0x7F4A_7C15 as u64);
        const slot: usize = @intCast((key *% fib) >> 56);
        const cur = _.entries[slot];
        if (cur.valid && cur.scope == start && cur.name == name) return cur.found;
        const found = lookup.find(start, name, pos);
        _.entries[slot] = RecentEntry{ valid: true, scope: start, name: name, found: found };
        return found;
    }
}

pub struct Lookup {
    hir: HirView,
    bound: BoundView,
    scopes: RuntimeScopesView,
    dynamic: DynamicScopesView,
    global_code: []const GlobalCodeEntry = [],

    fn findBinding(start: ScopeId, name: Atom): Binding {
        return _.find(start, name, 0xFFFF_FFFF).binding;
    }

    fn find(start: ScopeId, name: Atom, pos: u32): Found {
        let at = start;
        let from_kind: ScopeKind = .Block;
        let dynamic_scope: ScopeId = SCOPE_NONE;
        let inner: ScopeId = SCOPE_NONE;
        const is_evaluated = pos != 0xFFFF_FFFF && _.hir.isInKnownEvaluation(pos);
        const has_eval_scopes = _.dynamic.scopes.len > 0 || _.dynamic.parameter_eval_scopes.len > 0;
        const may_be_appended = mayHoldName(_.scopes.appended_names, name);
        if (!has_eval_scopes
            && _.global_code.len == 0
            && !may_be_appended
            && name != ATOM_ARGUMENTS
            && !mayHoldName(_.bound.nested_names, name))
        {
            while (at != SCOPE_NONE) {
                const scope = _.bound.scopes[@as(usize, @intCast(at))];
                if (scope.symbol != SYMBOL_NONE || scope.parent == SCOPE_NONE) break;
                if (isWithScope(scope.kind) && dynamic_scope == SCOPE_NONE) dynamic_scope = at;
                from_kind = scope.kind;
                inner = at;
                at = if (isClassDecoratorsScope(scope.kind))
                    _.bound.runtime_parent_scope_fn(_.bound.ctx, at)
                else
                    scope.parent;
            }
        }
        while (at != SCOPE_NONE) {
            const scope = _.bound.scopes[@as(usize, @intCast(at))];
            if (isWithScope(scope.kind) && dynamic_scope == SCOPE_NONE) dynamic_scope = at;
            const maybe_binding = _.findInScope(at, scope, from_kind, name, may_be_appended);
            if (b := maybe_binding) {
                if (!is_evaluated || _.findContainer(b) == null) {
                    return Found{ binding: b, scope: at, entered_from: from_kind, dynamic_scope: dynamic_scope };
                }
            }
            if (has_eval_scopes
                && dynamic_scope == SCOPE_NONE
                && _.hasVisibleEvalVariables(at, from_kind, pos)
                && _.dynamic.mayDeclare(at, name))
            {
                dynamic_scope = if (isParamScope(from_kind)) inner else at;
            }
            from_kind = scope.kind;
            if (_.globalCodeOf(scope.kind) != null) break;
            inner = at;
            at = if (isClassDecoratorsScope(scope.kind))
                _.bound.runtime_parent_scope_fn(_.bound.ctx, at)
            else
                scope.parent;
        }
        return Found{ binding: .Free, scope: SCOPE_NONE, entered_from: from_kind, dynamic_scope: dynamic_scope };
    }

    fn globalCodeOf(scope_kind: ScopeKind): GlobalCode? {
        const func_id: FnId = switch (scope_kind) {
            .Fn f => f,
            else => return null,
        };
        let lo: usize = 0;
        let hi = _.global_code.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = _.global_code[mid];
            if (entry.func == func_id) return entry.code;
            if (entry.func < func_id) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn findContainer(binding: Binding): SymbolId? {
        const sym: SymbolId = switch (binding) {
            .Symbol s => s,
            else => return null,
        };
        const parent = _.bound.symbols[@as(usize, @intCast(sym))].parent;
        if (parent != SYMBOL_NONE && parent != _.bound.file_symbol) return parent;
        return null;
    }

    fn findWithInside(start: ScopeId, body: ScopeId): ScopeId {
        let at = start;
        while (at != SCOPE_NONE && at != body) {
            if (isWithScope(_.bound.scopes[@as(usize, @intCast(at))].kind)) return at;
            at = _.bound.runtime_parent_scope_fn(_.bound.ctx, at);
        }
        return SCOPE_NONE;
    }

    fn hasVisibleEvalVariables(at: ScopeId, from_kind: ScopeKind, pos: u32): bool {
        const idx: usize = @intCast(at);
        if (hasBit(_.dynamic.parameter_eval_scopes, idx)) return true;
        if (!hasBit(_.dynamic.scopes, idx) || _.dynamic.isInOnlyEval(at, pos)) return false;
        return switch (_.bound.scopes[idx].kind) {
            .Fn f => !_.hir.isAmongParameters(f, from_kind, pos),
            else => true,
        };
    }

    fn isBehindEvalVariables(found: Found, name: Atom, pos: u32): bool {
        if (found.scope == SCOPE_NONE) return false;
        const idx: usize = @intCast(found.scope);
        if (!hasBit(_.dynamic.scopes, idx) || !_.dynamic.mayDeclare(found.scope, name)) return false;
        const func_id: FnId = switch (_.bound.scopes[idx].kind) {
            .Fn f => f,
            else => return false,
        };
        return _.bound.is_outside_body_variables_fn(_.bound.ctx, found.binding)
            && !_.hir.isAmongParameters(func_id, found.entered_from, pos);
    }

    fn findInScope(at: ScopeId, scope: Scope, from_kind: ScopeKind, name: Atom, may_be_appended: bool): Binding? {
        if (local := _.bound.find_in_table_fn(_.bound.ctx, scope.locals, name)) {
            if (binding := _.localBinding(scope.kind, from_kind, name, local)) {
                const gc = _.globalCodeOf(scope.kind);
                const is_of_script = gc != null && gc.? == .Script;
                if (is_of_script && isGlobalOfScript(_.bound, local)) return .Free;
                return binding;
            }
        }
        if (may_be_appended && isAppendedVisible(from_kind)) {
            if (appended := _.scopes.getAppended(at, name)) {
                return _.appendedBinding(scope.kind, from_kind, name, appended);
            }
        }
        if (member := _.findExportedMember(at, scope, name)) return Binding{ Symbol: member };
        switch (scope.kind) {
            .Enum e_id => {
                if (_.hir.enum_names[@as(usize, @intCast(e_id))] == name) {
                    if (param := findSymbolPair(_.bound.container_parameters, at)) return Binding{ Symbol: param };
                }
            },
            else => {},
        }
        if (name == ATOM_ARGUMENTS) {
            if (arg_binding := _.findArgumentsObject(scope.kind)) return arg_binding;
        }
        if (!isFileScope(scope.kind)) return null;
        for (variable of COMMONJS_VARIABLES) {
            if (variable.atomName() == name) {
                const is_written_module = _.hir.marked_format != null && _.hir.marked_format.? == .Esm;
                if (!is_written_module) return Binding{ CommonJs: variable };
                return null;
            }
        }
        return null;
    }

    fn localBinding(kind: ScopeKind, from_kind: ScopeKind, name: Atom, local: SymbolId): Binding? {
        const flags = _.bound.symbols[@as(usize, @intCast(local))].flags;
        const is_from_params = isParamScope(from_kind);
        const is_class_tp = (flags & SYM_TYPE_PARAMETER) != 0 && isClassOrInterfaceScope(kind);
        if (!_.scopes.is_scope_binding_fn(_.scopes.ctx, local)
            || is_class_tp
            || (is_from_params && (flags & SYM_PARAMETER) == 0))
        {
            return null;
        }
        const is_of_block = isModuleScope(kind) && _.bound.is_block_binding_fn(_.bound.ctx, kind, local);
        const sym = if (is_of_block) local else _.bound.exported_value_fn(_.bound.ctx, local);
        if (!is_from_params && name == ATOM_ARGUMENTS && _.isVar(local)) {
            let has_copy = false;
            for (copy of _.bound.parameter_var_copies) {
                if (copy.variable == local) { has_copy = true; break; }
            }
            if (!has_copy) {
                if (arg_b := _.findArgumentsObject(kind)) {
                    switch (arg_b) {
                        .Arguments => return arg_b,
                        else => {},
                    }
                }
            }
        }
        if (is_from_params || !isFnScope(kind)) return Binding{ Symbol: sym };
        const body_var = findSymbolPair(_.scopes.body_variables, sym);
        return Binding{ Symbol: if (v := body_var) v else sym };
    }

    fn appendedBinding(kind: ScopeKind, from_kind: ScopeKind, name: Atom, appended: SymbolId): Binding {
        if (name == ATOM_ARGUMENTS) {
            if (lb := _.localBinding(kind, from_kind, name, appended)) {
                switch (lb) {
                    .Arguments => return lb,
                    else => {},
                }
            }
        }
        return Binding{ Symbol: appended };
    }

    fn isVar(local: SymbolId): bool {
        const dr = _.bound.symbols[@as(usize, @intCast(local))].decls;
        const start: usize = @intCast(dr.start);
        const end = start + @as(usize, @intCast(dr.len));
        let i = start;
        while (i < end) : (i += 1) {
            const dk = _.bound.declaration_kind_fn(_.bound.ctx, _.bound.decls_pool[i]);
            if (dk != .NoBinding && dk != .ImplicitBlockFunction && dk != .BlockScopedRequire && dk != .Var) {
                return false;
            }
        }
        return true;
    }

    fn findExportedMember(at: ScopeId, scope: Scope, name: Atom): SymbolId? {
        if (scope.symbol == SYMBOL_NONE || name == ATOM_DEFAULT) return null;
        const exports_table = _.bound.symbols[@as(usize, @intCast(scope.symbol))].exports;
        const found_member = _.bound.find_in_table_fn(_.bound.ctx, exports_table, name);
        if (found_member == null) return null;
        const member = found_member.?;
        const flags = _.bound.symbols[@as(usize, @intCast(member))].flags;
        const visible_flags = if (isEnumScope(scope.kind))
            SYM_ENUM_MEMBER
        else
            (SYM_VALUE | SYM_ALIAS) & SYM_MODULE_MEMBER;
        const is_ns_var = isModuleScope(scope.kind) && (flags & SYM_VARIABLE) != 0;
        const has_value = !hasBit(_.bound.valueless_symbols, @as(usize, @intCast(member)));
        const export_only_ext = (flags & SYM_EXPORT_ONLY) != 0 && _.bound.is_external_module_fn(_.bound.ctx, at);
        const file_cjs = isFileScope(scope.kind) && _.bound.has_commonjs_indicator;
        if ((has_value || is_ns_var) && !export_only_ext && !file_cjs && (flags & visible_flags) != 0) {
            return member;
        }
        return null;
    }

    fn findArgumentsObject(kind: ScopeKind): Binding? {
        return switch (kind) {
            .Fn f => {
                const gc = _.globalCodeOf(kind);
                if (gc != null && gc.?.isScript()) return .Free;
                if (_.bound.has_arguments_fn(_.bound.ctx, f)) return Binding{ Arguments: CodeUnit{ Function: f } };
                if (_.hir.fn_kinds[@as(usize, @intCast(f))] == .StaticBlock) return .Free;
                return null;
            },
            .File => Binding{ Arguments: .File },
            .FieldInitializer => .Free,
            else => null,
        };
    }
}

pub fn isGlobalOfScript(bound: BoundView, local: SymbolId): bool {
    const dr = bound.symbols[@as(usize, @intCast(local))].decls;
    const start: usize = @intCast(dr.start);
    const end = start + @as(usize, @intCast(dr.len));
    let i = start;
    while (i < end) : (i += 1) {
        const dk = bound.declaration_kind_fn(bound.ctx, bound.decls_pool[i]);
        if (dk == .Var || dk == .TopLevelFunction) return true;
    }
    return false;
}

pub fn isAppendedVisible(from_kind: ScopeKind): bool { return !isParamScope(from_kind); }

fn mayHoldName(names: []const u64, name: Atom): bool {
    if (names.len == 0) return false;
    const bit_idx: usize = @as(usize, @intCast(name)) % (names.len * 64);
    const shift: u6 = @intCast(bit_idx % 64);
    return (names[bit_idx / 64] & ((1 as u64) << shift)) != 0;
}

fn hasBit(words: []const u64, index: usize): bool {
    const word = index / 64;
    if (word >= words.len) return false;
    const shift: u6 = @intCast(index % 64);
    return ((words[word] >> shift) & 1) != 0;
}

fn findSymbolPair(pairs: []const SymbolPair, key: u32): SymbolId? {
    let lo: usize = 0;
    let hi = pairs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pairs[mid].key == key) return pairs[mid].symbol;
        if (pairs[mid].key < key) lo = mid + 1 else hi = mid;
    }
    return null;
}

fn isWithScope(k: ScopeKind): bool { return switch (k) { .With => true, else => false }; }
fn isParamScope(k: ScopeKind): bool { return switch (k) { .Param => true, else => false }; }
fn isClassDecoratorsScope(k: ScopeKind): bool { return switch (k) { .ClassDecorators => true, else => false }; }
fn isFileScope(k: ScopeKind): bool { return switch (k) { .File => true, else => false }; }
fn isFnScope(k: ScopeKind): bool { return switch (k) { .Fn => true, else => false }; }
fn isModuleScope(k: ScopeKind): bool { return switch (k) { .Module => true, else => false }; }
fn isEnumScope(k: ScopeKind): bool { return switch (k) { .Enum => true, else => false }; }
fn isClassOrInterfaceScope(k: ScopeKind): bool { return switch (k) { .Class => true, .Interface => true, else => false }; }
