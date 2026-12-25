// Source: bun-v1.5.0 src/sema/bind/runtime/declarations.rs | Eco: standalone
//! Computes runtime scope tables, symbol tables, statement tables, import symbols, and bindings.

pub type Atom = u32;
pub type SymbolId = u32;
pub type ScopeId = u32;
pub type TableId = u32;
pub type StmtId = u32;
pub type FnId = u32;
pub type ClassId = u32;
pub type EnumId = u32;
pub type ModuleId = u32;
pub type MemberId = u32;
pub type PatId = u32;
pub type ImportId = u32;
pub type ImportSpecId = u32;
pub type ImportEqualsId = u32;

pub const ATOM_NONE: Atom = 0;
pub const ATOM_DEFAULT: Atom = 1;
pub const ATOM_EXPORT_EQUALS: Atom = 2;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const SCOPE_NONE: ScopeId = 0xFFFF_FFFF;
pub const TABLE_NONE: TableId = 0xFFFF_FFFF;
pub const PARAM_NONE: u32 = 0xFFFF_FFFF;

pub const SYM_VALUE: u32 = 1 << 0;
pub const SYM_EXPORT_VALUE: u32 = 1 << 1;
pub const SYM_ALIAS: u32 = 1 << 2;
pub const SYM_MODULE_EXPORTS: u32 = 1 << 3;
pub const FLAG_EXPORT: u32 = 1 << 0;
pub const FN_FLAG_HAS_PARAM_EXPRS: u8 = 1 << 0;
pub const FN_FLAG_HAS_REST_OR_DEFAULT: u8 = 1 << 1;

pub enum BindingKind: u8 { NoBinding = 0, Var = 1, Let = 2, Const = 3, Parameter = 4, Function = 5, FunctionName = 6, Class = 7, Import = 8, SimpleCatchParameter = 9, TypeScriptContainer = 10 }

pub enum DeclarationKind: u8 {
    Var, Parameter, TopLevelFunction, BlockFunction, Lexical, Import,
    SimpleCatchParameter, Enum, Namespace, ImportEquals, ImplicitBlockFunction, BlockScopedRequire, NoBinding,

    fn bindsInTableScope(): bool {
        return switch (_) { .NoBinding, .ImplicitBlockFunction => false, else => true };
    }
}

pub union(enum) CodeUnit { File: void, Function: FnId, FieldInitializer: MemberId }
pub union(enum) ScopeKind { File: void, Fn: FnId, Module: ModuleId, Enum: EnumId, Class: ClassId, ClassDecorators: ClassId, FieldInitializer: MemberId, ImplicitBlock: FnId, Block: void }

pub union(enum) Decl {
    Var: PatId, Fn: FnId, Class: ClassId, Enum: EnumId, Module: ModuleId,
    ImportEquals: ImportEqualsId, ImportDefault: ImportId, ImportNamespace: ImportId,
    ImportSpec: ImportSpecId, ExportExpr: StmtId, Other: u32,

    fn eql(other: Decl): bool {
        return switch (_) {
            .ImportDefault a => switch (other) { .ImportDefault b => a == b, else => false },
            .ImportNamespace a => switch (other) { .ImportNamespace b => a == b, else => false },
            .ImportSpec a => switch (other) { .ImportSpec b => a == b, else => false },
            .ImportEquals a => switch (other) { .ImportEquals b => a == b, else => false },
            .ExportExpr a => switch (other) { .ExportExpr b => a == b, else => false },
            .Fn a => switch (other) { .Fn b => a == b, else => false },
            .Var a => switch (other) { .Var b => a == b, else => false },
            else => false,
        };
    }
}

