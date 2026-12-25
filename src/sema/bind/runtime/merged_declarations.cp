// Source: bun-v1.5.0 src/sema/bind/runtime/merged_declarations.rs | Eco: standalone
//! Merges accepted and rejected declarations per scope symbol, detects early and module-only
//! redeclaration conflicts, checks hoisted vars and catch parameters, and creates body variables.

pub type Atom = u32; pub type SymbolId = u32; pub type ScopeId = u32; pub type TableId = u32;
pub type StmtId = u32; pub type FnId = u32; pub type ClassId = u32; pub type EnumId = u32;
pub type ModuleId = u32; pub type PatId = u32; pub type ImportId = u32; pub type ImportSpecId = u32; pub type ImportEqualsId = u32;

pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const ATOM_ARGUMENTS: Atom = 1;
pub const SYM_ALIAS: u32 = 1 << 0; pub const SYM_BLOCK_SCOPED_VARIABLE: u32 = 1 << 1;
pub const SYM_FUNCTION_SCOPED_VARIABLE: u32 = 1 << 2; pub const SYM_PARAMETER: u32 = 1 << 3;
pub const FN_FLAG_HAS_PARAMETER_EXPRESSIONS: u16 = 1 << 0;

pub struct List<T> {
    ptr: ([*]T!)? = null, len_val: usize = 0, cap_val: usize = 0,

    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(T, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn push(*_, val: T) { _.ensureCap(_.len_val + 1); unsafe { let p = _.ptr.?; p[_.len_val] = val; } _.len_val += 1; }
    fn insertAt(*_, index: usize, val: T) {
        _.ensureCap(_.len_val + 1);
        unsafe { let p = _.ptr.?; let i = _.len_val; while (i > index) : (i -= 1) p[i] = p[i - 1]; p[index] = val; }
        _.len_val += 1;
    }
    fn appendSlice(*_, s: []const T) {
        if (s.len == 0) return;
        _.ensureCap(_.len_val + s.len);
        unsafe { let p = _.ptr.?; let i: usize = 0; while (i < s.len) : (i += 1) p[_.len_val + i] = s[i]; }
        _.len_val += s.len;
    }
    fn slice(): []const T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    fn sliceMut(*_): []T { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let empty: [0]T = undefined; return empty[0..0]; }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct BitSet {
    words: List<u64> = List<u64>{},
    fn insert(*_, index: usize) {
        const w = index >> 6;
        while (_.words.len_val <= w) _.words.push(0);
        const shift: u6 = @as(u6, @intCast(index & 63));
        let s = _.words.sliceMut();
        s[w] |= (@as(u64, 1) << shift);
    }
    ~init() { _.words.~init(); }
}

pub enum Conflict: u8 { No, Always, OnlyInModule }
pub enum BindingKind: u8 { NoBinding = 0, Var = 1, Let = 2, Const = 3, Parameter = 4, Function = 5, FunctionName = 6, Class = 7, Import = 8, SimpleCatchParameter = 9, TypeScriptContainer = 10 }

pub enum DeclarationKind: u8 {
    Var, Parameter, TopLevelFunction, BlockFunction, Lexical, Import,
    SimpleCatchParameter, Enum, Namespace, ImportEquals, ImplicitBlockFunction, BlockScopedRequire, NoBinding,
    fn bindsInTableScope(): bool {
        return switch (_) { .NoBinding, .ImplicitBlockFunction, .BlockScopedRequire => false, else => true };
    }
}

pub union(enum) ScopeKind { File: void, Fn: FnId, Module: ModuleId, Block: void }

pub union(enum) Decl {
    Var: PatId, Param: PatId, Require: PatId, Fn: FnId, Class: ClassId, Enum: EnumId, Module: ModuleId,
    ImportEquals: ImportEqualsId, ImportDefault: ImportId, ImportNamespace: ImportId, ImportSpec: ImportSpecId, Other: u32,
    fn eql(other: Decl): bool {
        return switch (_) {
            .Var a => switch (other) { .Var b => a == b, else => false },
            .Param a => switch (other) { .Param b => a == b, else => false },
            .Require a => switch (other) { .Require b => a == b, else => false },
            .Fn a => switch (other) { .Fn b => a == b, else => false },
            .Class a => switch (other) { .Class b => a == b, else => false },
            .Enum a => switch (other) { .Enum b => a == b, else => false },
            .Module a => switch (other) { .Module b => a == b, else => false },
            .ImportEquals a => switch (other) { .ImportEquals b => a == b, else => false },
            .ImportDefault a => switch (other) { .ImportDefault b => a == b, else => false },
            .ImportNamespace a => switch (other) { .ImportNamespace b => a == b, else => false },
            .ImportSpec a => switch (other) { .ImportSpec b => a == b, else => false },
            .Other a => switch (other) { .Other b => a == b, else => false },
        };
    }
}

pub struct Declaration {
    decl: Decl, kind: DeclarationKind,
    fn isImport(): bool { return _.kind == .Import; }
}

pub struct EarlyRedeclaration { earlier: Decl, later: Decl } pub struct ParameterVarCopy { function: FnId, parameter: SymbolId, variable: SymbolId }
pub struct DeclSymbolPair { decl: Decl, symbol: SymbolId } pub struct SymbolPair { first: SymbolId, second: SymbolId }
pub struct PatScope { pat: PatId, scope: ScopeId } pub struct DeclPat { decl: Decl, pat: PatId }
pub struct TableEntry { name: Atom, symbol: SymbolId } pub struct RedeclRecord { decl: Decl, symbol: SymbolId }
pub struct AppendedEntry { scope: ScopeId, name: Atom, symbol: SymbolId, declaration: Declaration }
pub struct BodyVarEntry { parameter: SymbolId, variable: SymbolId }
pub struct ScopeInfo { kind: ScopeKind, parent: ScopeId = ID_NONE, locals: TableId = ID_NONE, symbol: SymbolId = ID_NONE }
pub struct FnNode { start: u32 = 0, is_strict: bool = false, has_block_body: bool = true, needs_unique_params: bool = false, scope: ScopeId = ID_NONE }
pub struct ClassNode { start: u32 = 0 } pub struct ModuleNode { stmt: StmtId = ID_NONE } pub struct PatNode { is_ident: bool = true, name: Atom = 0 }
pub struct StmtNode { start: u32 = 0, is_try: bool = false, try_param: PatId = ID_NONE, try_handler: StmtId = ID_NONE }

pub struct SymbolRecord {
    name: Atom = 0, flags: u32 = 0, parent: SymbolId = ID_NONE, export_symbol: SymbolId = ID_NONE,
    decls: List<Decl> = List<Decl>{},
    ~init() { _.decls.~init(); }
}

pub struct NameDeclarations {
    scope: ScopeId, name: Atom, binding: SymbolId? = null,
    first_by_kind: List<Declaration> = List<Declaration>{},
    taker: Declaration? = null,

    ~init() { _.first_by_kind.~init(); }
    fn add(*_, binding: SymbolId, declaration: Declaration) {
        if (_.binding == null) _.binding = binding;
        _.noteKind(declaration);
    }
    fn noteKind(*_, declaration: Declaration) {
        for (first of _.first_by_kind.slice()) if (first.kind == declaration.kind) return;
        _.first_by_kind.push(declaration);
    }
}

pub fn isVarScope(kind: ScopeKind): bool {
    return switch (kind) { .File, .Fn, .Module => true, .Block => false };
}

pub struct HirView {
    is_js_file: bool = false, known_eval_limit: u32 = 0xFFFF_FFFF,
    fns: []const FnNode = [], classes: []const ClassNode = [], modules: []const ModuleNode = [],
    pats: []const PatNode = [], stmts: []const StmtNode = [],
    fn isInKnownEvaluation(pos: u32): bool { return pos <= _.known_eval_limit; }
}

pub struct Declarations {
    hir: HirView = HirView{},
    scopes: []const ScopeInfo = [], tables: []const []const TableEntry = [],
    redeclarations_in: []const RedeclRecord = [], hoisted_vars: []const PatScope = [],
    stmt_scopes: []const ScopeId = [], created_scopes: []const ScopeId = [],
    pat_scopes: []const ScopeId = [], sloppy_scopes: []const bool = [],
    function_flags: []const u16 = [], fn_has_arguments: []const bool = [],

    symbols: List<SymbolRecord> = List<SymbolRecord>{}, binding_kinds: List<BindingKind> = List<BindingKind>{},
    declared_symbols: List<DeclSymbolPair> = List<DeclSymbolPair>{}, exported_values: List<SymbolPair> = List<SymbolPair>{},
    names_taken_from_imports: List<SymbolPair> = List<SymbolPair>{}, early_error_redeclarations: List<u32> = List<u32>{},
    redeclarations: List<EarlyRedeclaration> = List<EarlyRedeclaration>{}, module_only_redeclarations: List<EarlyRedeclaration> = List<EarlyRedeclaration>{},
    parameter_var_copies: List<ParameterVarCopy> = List<ParameterVarCopy>{}, parameters_with_function_of_body: BitSet = BitSet{},
    hidden_symbols: BitSet = BitSet{}, appended_bindings: List<AppendedEntry> = List<AppendedEntry>{},
    hoisted_requires: List<PatScope> = List<PatScope>{}, body_variables: List<SymbolPair> = List<SymbolPair>{},
    body_variable_symbols: List<BodyVarEntry> = List<BodyVarEntry>{}, parameters_with_body_function: List<SymbolId> = List<SymbolId>{},
    import_default_symbols: List<SymbolId> = List<SymbolId>{}, import_namespace_symbols: List<SymbolId> = List<SymbolId>{},
    import_spec_symbols: List<SymbolId> = List<SymbolId>{},

    ~init() {
        for (*sym of _.symbols.sliceMut()) sym.~init();
        _.symbols.~init(); _.binding_kinds.~init(); _.declared_symbols.~init();
        _.exported_values.~init(); _.names_taken_from_imports.~init(); _.early_error_redeclarations.~init();
        _.redeclarations.~init(); _.module_only_redeclarations.~init(); _.parameter_var_copies.~init();
        _.parameters_with_function_of_body.~init(); _.hidden_symbols.~init(); _.appended_bindings.~init();
        _.hoisted_requires.~init(); _.body_variables.~init(); _.body_variable_symbols.~init();
        _.parameters_with_body_function.~init(); _.import_default_symbols.~init();
        _.import_namespace_symbols.~init(); _.import_spec_symbols.~init();
    }

    fn exportedValue(sym: SymbolId): SymbolId {
        const s = _.symbols.slice();
        const idx = @as(usize, sym);
        return if (idx < s.len && s[idx].export_symbol != ID_NONE) s[idx].export_symbol else sym;
    }

    fn declKind(decl: Decl): DeclarationKind {
        return switch (decl) {
            .Var, .Require => .Var, .Param => .Parameter, .Fn => .TopLevelFunction, .Class => .Lexical,
            .Enum => .Enum, .Module => .Namespace, .ImportEquals => .ImportEquals,
            .ImportDefault, .ImportNamespace, .ImportSpec => .Import, .Other => .NoBinding,
        };
    }

    fn declBindingKind(decl: Decl): BindingKind {
        return switch (decl) {
            .Class => .Class, .Enum, .Module => .TypeScriptContainer, .Fn => .Function,
            .Param => .Parameter, .ImportDefault, .ImportNamespace, .ImportSpec => .Import, else => .Var,
        };
    }

    fn declOwnSymbol(decl: Decl): SymbolId {
        for (pair of _.declared_symbols.slice()) if (pair.decl.eql(decl)) return pair.symbol;
        return ID_NONE;
    }

    fn findAppended(scope: ScopeId, name: Atom): AppendedEntry? {
        for (e of _.appended_bindings.slice()) if (e.scope == scope && e.name == name) return e;
        return null;
    }

    fn setAppended(*_, scope: ScopeId, name: Atom, sym: SymbolId, decl: Declaration) {
        for (*e of _.appended_bindings.sliceMut()) {
            if (e.scope == scope && e.name == name) { e.symbol = sym; e.declaration = decl; return; }
        }
        _.appended_bindings.push(AppendedEntry{ scope: scope, name: name, symbol: sym, declaration: decl });
    }

    fn visibleBinding(scope: ScopeId, name: Atom): AppendedEntry? {
        if (app := _.findAppended(scope, name)) return app;
        if (@as(usize, scope) >= _.scopes.len) return null;
        const table_id = _.scopes[@as(usize, scope)].locals;
        if (table_id == ID_NONE || @as(usize, table_id) >= _.tables.len) return null;
        for (entry of _.tables[@as(usize, table_id)]) {
            if (entry.name == name) {
                if (first := _.firstTableScopeBinding(entry.symbol)) {
                    return AppendedEntry{ scope: scope, name: name, symbol: entry.symbol, declaration: first };
                }
            }
        }
        return null;
    }

    fn firstTableScopeBinding(sym: SymbolId): Declaration? {
        const s = _.symbols.slice();
        if (@as(usize, sym) >= s.len) return null;
        for (d of s[@as(usize, sym)].decls.slice()) {
            const k = _.declKind(d);
            if (k.bindsInTableScope()) return Declaration{ decl: d, kind: k };
        }
        return null;
    }

    fn appendSymbol(*_, name: Atom, flags: u32, kind: BindingKind, decl: Decl): SymbolId {
        const sym_id = @as(SymbolId, @intCast(_.symbols.len_val));
        let rec = SymbolRecord{ name: name, flags: flags };
        rec.decls.push(decl);
        _.symbols.push(move rec);
        _.binding_kinds.push(kind);
        return sym_id;
    }

    fn appendBinding(*_, scope: ScopeId, name: Atom, flags: u32, kind: BindingKind, declaration: Declaration): SymbolId {
        const sym = _.appendSymbol(name, flags, kind, declaration.decl);
        _.setAppended(scope, name, sym, declaration);
        return sym;
    }

    fn mergeDeclarations(*_) {
        let rejected = List<usize>{};
        let r_idx: usize = 0;
        while (r_idx < _.redeclarations_in.len) : (r_idx += 1) rejected.push(r_idx);
        let rej = rejected.sliceMut();
        let i: usize = 1;
        while (i < rej.len) : (i += 1) {
            const key = rej[i];
            const key_sym = _.redeclarations_in[key].symbol;
            let j = i;
            while (j > 0 && _.redeclarations_in[rej[j - 1]].symbol > key_sym) : (j -= 1) rej[j] = rej[j - 1];
            rej[j] = key;
        }
        let s_idx: usize = 0;
        while (s_idx < _.scopes.len) : (s_idx += 1) {
            const table_id = _.scopes[s_idx].locals;
            if (table_id == ID_NONE || @as(usize, table_id) >= _.tables.len) continue;
            for (entry of _.tables[@as(usize, table_id)]) {
                const sym = entry.symbol;
                const start = _.partitionRejected(rej, sym, false);
                const end = _.partitionRejected(rej, sym, true);
                const sym_idx = @as(usize, sym);
                if (sym_idx >= _.symbols.len_val) continue;
                const decls = _.symbols.slice()[sym_idx].decls.slice();
                const is_single_req = decls.len == 1 && switch (decls[0]) { .Require => true, else => false };
                if (start != end || decls.len > 1 || is_single_req) {
                    _.mergeSymbolDeclarations(@as(ScopeId, @intCast(s_idx)), sym, rej[start..end]);
                }
            }
        }
    }

    fn partitionRejected(rejected: []const usize, target: SymbolId, inclusive: bool): usize {
        let lo: usize = 0;
        let hi: usize = rejected.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const cur = _.redeclarations_in[rejected[mid]].symbol;
            if (if (inclusive) cur <= target else cur < target) lo = mid + 1 else hi = mid;
        }
        return lo;
    }

    fn mergeSymbolDeclarations(*_, scope: ScopeId, symbol: SymbolId, rejected: []const usize) {
        const sym_idx = @as(usize, symbol);
        const name = _.symbols.slice()[sym_idx].name;
        let accepted = List<Decl>{};
        accepted.appendSlice(_.symbols.slice()[sym_idx].decls.slice());

        let names = NameDeclarations{ scope: scope, name: name };
        if (app := _.findAppended(scope, name)) names.add(app.symbol, app.declaration);
        let has_inner = false;
        for (decl of accepted.slice()) {
            const declaration = Declaration{ decl: decl, kind: _.declKind(decl) };
            if (declaration.kind.bindsInTableScope()) {
                _.recordHoistedRequire(declaration);
                * = _.recordFirstConflict(names, declaration);
                names.add(symbol, declaration);
            } else {
                _.declareBlockScopedRequire(name, declaration);
                if (declaration.kind != .NoBinding) has_inner = true;
            }
        }
        let matches_symbol = false;
        if (b := names.binding) matches_symbol = (b == symbol);
        if (has_inner && !matches_symbol) _.hidden_symbols.insert(sym_idx);
        for (r_idx of rejected) _.mergeRejected(*names, r_idx);
        if (taker := names.taker) _.giveNameOfImports(scope, symbol, taker);
        _.mergeExportsUnderTwoNames(scope, symbol);
    }

    fn mergeExportsUnderTwoNames(*_, scope: ScopeId, local: SymbolId) {
        const variable = _.exportedValue(local);
        const is_file = switch (_.scopes[@as(usize, scope)].kind) { .File => true, else => false };
        if (variable == local || !is_file) return;
        let values = List<DeclSymbolPair>{};
        let has_var = false;
        for (decl of _.symbols.slice()[@as(usize, local)].decls.slice()) {
            const own = _.declOwnSymbol(decl);
            if (_.declKind(decl).bindsInTableScope() && own != ID_NONE) {
                if (own == variable) has_var = true;
                values.push(DeclSymbolPair{ decl: decl, symbol: own });
            }
        }
        if (!has_var) return;
        for (v of values.slice()) {
            const key: Decl = switch (v.decl) { .Var pat => Decl{ .Var = pat }, .Require pat => Decl{ .Var = pat }, else => v.decl };
            if (v.symbol != variable && v.symbol != local) _.declared_symbols.push(DeclSymbolPair{ decl: key, symbol: variable });
        }
    }

    fn takesNameOfImports(names: NameDeclarations, later: Declaration): bool {
        if (_.hir.is_js_file) return false;
        if (later.kind != .Import && later.kind != .ImportEquals) return false;
        const firsts = names.first_by_kind.slice();
        for (first of firsts) if (first.kind != .Import) return false;
        let holder: Declaration? = null;
        if (t := names.taker) {
            holder = t;
        } else if (firsts.len > 0) {
            holder = firsts[0];
        }
        if (h := holder) {
            switch (h.decl) {
                .ImportDefault d_id => switch (later.decl) { .ImportNamespace ns_id => { if (d_id == ns_id) return false; }, else => {} },
                else => {},
            }
        }
        return true;
    }

    fn giveNameOfImports(*_, scope: ScopeId, holder: SymbolId, taker: Declaration) {
        const h_idx = @as(usize, holder);
        const name = _.symbols.slice()[h_idx].name;
        let idx: usize = 0;
        const d_len = _.symbols.slice()[h_idx].decls.len_val;
        while (idx < d_len) : (idx += 1) _.setImportSymbol(_.symbols.slice()[h_idx].decls.slice()[idx], ID_NONE);
        _.hidden_symbols.insert(h_idx);
        const own = _.declOwnSymbol(taker.decl);
        let binding: SymbolId = ID_NONE;
        if (own != ID_NONE) {
            _.setAppended(scope, name, own, taker);
            binding = own;
        } else {
            binding = _.appendImport(scope, name, taker);
        }
        _.names_taken_from_imports.push(SymbolPair{ first: holder, second: binding });
    }

    fn mergeRejected(*_, names: *NameDeclarations, index: usize) {
        const decl = _.redeclarations_in[index].decl;
        const declaration = Declaration{ decl: decl, kind: _.declKind(decl) };
        if (!declaration.kind.bindsInTableScope()) { _.declareBlockScopedRequire(names.name, declaration); return; }
        _.recordHoistedRequire(declaration);
        if (_.recordFirstConflict(names, declaration) == .Always) {
            _.early_error_redeclarations.push(@as(u32, @intCast(index)));
            return;
        }
        if (_.takesNameOfImports(names, declaration)) {
            names.taker = declaration;
            names.noteKind(declaration);
            return;
        }
        let binding: SymbolId = ID_NONE;
        if (b := names.binding) {
            binding = b;
        } else {
            const own = _.declOwnSymbol(decl);
            if (own != ID_NONE) {
                _.setAppended(names.scope, names.name, own, declaration);
                names.add(own, declaration);
            } else if (declaration.kind == .Import) {
                const imp_sym = _.appendImport(names.scope, names.name, declaration);
                names.add(imp_sym, declaration);
            }
            return;
        }
        names.add(binding, declaration);
        switch (declaration.kind) {
            .Var, .Parameter, .TopLevelFunction => _.recordSameBinding(names.scope, binding, declaration),
            .Enum, .Namespace, .Lexical => {
                let any_imp = false;
                for (f of names.first_by_kind.slice()) if (f.isImport()) { any_imp = true; break; }
                if (!any_imp) _.recordSameContainer(names.scope, binding, decl);
            },
            else => {},
        }
    }

    fn recordSameContainer(*_, scope: ScopeId, binding: SymbolId, decl: Decl) {
        const is_container = switch (decl) { .Class, .Enum, .Module => true, else => false };
        if (!is_container) return;
        const sc = _.scopes[@as(usize, scope)];
        const is_blk = switch (sc.kind) { .Block => true, else => false };
        const target = if (is_blk) binding else _.exportedValue(binding);
        const kind = _.declBindingKind(decl);
        const own = _.declOwnSymbol(decl);
        const container = sc.symbol;
        const is_mod = switch (sc.kind) { .Module => true, else => false };
        const syms = _.symbols.slice();
        const is_exported_member = target != own && is_mod && own != ID_NONE
            && @as(usize, own) < syms.len && @as(usize, target) < syms.len
            && syms[@as(usize, own)].parent == container && syms[@as(usize, target)].parent != container
            && _.exportedValue(target) == target;
        let bk = _.binding_kinds.sliceMut();
        if (@as(usize, target) < bk.len && @intFromEnum(kind) > @intFromEnum(bk[@as(usize, target)])) bk[@as(usize, target)] = kind;
        _.declared_symbols.push(DeclSymbolPair{ decl: decl, symbol: target });
        if (is_exported_member) {
            if (@as(usize, own) < bk.len && @intFromEnum(kind) > @intFromEnum(bk[@as(usize, own)])) bk[@as(usize, own)] = kind;
            let pos: usize = 0;
            const ev = _.exported_values.slice();
            while (pos < ev.len && ev[pos].first < target) : (pos += 1) {}
            _.exported_values.insertAt(pos, SymbolPair{ first: target, second: own });
        }
    }

    fn appendImport(*_, scope: ScopeId, name: Atom, declaration: Declaration): SymbolId {
        const sym = _.appendBinding(scope, name, SYM_ALIAS, .Import, declaration);
        _.setImportSymbol(declaration.decl, sym);
        return sym;
    }

    fn setImportSymbol(*_, imp: Decl, sym: SymbolId) {
        switch (imp) {
            .ImportDefault id => { let s = _.import_default_symbols.sliceMut(); if (@as(usize, id) < s.len) s[@as(usize, id)] = sym; },
            .ImportNamespace id => { let s = _.import_namespace_symbols.sliceMut(); if (@as(usize, id) < s.len) s[@as(usize, id)] = sym; },
            .ImportSpec id => { let s = _.import_spec_symbols.sliceMut(); if (@as(usize, id) < s.len) s[@as(usize, id)] = sym; },
            else => {},
        }
    }

    fn recordFirstConflict(*_, names: NameDeclarations, later: Declaration): Conflict {
        for (earlier of names.first_by_kind.slice()) {
            const c = _.conflict(names.scope, earlier, later);
            const pair = EarlyRedeclaration{ earlier: earlier.decl, later: later.decl };
            switch (c) {
                .No => continue,
                .Always => _.redeclarations.push(pair),
                .OnlyInModule => _.module_only_redeclarations.push(pair),
            }
            return c;
        }
        return .No;
    }

    fn declareBlockScopedRequire(*_, name: Atom, declaration: Declaration) {
        if (declaration.kind != .BlockScopedRequire) return;
        const pat = switch (declaration.decl) { .Require p => p, else => return };
        if (@as(usize, pat) >= _.pat_scopes.len) return;
        const scope = _.pat_scopes[@as(usize, pat)];
        if (earlier := _.visibleBinding(scope, name)) {
            _.redeclarations.push(EarlyRedeclaration{ earlier: earlier.declaration.decl, later: declaration.decl });
            return;
        }
        const lex = Declaration{ decl: declaration.decl, kind: .Lexical };
        const sym = _.appendBinding(scope, name, SYM_BLOCK_SCOPED_VARIABLE, .Let, lex);
        _.declared_symbols.push(DeclSymbolPair{ decl: Decl{ .Var = pat }, symbol: sym });
    }

    fn recordHoistedRequire(*_, declaration: Declaration) {
        const pat = switch (declaration.decl) { .Require p => p, else => return };
        if (@as(usize, pat) >= _.pat_scopes.len) return;
        const scope = _.pat_scopes[@as(usize, pat)];
        if (declaration.kind == .Var && @as(usize, scope) < _.scopes.len && !isVarScope(_.scopes[@as(usize, scope)].kind)) {
            _.hoisted_requires.push(PatScope{ pat: pat, scope: scope });
        }
    }

    fn recordSameBinding(*_, scope: ScopeId, binding: SymbolId, later: Declaration) {
        const b_idx = @as(usize, binding);
        const is_body = later.kind != .Parameter && (_.symbols.slice()[b_idx].flags & SYM_PARAMETER) != 0;
        let target: SymbolId = ID_NONE;
        if (is_body && _.hasBodyVariables(scope)) {
            switch (later.decl) { .Fn => _.parameters_with_body_function.push(binding), else => {} }
            target = _.bodyVariable(scope, binding, later.decl);
        } else {
            if (is_body) _.parameters_with_function_of_body.insert(b_idx);
            target = _.exportedValue(binding);
        }
        switch (later.decl) {
            .Var pat => _.declared_symbols.push(DeclSymbolPair{ decl: Decl{ .Var = pat }, symbol: target }),
            .Param pat => _.declared_symbols.push(DeclSymbolPair{ decl: Decl{ .Var = pat }, symbol: target }),
            .Require pat => _.declared_symbols.push(DeclSymbolPair{ decl: Decl{ .Var = pat }, symbol: target }),
            .Fn => _.declared_symbols.push(DeclSymbolPair{ decl: later.decl, symbol: target }),
            else => {},
        }
    }

    fn hasBodyVariables(scope: ScopeId): bool {
        if (@as(usize, scope) >= _.scopes.len) return false;
        return switch (_.scopes[@as(usize, scope)].kind) {
            .Fn f => @as(usize, f) < _.function_flags.len && @as(usize, f) < _.hir.fns.len
                && (_.function_flags[@as(usize, f)] & FN_FLAG_HAS_PARAMETER_EXPRESSIONS) != 0
                && _.hir.fns[@as(usize, f)].has_block_body,
            else => false,
        };
    }

    fn varDeclarations(symbol: SymbolId): List<DeclPat> {
        let out = List<DeclPat>{};
        for (d of _.symbols.slice()[@as(usize, symbol)].decls.slice()) {
            if (_.declKind(d) != .Var) continue;
            switch (d) {
                .Var pat => out.push(DeclPat{ decl: d, pat: pat }),
                .Param pat => out.push(DeclPat{ decl: d, pat: pat }),
                .Require pat => out.push(DeclPat{ decl: d, pat: pat }),
                else => {},
            }
        }
        return out;
    }

    fn bodyVariable(*_, scope: ScopeId, parameter: SymbolId, decl: Decl): SymbolId {
        for (e of _.body_variable_symbols.slice()) if (e.parameter == parameter) return e.variable;
        const name = _.symbols.slice()[@as(usize, parameter)].name;
        const vars = _.varDeclarations(parameter);
        const chosen = if (vars.len_val > 0) vars.slice()[0].decl else decl;
        const variable = _.appendSymbol(name, SYM_FUNCTION_SCOPED_VARIABLE, .Var, chosen);
        * = scope;
        _.body_variable_symbols.push(BodyVarEntry{ parameter: parameter, variable: variable });
        return variable;
    }

    fn conflict(scope: ScopeId, earlier: Declaration, later: Declaration): Conflict {
        const ek = earlier.kind;
        const lk = later.kind;
        if (ek == .NoBinding || ek == .ImplicitBlockFunction || ek == .BlockScopedRequire) return .No;
        if (lk == .NoBinding || lk == .ImplicitBlockFunction || lk == .BlockScopedRequire) return .No;
        if (!_.hir.is_js_file && (ek == .Import || lk == .Import)) return .No;
        if ((ek == .Enum || ek == .Namespace) && (lk == .Enum || lk == .Namespace)) return .No;
        if (lk == .Namespace && _.isWrittenAboveNamespace(earlier.decl, later.decl)) return .No;
        if (ek == .Namespace && _.isWrittenAboveNamespace(later.decl, earlier.decl)) return .No;
        if (ek == .Enum || ek == .Namespace || ek == .ImportEquals) return .Always;
        if (lk == .Enum || lk == .Namespace || lk == .ImportEquals) return .Always;
        if (ek == .Parameter && lk == .Parameter) return _.parameterConflict(scope);
        const is_file = switch (_.scopes[@as(usize, scope)].kind) { .File => true, else => false };
        if (is_file && ((ek == .TopLevelFunction && lk == .Var) || (ek == .Var && lk == .TopLevelFunction))) return .OnlyInModule;
        const e_var = ek == .Var || ek == .Parameter || ek == .TopLevelFunction;
        const l_var = lk == .Var || lk == .Parameter || lk == .TopLevelFunction;
        if (e_var && l_var) return .No;
        if (ek == .BlockFunction && lk == .BlockFunction) {
            return switch (later.decl) {
                .Fn f => if (@as(usize, f) < _.hir.fns.len && _.hir.isInKnownEvaluation(_.hir.fns[@as(usize, f)].start) && _.hir.fns[@as(usize, f)].is_strict) .Always else .No,
                else => .No,
            };
        }
        return .Always;
    }

    fn isWrittenAboveNamespace(decl: Decl, ns: Decl): bool {
        const start: u32 = switch (decl) {
            .Class c => if (@as(usize, c) < _.hir.classes.len) _.hir.classes[@as(usize, c)].start else return false,
            .Fn f => if (@as(usize, f) < _.hir.fns.len) _.hir.fns[@as(usize, f)].start else return false,
            else => return false,
        };
        return switch (ns) {
            .Module m => {
                if (@as(usize, m) >= _.hir.modules.len) return false;
                const s = _.hir.modules[@as(usize, m)].stmt;
                return s != ID_NONE && @as(usize, s) < _.hir.stmts.len && start < _.hir.stmts[@as(usize, s)].start;
            },
            else => false,
        };
    }

    fn parameterConflict(scope: ScopeId): Conflict {
        const f = switch (_.scopes[@as(usize, scope)].kind) { .Fn id => id, else => return .No };
        const sloppy = @as(usize, scope) < _.sloppy_scopes.len && _.sloppy_scopes[@as(usize, scope)];
        const unique = @as(usize, f) < _.hir.fns.len && _.hir.fns[@as(usize, f)].needs_unique_params;
        return if (unique || !sloppy) .Always else .No;
    }

    fn checkHoistedVars(*_) {
        for (hv of _.hoisted_vars) _.checkHoistedVar(Decl{ .Var = hv.pat }, hv.pat, hv.scope);
        let i: usize = 0;
        while (i < _.hoisted_requires.len_val) : (i += 1) {
            const hr = _.hoisted_requires.slice()[i];
            _.checkHoistedVar(Decl{ .Require = hr.pat }, hr.pat, hr.scope);
        }
    }

    fn checkHoistedVar(*_, later: Decl, pat: PatId, start: ScopeId) {
        if (@as(usize, pat) >= _.hir.pats.len || !_.hir.pats[@as(usize, pat)].is_ident) return;
        const name = _.hir.pats[@as(usize, pat)].name;
        let scope = start;
        while (scope != ID_NONE && @as(usize, scope) < _.scopes.len && !isVarScope(_.scopes[@as(usize, scope)].kind)) {
            if (earlier := _.visibleBinding(scope, name)) {
                if (earlier.declaration.kind != .SimpleCatchParameter) {
                    _.redeclarations.push(EarlyRedeclaration{ earlier: earlier.declaration.decl, later: later });
                    return;
                }
            }
            scope = _.scopes[@as(usize, scope)].parent;
        }
    }

    fn checkCatchParameters(*_) {
        for (stmt of _.hir.stmts) {
            if (!stmt.is_try || stmt.try_param == ID_NONE || stmt.try_handler == ID_NONE) continue;
            const h_idx = @as(usize, stmt.try_handler);
            if (h_idx >= _.stmt_scopes.len || h_idx >= _.created_scopes.len) continue;
            const catch_scope = _.stmt_scopes[h_idx];
            const handler_scope = _.created_scopes[h_idx];
            if (catch_scope == ID_NONE || handler_scope == ID_NONE) continue;
            const table_id = _.scopes[@as(usize, catch_scope)].locals;
            if (table_id == ID_NONE || @as(usize, table_id) >= _.tables.len) continue;
            for (entry of _.tables[@as(usize, table_id)]) {
                if (earlier := _.firstTableScopeBinding(entry.symbol)) {
                    if (later := _.visibleBinding(handler_scope, entry.name)) {
                        _.redeclarations.push(EarlyRedeclaration{ earlier: earlier.decl, later: later.declaration.decl });
                    }
                }
            }
        }
    }

    fn createBodyVariables(*_) {
        let f_idx: usize = 0;
        while (f_idx < _.hir.fns.len) : (f_idx += 1) {
            const scope = _.hir.fns[f_idx].scope;
            if (scope == ID_NONE || !_.hasBodyVariables(scope)) continue;
            const fn_id = @as(FnId, @intCast(f_idx));
            const table_id = _.scopes[@as(usize, scope)].locals;
            if (table_id != ID_NONE && @as(usize, table_id) < _.tables.len) {
                for (entry of _.tables[@as(usize, table_id)]) {
                    const sym = entry.symbol;
                    if (@as(usize, sym) >= _.symbols.len_val) continue;
                    if ((_.symbols.slice()[@as(usize, sym)].flags & SYM_PARAMETER) != 0) {
                        _.createBodyVariable(fn_id, scope, sym);
                    } else if (_.beginsAsArgumentsObject(fn_id, sym)) {
                        _.parameter_var_copies.push(ParameterVarCopy{ function: fn_id, parameter: ID_NONE, variable: sym });
                    }
                }
            }
            if (app := _.findAppended(scope, ATOM_ARGUMENTS)) {
                if (_.beginsAsArgumentsObject(fn_id, app.symbol)) {
                    _.parameter_var_copies.push(ParameterVarCopy{ function: fn_id, parameter: ID_NONE, variable: app.symbol });
                }
            }
        }
    }

    fn beginsAsArgumentsObject(function: FnId, symbol: SymbolId): bool {
        const rec = _.symbols.slice()[@as(usize, symbol)];
        if (rec.name != ATOM_ARGUMENTS) return false;
        if (@as(usize, function) >= _.fn_has_arguments.len || !_.fn_has_arguments[@as(usize, function)]) return false;
        const vars = _.varDeclarations(symbol);
        return vars.len_val == rec.decls.len_val;
    }

    fn createBodyVariable(*_, function: FnId, scope: ScopeId, parameter: SymbolId) {
        const vars = _.varDeclarations(parameter);
        let has_fn = false;
        for (p of _.parameters_with_body_function.slice()) if (p == parameter) { has_fn = true; break; }
        let variable: SymbolId = ID_NONE;
        if (vars.len_val > 0) {
            variable = _.bodyVariable(scope, parameter, vars.slice()[0].decl);
        } else {
            if (!has_fn) return;
            for (e of _.body_variable_symbols.slice()) if (e.parameter == parameter) { variable = e.variable; break; }
            if (variable == ID_NONE) return;
        }
        let syms = _.symbols.sliceMut();
        for (v of vars.slice()) {
            let exists = false;
            for (d of syms[@as(usize, variable)].decls.slice()) if (d.eql(v.decl)) { exists = true; break; }
            if (!exists) syms[@as(usize, variable)].decls.push(v.decl);
            _.declared_symbols.push(DeclSymbolPair{ decl: Decl{ .Var = v.pat }, symbol: variable });
        }
        _.body_variables.push(SymbolPair{ first: parameter, second: variable });
        if (!has_fn) _.parameter_var_copies.push(ParameterVarCopy{ function: function, parameter: parameter, variable: variable });
    }
}