pub struct Declaration { decl: Decl, kind: DeclarationKind }
pub struct EarlyRedeclaration { earlier: Decl, later: Decl }
pub struct ScopeBoundary { unit: CodeUnit?, is_strict: bool? }
pub struct AppendedBindingEntry { scope: ScopeId, name: Atom, symbol: SymbolId, decl: Declaration }
pub struct VisibleBinding { symbol: SymbolId, decl: Declaration }
pub struct TableEntry { name: Atom, symbol: SymbolId }
pub struct RedeclRecord { decl: Decl, symbol: SymbolId }
pub union(enum) StatementEntry { OwnScope: ScopeId, ExportExpression: Atom, None: void }
pub struct ScopeInfo { kind: ScopeKind, parent: ScopeId = SCOPE_NONE, locals: TableId = TABLE_NONE, symbol: SymbolId = SYMBOL_NONE }
pub struct GrowingSymbol { name: Atom = ATOM_NONE, flags: u32 = 0, decls: []const Decl = [], value_declaration: u32 = 0, parent: SymbolId = SYMBOL_NONE, exports: TableId = TABLE_NONE, members: TableId = TABLE_NONE, export_symbol: SymbolId = SYMBOL_NONE }
pub struct ImportInfo { default_name: Atom = ATOM_NONE, namespace_name: Atom = ATOM_NONE, named: []const ImportSpecId = [] }
pub struct FnRecord { is_strict: bool = false, has_body: bool = false, has_params: bool = false, this_param_pat: PatId = PARAM_NONE, scope: ScopeId = SCOPE_NONE }
pub union(enum) StmtKind { Fn: FnId, Block: []const StmtId, LoopOrWith: StmtId, TryHandler: StmtId, SwitchFirstBody: StmtId, ExportDefault: void, ExportAssign: void, Other: void }

pub struct BitSet {
    ptr: ([*]u64!)? = null, len_val: usize = 0, cap_val: usize = 0,
    fn slice(): []const u64 {
        if (p := _.ptr) return unsafe { p[0.._.len_val] };
        let empty: [0]u64 = undefined;
        return empty[0..0];
    }
    fn has(index: usize): bool { return hasBit(_.slice(), index); }
    fn ensureCap(*_, need: usize) {
        if (need <= _.cap_val) return;
        const nc = if (_.cap_val == 0) need else if (_.cap_val * 2 > need) _.cap_val * 2 else need;
        unsafe {
            const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
            else std.heap.c_allocator.alloc(u64, nc) catch @panic("OOM");
            _.ptr = mem.ptr; _.cap_val = mem.len;
        }
    }
    fn insert(*_, index: usize) {
        const word = index / 64;
        if (word >= _.len_val) {
            const need = word + 1;
            _.ensureCap(need);
            if (_.ptr != null) { let i = _.len_val; while (i < need) : (i += 1) unsafe { let p = _.ptr.?; p[i] = 0; } }
            _.len_val = need;
        }
        const shift: u6 = @intCast(index % 64);
        unsafe { let p = _.ptr.?; p[word] |= (@as(u64, 1) << shift); }
    }
    fn resizeZero(*_, words: usize) {
        _.ensureCap(words);
        if (_.ptr != null) { let i: usize = 0; while (i < words) : (i += 1) unsafe { let p = _.ptr.?; p[i] = 0; } }
        _.len_val = words;
    }
    ~init() {
        unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); }
        _.ptr = null; _.len_val = 0; _.cap_val = 0;
    }
}

pub fn hasBit(words: []const u64, index: usize): bool {
    const word = index / 64;
    if (word >= words.len) return false;
    const shift: u6 = @intCast(index % 64);
    return ((words[word] >> shift) & 1) != 0;
}

pub struct WordBit { word: usize, bit: u64 }

pub fn bitOfNestedName(words: usize, name: Atom): WordBit {
    const h: usize = @intCast(name);
    const word = (h >> 6) & (words - 1);
    const shift: u6 = @intCast(h & 63);
    return WordBit{ word: word, bit: @as(u64, 1) << shift };
}

fn nextPowerOfTwo(n: usize): usize {
    let p: usize = 1;
    while (p < n) p <<= 1;
    return p;
}

pub struct RuntimeScopes {
    hidden_symbols: BitSet = BitSet{}, strict_scopes: BitSet = BitSet{}, appended_names: BitSet = BitSet{},
    appended_ptr: ([*]AppendedBindingEntry!)? = null, appended_len: usize = 0, appended_cap: usize = 0,

    pub fn isScopeBinding(valueless_symbols: []const u64, flags: u32, symbol: SymbolId): bool {
        const idx: usize = @intCast(symbol);
        return !hasBit(valueless_symbols, idx) && !_.hidden_symbols.has(idx)
            && (flags & SYM_MODULE_EXPORTS) == 0 && (flags & (SYM_VALUE | SYM_EXPORT_VALUE | SYM_ALIAS)) != 0;
    }
    fn findAppended(scope: ScopeId, name: Atom): VisibleBinding? {
        if (p := _.appended_ptr) {
            let i: usize = 0;
            while (i < _.appended_len) : (i += 1) {
                const e = unsafe { p[i] };
                if (e.scope == scope && e.name == name) return VisibleBinding{ symbol: e.symbol, decl: e.decl };
            }
        }
        return null;
    }
    fn insertAppended(*_, entry: AppendedBindingEntry) {
        if (_.appended_ptr != null) {
            let i: usize = 0;
            while (i < _.appended_len) : (i += 1) {
                if (unsafe { _.appended_ptr.?[i].scope == entry.scope && _.appended_ptr.?[i].name == entry.name }) {
                    unsafe { let p = _.appended_ptr.?; p[i] = entry; }
                    return;
                }
            }
        }
        if (_.appended_len == _.appended_cap) {
            const nc: usize = if (_.appended_cap == 0) 8 else _.appended_cap * 2;
            unsafe {
                const mem = if (p := _.appended_ptr) std.heap.c_allocator.realloc(p[0.._.appended_cap], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(AppendedBindingEntry, nc) catch @panic("OOM");
                _.appended_ptr = mem.ptr; _.appended_cap = mem.len;
            }
        }
        unsafe { if (_.appended_ptr != null) { let p = _.appended_ptr.?; p[_.appended_len] = entry; } }
        _.appended_len += 1;
    }
    pub fn listAppendedNames(*_) {
        if (_.appended_len == 0) return;
        const words = nextPowerOfTwo(_.appended_len / 8 + 1);
        _.appended_names.resizeZero(words);
        if (p := _.appended_ptr) {
            let i: usize = 0;
            while (i < _.appended_len) : (i += 1) {
                const wb = bitOfNestedName(words, unsafe { p[i].name });
                unsafe { let np = _.appended_names.ptr.?; np[wb.word] |= wb.bit; }
            }
        }
    }
    ~init() {
        _.hidden_symbols.~init(); _.strict_scopes.~init(); _.appended_names.~init();
        unsafe { if (p := _.appended_ptr) std.heap.c_allocator.free(p[0.._.appended_cap]); }
        _.appended_ptr = null; _.appended_len = 0; _.appended_cap = 0;
    }
}

pub fn isVarScope(kind: ScopeKind): bool {
    return switch (kind) { .File, .Fn, .Module, .Enum => true, else => false };
}

pub type OptSymbolId = SymbolId?;

pub struct DeclHostVTable {
    is_strict_file_fn: *const fn (*!?) bool,
    is_js_file_fn: *const fn (*!?) bool,
    is_strict_namespace_fn: *const fn (*!?, ModuleId) bool,
    runtime_parent_scope_fn: *const fn (*!?, ScopeId) ScopeId,
    container_scope_fn: *const fn (*!?, ScopeId) ScopeId,
    scope_of_stmt_fn: *const fn (*!?, StmtId) ScopeId,
    table_entries_fn: *const fn (*!?, TableId) []const TableEntry,
    find_in_table_fn: *const fn (*!?, TableId, Atom) OptSymbolId,
    file_binding_fn: *const fn (*!?, SymbolId) SymbolId,
    modifier_flags_fn: *const fn (*!?, Decl) u32,
    creates_binding_fn: *const fn (*!?, Decl) bool,
    declaration_kind_fn: *const fn (*!?, Decl) DeclarationKind,
    declaration_symbol_fn: *const fn (*!?, Decl) SymbolId,
    has_param_exprs_fn: *const fn (*!?, FnId) bool,
    has_simple_params_fn: *const fn (*!?, FnId) bool,
    append_symbol_fn: *const fn (*!?, Atom, u32, BindingKind, Decl, ScopeId) SymbolId,
    set_depends_sloppy_fn: *const fn (*!?) void,
    record_binding_kinds_fn: *const fn (*!?) void,
}

pub struct DeclInputs {
    ctx: *!? = null,
    vt: DeclHostVTable,
    scopes: []const ScopeInfo = [],
    symbols: []const GrowingSymbol = [],
    fns: []const FnRecord = [],
    pat_symbols: []const SymbolId = [],
    stmt_scopes: []const ScopeId = [],
    stmt_kinds: []const StmtKind = [],
    import_scopes: []const ScopeId = [],
    imports: []const ImportInfo = [],
    import_spec_locals: []const Atom = [],
    import_equals_len: usize = 0,
    redeclarations: []const RedeclRecord = [],
}

pub fn scopeBoundary(inp: DeclInputs, kind: ScopeKind): ScopeBoundary {
    return switch (kind) {
        .File => ScopeBoundary{ unit: CodeUnit{ File: {} }, is_strict: inp.vt.is_strict_file_fn(inp.ctx) },
        .Fn f => ScopeBoundary{ unit: CodeUnit{ Function: f }, is_strict: inp.fns[@as(usize, @intCast(f))].is_strict },
        .FieldInitializer m => ScopeBoundary{ unit: CodeUnit{ FieldInitializer: m }, is_strict: null },
        .Class _ => ScopeBoundary{ unit: null, is_strict: true },
        .Module m => {
            if (inp.vt.is_strict_namespace_fn(inp.ctx, m)) ScopeBoundary{ unit: null, is_strict: true }
            else ScopeBoundary{ unit: null, is_strict: null }
        },
        else => ScopeBoundary{ unit: null, is_strict: null },
    };
}

fn hasLocalValue(inp: DeclInputs, symbol: SymbolId): bool {
    for (d of inp.symbols[@as(usize, @intCast(symbol))].decls) {
        const kind = inp.vt.declaration_kind_fn(inp.ctx, d);
        if (kind.bindsInTableScope() && kind != .Import) return true;
    }
    return false;
}

pub struct Declarations {
    inp: DeclInputs, scopes: RuntimeScopes = RuntimeScopes{},
    valueless_symbols: BitSet = BitSet{}, bound_without_export: BitSet = BitSet{}, depends_on_sloppy: bool = false,
    scope_units_ptr: ([*]CodeUnit!)? = null, scope_units_len: usize = 0,
    symbol_scopes_ptr: ([*]ScopeId!)? = null, symbol_scopes_len: usize = 0,
    fn_flags_ptr: ([*]u8!)? = null, fn_flags_len: usize = 0,
    import_defaults_ptr: ([*]SymbolId!)? = null, import_namespaces_ptr: ([*]SymbolId!)? = null,
    import_specs_ptr: ([*]SymbolId!)? = null, import_equals_ptr: ([*]SymbolId!)? = null,
    own_scopes_count: usize = 0, declared_syms_count: usize = 0,

    pub fn computeScopeTables(*_) {
        const n = _.inp.scopes.len;
        if (n == 0) return;
        unsafe {
            const mem = std.heap.c_allocator.alloc(CodeUnit, n) catch @panic("OOM");
            _.scope_units_ptr = mem.ptr;
            _.scope_units_len = n;
        }
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const sc = _.inp.scopes[i];
            const sb = scopeBoundary(_.inp, sc.kind);
            const parent = switch (sc.kind) {
                .ClassDecorators _ => _.inp.vt.runtime_parent_scope_fn(_.inp.ctx, @as(ScopeId, @intCast(i))),
                else => sc.parent,
            };
            const inherited: CodeUnit = if (parent != SCOPE_NONE)
                unsafe { _.scope_units_ptr.?[@as(usize, @intCast(parent))] }
            else
                CodeUnit{ File: {} };
            let unit = inherited;
            if (u := sb.unit) unit = u;
            unsafe { let p = _.scope_units_ptr.?; p[i] = unit; }
            let is_strict = parent != SCOPE_NONE && _.scopes.strict_scopes.has(@as(usize, @intCast(parent)));
            if (s := sb.is_strict) is_strict = s;
            if (is_strict) _.scopes.strict_scopes.insert(i);
        }
    }

    pub fn isSloppy(*_, scope: ScopeId): bool {
        const sloppy = !_.scopes.strict_scopes.has(@as(usize, @intCast(scope)));
        if (sloppy) { _.depends_on_sloppy = true; _.inp.vt.set_depends_sloppy_fn(_.inp.ctx); }
        return sloppy;
    }

    pub fn computeSymbolTables(*_) {
        const num_syms = _.inp.symbols.len;
        if (_.inp.import_equals_len > 0) {
            unsafe {
                const mem = std.heap.c_allocator.alloc(SymbolId, _.inp.import_equals_len) catch @panic("OOM");
                for (*slot of mem) slot.* = SYMBOL_NONE;
                _.import_equals_ptr = mem.ptr;
            }
            let idx: usize = 0;
            while (idx < num_syms) : (idx += 1) {
                for (d of _.inp.symbols[idx].decls) {
                    switch (d) {
                        .ImportEquals imp => { unsafe { let p = _.import_equals_ptr.?; p[@as(usize, @intCast(imp))] = @as(SymbolId, @intCast(idx)); } },
                        else => {},
                    }
                }
            }
        }
        let idx: usize = 0;
        while (idx < num_syms) : (idx += 1) {
            const sym = _.inp.symbols[idx];
            if ((sym.flags & SYM_EXPORT_VALUE) == 0) continue;
            const binding = _.inp.vt.file_binding_fn(_.inp.ctx, @as(SymbolId, @intCast(idx)));
            const b_idx: usize = @intCast(binding);
            if (b_idx != idx && (_.inp.symbols[b_idx].flags & SYM_VALUE) != 0 && !_.symbolCreatesBinding(_.inp.symbols[b_idx])) {
                let has_non_export = false;
                for (d of sym.decls) {
                    if (_.inp.vt.creates_binding_fn(_.inp.ctx, d) && (_.inp.vt.modifier_flags_fn(_.inp.ctx, d) & FLAG_EXPORT) == 0) {
                        has_non_export = true;
                        break;
                    }
                }
                if (has_non_export) _.bound_without_export.insert(b_idx);
            }
        }
        idx = 0;
        while (idx < num_syms) : (idx += 1) {
            const sym = _.inp.symbols[idx];
            if (sym.decls.len > 0 && !_.symbolCreatesBinding(sym) && !_.bound_without_export.has(idx)) {
                _.valueless_symbols.insert(idx);
            }
        }
        for (func of _.inp.fns) {
            if (func.this_param_pat != PARAM_NONE) {
                const p_sym = _.inp.pat_symbols[@as(usize, @intCast(func.this_param_pat))];
                if (p_sym != SYMBOL_NONE) _.valueless_symbols.insert(@as(usize, @intCast(p_sym)));
            }
        }
        if (num_syms > 0) {
            unsafe {
                const mem = std.heap.c_allocator.alloc(ScopeId, num_syms) catch @panic("OOM");
                for (*slot of mem) slot.* = SCOPE_NONE;
                _.symbol_scopes_ptr = mem.ptr;
                _.symbol_scopes_len = num_syms;
            }
        }
        let s_idx: usize = 0;
        while (s_idx < _.inp.scopes.len) : (s_idx += 1) {
            const sc = _.inp.scopes[s_idx];
            const sid: ScopeId = @intCast(s_idx);
            for (entry of _.inp.vt.table_entries_fn(_.inp.ctx, sc.locals)) {
                const listed = _.inp.symbols[@as(usize, @intCast(entry.symbol))];
                _.assignScopeIfNone(entry.symbol, sid);
                _.assignScopeIfNone(listed.export_symbol, sid);
                if ((listed.flags & SYM_EXPORT_VALUE) != 0 && listed.decls.len >= 2) {
                    for (d of listed.decls) {
                        const own = _.inp.vt.declaration_symbol_fn(_.inp.ctx, d);
                        if (own != SYMBOL_NONE && own != entry.symbol) _.assignScopeIfNone(own, sid);
                    }
                }
            }
        }
        for (redecl of _.inp.redeclarations) {
            const rejected = _.inp.vt.declaration_symbol_fn(_.inp.ctx, redecl.decl);
            if (rejected != SYMBOL_NONE) {
                const r_idx: usize = @intCast(rejected);
                if (r_idx < _.symbol_scopes_len && unsafe { _.symbol_scopes_ptr.?[r_idx] } == SCOPE_NONE) {
                    unsafe { let p = _.symbol_scopes_ptr.?; p[r_idx] = p[@as(usize, @intCast(redecl.symbol))]; }
                }
            }
        }
    }

    fn assignScopeIfNone(*_, sym: SymbolId, scope: ScopeId) {
        if (sym == SYMBOL_NONE) return;
        const idx: usize = @intCast(sym);
        if (idx < _.symbol_scopes_len && unsafe { _.symbol_scopes_ptr.?[idx] } == SCOPE_NONE) {
            unsafe { let p = _.symbol_scopes_ptr.?; p[idx] = scope; }
        }
    }

    fn symbolCreatesBinding(sym: GrowingSymbol): bool {
        for (d of sym.decls) { if (_.inp.vt.creates_binding_fn(_.inp.ctx, d)) return true; }
        return false;
    }

    pub fn implicitBlockScope(function: FnId): ScopeId {
        const top_id = _.inp.fns[@as(usize, @intCast(function))].scope;
        if (top_id == SCOPE_NONE) return SCOPE_NONE;
        const around = _.inp.scopes[@as(usize, @intCast(top_id))].parent;
        if (around == SCOPE_NONE) return SCOPE_NONE;
        return switch (_.inp.scopes[@as(usize, @intCast(around))].kind) {
            .ImplicitBlock f => if (f == function) around else SCOPE_NONE,
            else => SCOPE_NONE,
        };
    }

    fn statementEntry(statement: StmtId): StatementEntry {
        return switch (_.inp.stmt_kinds[@as(usize, @intCast(statement))]) {
            .Fn f => StatementEntry{ OwnScope: _.implicitBlockScope(f) },
            .Block list => if (list.len == 0) StatementEntry{ None: {} } else StatementEntry{ OwnScope: _.inp.vt.scope_of_stmt_fn(_.inp.ctx, list[0]) },
            .LoopOrWith body => StatementEntry{ OwnScope: _.inp.vt.scope_of_stmt_fn(_.inp.ctx, body) },
            .TryHandler handler => StatementEntry{ OwnScope: _.inp.vt.scope_of_stmt_fn(_.inp.ctx, handler) },
            .SwitchFirstBody first => StatementEntry{ OwnScope: _.inp.vt.scope_of_stmt_fn(_.inp.ctx, first) },
            .ExportDefault => StatementEntry{ ExportExpression: ATOM_DEFAULT },
            .ExportAssign => StatementEntry{ ExportExpression: ATOM_EXPORT_EQUALS },
            .Other => StatementEntry{ None: {} },
        };
    }

    fn containerExport(scope: ScopeId, name: Atom): SymbolId? {
        const cont_scope = _.inp.vt.container_scope_fn(_.inp.ctx, scope);
        const container = _.inp.scopes[@as(usize, @intCast(cont_scope))].symbol;
        if (container == SYMBOL_NONE) return null;
        return _.inp.vt.find_in_table_fn(_.inp.ctx, _.inp.symbols[@as(usize, @intCast(container))].exports, name);
    }

    pub fn computeStatementTables(*_) {
        let i: usize = 0;
        while (i < _.inp.stmt_scopes.len) : (i += 1) {
            const scope = _.inp.stmt_scopes[i];
            if (scope == SCOPE_NONE) continue;
            const stmt: StmtId = @intCast(i);
            switch (_.statementEntry(stmt)) {
                .OwnScope created => { if (created != SCOPE_NONE) _.own_scopes_count += 1; },
                .ExportExpression name => {
                    const decl = Decl{ ExportExpr: stmt };
                    if (_.inp.vt.creates_binding_fn(_.inp.ctx, decl)) {
                        if (_.containerExport(scope, name) != null) _.declared_syms_count += 1;
                    } else {
                        _.declared_syms_count += 1;
                    }
                },
                .None => {},
            }
        }
    }

    pub fn computeImportSymbols(*_) {
        const n_imp = _.inp.imports.len;
        const n_spec = _.inp.import_spec_locals.len;
        if (n_imp > 0) {
            unsafe {
                const dm = std.heap.c_allocator.alloc(SymbolId, n_imp) catch @panic("OOM");
                const nm = std.heap.c_allocator.alloc(SymbolId, n_imp) catch @panic("OOM");
                for (*s of dm) s.* = SYMBOL_NONE;
                for (*s of nm) s.* = SYMBOL_NONE;
                _.import_defaults_ptr = dm.ptr;
                _.import_namespaces_ptr = nm.ptr;
            }
        }
        if (n_spec > 0) {
            unsafe {
                const sm = std.heap.c_allocator.alloc(SymbolId, n_spec) catch @panic("OOM");
                for (*s of sm) s.* = SYMBOL_NONE;
                _.import_specs_ptr = sm.ptr;
            }
        }
        const is_js = _.inp.vt.is_js_file_fn(_.inp.ctx);
        let i: usize = 0;
        while (i < _.inp.import_scopes.len) : (i += 1) {
            const scope = _.inp.import_scopes[i];
            if (scope == SCOPE_NONE) continue;
            const id: ImportId = @intCast(i);
            const imp = _.inp.imports[i];
            const locals = _.inp.scopes[@as(usize, @intCast(_.inp.vt.container_scope_fn(_.inp.ctx, scope)))].locals;
            unsafe {
                let dp = _.import_defaults_ptr.?;
                let np = _.import_namespaces_ptr.?;
                dp[i] = _.findImportSym(locals, imp.default_name, Decl{ ImportDefault: id }, is_js);
                np[i] = _.findImportSym(locals, imp.namespace_name, Decl{ ImportNamespace: id }, is_js);
            }
            for (spec of imp.named) {
                const s_idx: usize = @intCast(spec);
                unsafe {
                    let sp = _.import_specs_ptr.?;
                    sp[s_idx] = _.findImportSym(locals, _.inp.import_spec_locals[s_idx], Decl{ ImportSpec: spec }, is_js);
                }
            }
        }
    }

    fn findImportSym(locals: TableId, name: Atom, decl: Decl, is_js: bool): SymbolId {
        if (name == ATOM_NONE) return SYMBOL_NONE;
        const sym_opt = _.inp.vt.find_in_table_fn(_.inp.ctx, locals, name);
        if (sym_opt == null) return SYMBOL_NONE;
        const sym = sym_opt.?;
        if (is_js) return sym;
        let has_decl = false;
        for (d of _.inp.symbols[@as(usize, @intCast(sym))].decls) {
            if (d.eql(decl)) { has_decl = true; break; }
        }
        if (has_decl && !hasLocalValue(_.inp, sym)) return sym;
        return SYMBOL_NONE;
    }

    pub fn computeParameterExpressions(*_) {
        const n = _.inp.fns.len;
        if (n == 0) return;
        unsafe {
            const mem = std.heap.c_allocator.alloc(u8, n) catch @panic("OOM");
            for (*s of mem) s.* = 0;
            _.fn_flags_ptr = mem.ptr;
            _.fn_flags_len = n;
        }
        let i: usize = 0;
        while (i < n) : (i += 1) {
            const func = _.inp.fns[i];
            if (!func.has_body || !func.has_params) continue;
            const fid: FnId = @intCast(i);
            let f: u8 = 0;
            if (_.inp.vt.has_param_exprs_fn(_.inp.ctx, fid)) f |= FN_FLAG_HAS_PARAM_EXPRS;
            if (!_.inp.vt.has_simple_params_fn(_.inp.ctx, fid)) f |= FN_FLAG_HAS_REST_OR_DEFAULT;
            unsafe { let p = _.fn_flags_ptr.?; p[i] = f; }
        }
    }

    pub fn visibleSymbol(scope: ScopeId, name: Atom): SymbolId? {
        const locals = _.inp.scopes[@as(usize, @intCast(scope))].locals;
        const sym_opt = _.inp.vt.find_in_table_fn(_.inp.ctx, locals, name);
        if (sym_opt == null) return null;
        const sym = sym_opt.?;
        if (_.scopes.isScopeBinding(_.valueless_symbols.slice(), _.inp.symbols[@as(usize, @intCast(sym))].flags, sym)) return sym;
        return null;
    }
    pub fn firstTableScopeBinding(symbol: SymbolId): Declaration? {
        for (d of _.inp.symbols[@as(usize, @intCast(symbol))].decls) {
            const kind = _.inp.vt.declaration_kind_fn(_.inp.ctx, d);
            if (kind.bindsInTableScope()) return Declaration{ decl: d, kind: kind };
        }
        return null;
    }
    pub fn visibleBinding(scope: ScopeId, name: Atom): VisibleBinding? {
        if (sym := _.visibleSymbol(scope, name)) {
            if (first := _.firstTableScopeBinding(sym)) return VisibleBinding{ symbol: sym, decl: first };
        }
        return _.scopes.findAppended(scope, name);
    }
    pub fn appendBinding(*_, scope: ScopeId, name: Atom, flags: u32, kind: BindingKind, declaration: Declaration): SymbolId {
        const sym = _.inp.vt.append_symbol_fn(_.inp.ctx, name, flags, kind, declaration.decl, scope);
        _.scopes.insertAppended(AppendedBindingEntry{ scope: scope, name: name, symbol: sym, decl: declaration });
        return sym;
    }
    pub fn finish(*_) { _.inp.vt.record_binding_kinds_fn(_.inp.ctx); _.scopes.listAppendedNames(); }

    ~init() {
        _.scopes.~init(); _.valueless_symbols.~init(); _.bound_without_export.~init();
        unsafe {
            if (p := _.scope_units_ptr) std.heap.c_allocator.free(p[0.._.scope_units_len]);
            if (p := _.symbol_scopes_ptr) std.heap.c_allocator.free(p[0.._.symbol_scopes_len]);
            if (p := _.fn_flags_ptr) std.heap.c_allocator.free(p[0.._.fn_flags_len]);
            if (p := _.import_defaults_ptr) std.heap.c_allocator.free(p[0.._.inp.imports.len]);
            if (p := _.import_namespaces_ptr) std.heap.c_allocator.free(p[0.._.inp.imports.len]);
            if (p := _.import_specs_ptr) std.heap.c_allocator.free(p[0.._.inp.import_spec_locals.len]);
            if (p := _.import_equals_ptr) std.heap.c_allocator.free(p[0.._.inp.import_equals_len]);
        }
        _.scope_units_ptr = null; _.symbol_scopes_ptr = null; _.fn_flags_ptr = null;
        _.import_defaults_ptr = null; _.import_namespaces_ptr = null; _.import_specs_ptr = null; _.import_equals_ptr = null;
    }
}
