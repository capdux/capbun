// Source: bun-v1.5.0 src/sema/bind/runtime/stability.rs | Eco: standalone
//! Computes binding stability (single-init, stored, eval-visible, mapped argument) and initializer resolution.

pub type SymbolId = u32; pub type PatId = u32; pub type VarDeclId = u32; pub type StmtId = u32;
pub type FnId = u32; pub type ClassId = u32; pub type EnumId = u32; pub type ModuleId = u32;
pub type ImportEqualsId = u32; pub type ExprId = u32; pub type PropId = u32; pub type ScopeId = u32;
pub type TableId = u32; pub type Atom = u32; pub type OptDecl = Decl?; pub type OptSymbolId = SymbolId?;
pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const FLAG_AMBIENT: u32 = 1 << 0; pub const FLAG_INITIALIZED_FIRST: u32 = 1 << 1;

pub enum BindingKind: u8 {
    NoBinding, Import, TypeScriptContainer, Var, Let, Const, SimpleCatchParameter,
    Class, ClassInnerName, Function, FunctionName, Parameter,
    fn isImmutable(): bool { return _ == .Const || _ == .FunctionName || _ == .ClassInnerName || _ == .Import; }
}
pub enum BindingStability: u8 {
    NoBinding, Linked, ContainerMember, VisibleToEval, MappedArgument, Stable, Stored, NotInitializedOnce,
}
pub enum CodeUnit: u8 { File, Function }
pub union(enum) Binding { Free, Symbol: SymbolId }
pub enum VarKind: u8 { Var, Let, Const }
pub enum FnKind: u8 { Decl, Expr, Other }
pub union(enum) ClassOwner { Stmt: StmtId, Expr: ExprId }
pub union(enum) FnOwner { None, Stmt: StmtId, Expr: ExprId, Member: u32, Type: u32 }
pub enum GlobalCode: u8 { Script, Module }
pub enum PatKind: u8 { Ident, Other }
pub union(enum) StmtKind { For: StmtId, NonLoop, Loop, ExportDefault: ExprId, ExportAssign: ExprId }
pub union(enum) PropKey { Name: Atom, Other }
pub enum ImportEqualsTarget: u8 { Entity, Require }

pub union(enum) Decl {
    Param: PatId, Var: PatId, Require: PatId, Fn: FnId, Class: ClassId,
    Enum: EnumId, Module: ModuleId, ExportExpr: StmtId, ImportEquals: ImportEqualsId, Other,

    fn eql(other: Decl): bool {
        return switch (_) {
            .Param a => switch (other) { .Param b => a == b, else => false },
            .Var a => switch (other) { .Var b => a == b, else => false },
            .Require a => switch (other) { .Require b => a == b, else => false },
            .Fn a => switch (other) { .Fn b => a == b, else => false },
            .Class a => switch (other) { .Class b => a == b, else => false },
            .Enum a => switch (other) { .Enum b => a == b, else => false },
            .Module a => switch (other) { .Module b => a == b, else => false },
            .ExportExpr a => switch (other) { .ExportExpr b => a == b, else => false },
            .ImportEquals a => switch (other) { .ImportEquals b => a == b, else => false },
            .Other => switch (other) { .Other => true, else => false },
        };
    }
}

pub union(enum) Parent { None, Stmt: StmtId, FnBody: FnId, File, Module: ModuleId, Other }
pub struct PatPropParent { parent: PatId = ID_NONE, property: PropId = ID_NONE }
pub union(enum) PatParent { None, Param: u32, Var: VarDeclId, Prop: PatPropParent, Elem: PatId }
pub union(enum) Initializers { None, One: Decl, Several }

pub struct SmallAtomPath {
    items: [16]Atom = [0; 16], len: u8 = 0,
    fn push(*_, key: Atom): bool {
        if (_.len >= 16) return false;
        _.items[@as(usize, @intCast(_.len))] = key; _.len += 1; return true;
    }
    fn reverse(*_) {
        if (_.len <= 1) return;
        let lo: usize = 0; let hi: usize = @as(usize, @intCast(_.len)) - 1;
        while (lo < hi) { const tmp = _.items[lo]; _.items[lo] = _.items[hi]; _.items[hi] = tmp; lo += 1; hi -= 1; }
    }
}

pub struct PatternPropInit { source: ExprId = ID_NONE, path: SmallAtomPath = SmallAtomPath{} }
pub union(enum) BindingInitializer {
    Opaque, Import, Class: ClassId, Function: FnId, Namespace: ModuleId, Enum: EnumId,
    Expression: ExprId, EntityName: ImportEqualsId, PatternProperty: PatternPropInit,
}

pub struct VarDeclNode { init: ExprId = ID_NONE, flags: u32 = 0 }
pub struct FnNode { kind: FnKind = .Other, has_body: bool = false, flags: u32 = 0 }
pub struct ClassNode { flags: u32 = 0 }
pub struct EnumNode { flags: u32 = 0 }
pub struct PropNode { is_rest: bool = false, has_default: bool = false }
pub struct AnnexBFn { var_symbol: SymbolId = ID_NONE, func: FnId = ID_NONE }
pub struct ParamVarCopy { variable: SymbolId = ID_NONE }
pub struct SymbolPair { key: u32 = 0, symbol: SymbolId = ID_NONE }
pub struct DeclSymbolPair { decl: Decl = .Other, symbol: SymbolId = ID_NONE }
pub struct StoreRef { symbol: SymbolId = ID_NONE }
pub struct GlobalCodeEntry { func: FnId = ID_NONE, code: GlobalCode = .Script }
pub struct DeclRange { start: u32 = 0, len: u32 = 0 }
pub struct SymbolEntry { parent: SymbolId = ID_NONE, decls: DeclRange = DeclRange{} }
pub struct FnBoundEntry { owner: FnOwner = .None, scope: ScopeId = ID_NONE }
pub struct ScopeEntry { locals: TableId = 0 }

pub struct HirView {
    ctx: *!? = null, pats: []const PatKind = [], var_decls: []const VarDeclNode = [],
    fns: []const FnNode = [], classes: []const ClassNode = [], enums: []const EnumNode = [],
    module_count: usize = 0, stmts: []const StmtKind = [], props: []const PropNode = [],
    import_equals_targets: []const ImportEqualsTarget = [], global_code: []const GlobalCodeEntry = [],
    has_mapped_file_args: bool = false,
    runtime_binding_key_fn: *const fn (*!?, PropId) PropKey, is_loop_head_fn: *const fn (*!?, Parent, StmtId) bool,
}

pub struct BoundView {
    ctx: *!? = null, file_symbol: SymbolId = ID_NONE, file_uses_arguments: bool = false,
    symbols: []const SymbolEntry = [], decls_pool: []const Decl = [], scopes: []const ScopeEntry = [],
    fns: []const FnBoundEntry = [], var_stmt: []const StmtId = [], pat_parent: []const PatParent = [],
    class_scope: []const ScopeId = [], class_owner: []const ClassOwner = [], stores: []const StoreRef = [],
    annex_b_functions: []const AnnexBFn = [], parameter_var_copies: []const ParamVarCopy = [],
    inner_class_symbols: []const SymbolPair = [], container_parameters: []const SymbolPair = [],
    declared_symbols: []const DeclSymbolPair = [], import_equals_symbols: []const SymbolId = [],
    eval_visible_symbols: []const u64 = [], redeclared_commonjs_variables: []const SymbolId = [],
    parent_of_stmt_fn: *const fn (*!?, StmtId) Parent, declared_binding_symbol_fn: *const fn (*!?, Decl) OptSymbolId,
    variable_kind_fn: *const fn (*!?, VarDeclId) VarKind, init_pat_binding_fn: *const fn (*!?, PatId) Binding,
    required_by_fn: *const fn (*!?, PatId) bool, own_decorated_class_fn: *const fn (*!?, SymbolId) OptSymbolId,
    makes_namespace_obj_fn: *const fn (*!?, ModuleId) bool, binding_kind_fn: *const fn (*!?, SymbolId) BindingKind,
    is_mapped_argument_fn: *const fn (*!?, SymbolId, bool) bool, is_global_of_script_fn: *const fn (*!?, SymbolId) bool,
    table_symbols_fn: *const fn (*!?, TableId) []const SymbolId, initializing_decl_fn: *const fn (*!?, SymbolId) OptDecl,
}

pub struct StabilityResult {
    stabilities: []BindingStability = [], initializers: []OptDecl = [],
    initialized_first: []SymbolId = [], depends_on_sloppy_mode: bool = false,

    ~init() {
        unsafe {
            if (_.stabilities.len > 0) std.heap.page_allocator.free(_.stabilities);
            if (_.initializers.len > 0) std.heap.page_allocator.free(_.initializers);
            if (_.initialized_first.len > 0) std.heap.page_allocator.free(_.initialized_first);
        }
        _.stabilities = []; _.initializers = []; _.initialized_first = [];
    }
}

struct StabilityPass {
    hir: HirView, bound: BoundView, initializers: []Initializers = [],
    init_first_ptr: ([*]SymbolId)? = null, init_first_len: usize = 0, init_first_cap: usize = 0,

    ~init() {
        unsafe {
            if (_.initializers.len > 0) std.heap.page_allocator.free(_.initializers);
            if (p := _.init_first_ptr) std.heap.page_allocator.free(p[0.._.init_first_cap]);
        }
        _.initializers = []; _.init_first_ptr = null; _.init_first_len = 0; _.init_first_cap = 0;
    }

    fn pushInitializedFirst(*_, sym: SymbolId) {
        if (_.init_first_len == _.init_first_cap) {
            const new_cap: usize = if (_.init_first_cap == 0) 32 else _.init_first_cap * 2;
            const alloc_res = unsafe { std.heap.page_allocator.alloc(SymbolId, new_cap) };
            let slice = alloc_res catch return;
            if (old := _.init_first_ptr) {
                let i: usize = 0;
                while (i < _.init_first_len) : (i += 1) slice[i] = unsafe { old[i] };
                unsafe { std.heap.page_allocator.free(old[0.._.init_first_cap]); }
            }
            _.init_first_ptr = slice.ptr;
            _.init_first_cap = new_cap;
        }
        if (_.init_first_ptr != null) {
            let p = _.init_first_ptr.?;
            unsafe { p[_.init_first_len] = sym; }
            _.init_first_len += 1;
        }
    }

    fn add(*_, symbol: SymbolId, decl: Decl) {
        const idx: usize = @intCast(symbol);
        if (idx >= _.initializers.len) return;
        _.initializers[idx] = switch (_.initializers[idx]) { .None => Initializers{ One: decl }, else => .Several };
    }
    fn addRepeated(*_, symbol: SymbolId) {
        const idx: usize = @intCast(symbol);
        if (idx < _.initializers.len) _.initializers[idx] = .Several;
    }
    fn addContainer(*_, symbol: SymbolId, decl: Decl) {
        const idx: usize = @intCast(symbol);
        if (idx >= _.initializers.len) return;
        const dr = _.bound.symbols[idx].decls;
        _.initializers[idx] = switch (_.initializers[idx]) {
            .None => Initializers{ One: decl },
            .One merged => if (declListContains(_.bound.decls_pool, dr, merged)
                && declListContains(_.bound.decls_pool, dr, decl)) Initializers{ One: merged } else .Several,
            .Several => .Several,
        };
    }
    fn addDeclared(*_, decl: Decl) {
        if (sym := _.bound.declared_binding_symbol_fn(_.bound.ctx, decl)) _.add(sym, decl);
    }
    fn addPatterns(*_) {
        let index: usize = 0;
        while (index < _.hir.pats.len) : (index += 1) {
            if (_.hir.pats[index] != .Ident) continue;
            const name: PatId = @intCast(index);
            switch (patternRoot(_.bound, name)) {
                .Param => _.addDeclared(Decl{ Param: name }),
                .Var decl_id => _.addVariable(name, decl_id),
                else => {},
            }
        }
    }
    fn addVariable(*_, name: PatId, declaration: VarDeclId) {
        const decl_idx: usize = @intCast(declaration);
        const stmt = _.bound.var_stmt[decl_idx];
        if (stmt == ID_NONE) return;
        const is_var = _.bound.variable_kind_fn(_.bound.ctx, declaration) == .Var;
        const is_head = _.hir.is_loop_head_fn(_.hir.ctx, _.bound.parent_of_stmt_fn(_.bound.ctx, stmt), stmt);
        if (is_var && _.hir.var_decls[decl_idx].init == ID_NONE && !is_head) return;
        let sym: SymbolId = ID_NONE;
        switch (_.bound.init_pat_binding_fn(_.bound.ctx, name)) { .Symbol s => sym = s, .Free => { return; } }
        const decl = if (_.bound.required_by_fn(_.bound.ctx, name)) Decl{ Require: name } else Decl{ Var: name };
        _.add(sym, decl);
        if ((_.hir.var_decls[decl_idx].flags & FLAG_INITIALIZED_FIRST) != 0) _.pushInitializedFirst(sym);
        if (is_var && (is_head || isRepeated(_.hir, _.bound, stmt))) _.addRepeated(sym);
    }

    fn addFunctions(*_) {
        let index: usize = 0;
        while (index < _.hir.fns.len) : (index += 1) {
            const f = _.hir.fns[index];
            const is_fn = f.kind == .Decl || f.kind == .Expr;
            const has_owner = switch (_.bound.fns[index].owner) { .None => false, else => true };
            if (is_fn && f.has_body && (f.flags & FLAG_AMBIENT) == 0 && has_owner) {
                _.addDeclared(Decl{ Fn: @intCast(index) });
            }
        }
        for (hoisted of _.bound.annex_b_functions) {
            _.add(hoisted.var_symbol, Decl{ Fn: hoisted.func });
            const eval_once = switch (_.bound.fns[@as(usize, @intCast(hoisted.func))].owner) {
                .Stmt stmt => !isRepeated(_.hir, _.bound, stmt),
                else => false,
            };
            if (!eval_once) _.addRepeated(hoisted.var_symbol);
        }
        for (copy of _.bound.parameter_var_copies) {
            const dr = _.bound.symbols[@as(usize, @intCast(copy.variable))].decls;
            if (dr.len > 0) _.add(copy.variable, _.bound.decls_pool[@as(usize, @intCast(dr.start))]);
        }
    }

    fn addClasses(*_) {
        let index: usize = 0;
        while (index < _.hir.classes.len) : (index += 1) {
            if (_.bound.class_scope[index] == ID_NONE || (_.hir.classes[index].flags & FLAG_AMBIENT) != 0) continue;
            const id: ClassId = @intCast(index);
            switch (_.bound.class_owner[index]) {
                .Stmt => _.addDeclared(Decl{ Class: id }),
                .Expr => {},
            }
            if (inner := findSymbolPair(_.bound.inner_class_symbols, id)) {
                _.add(inner, Decl{ Class: id });
                if (own_sym := _.bound.own_decorated_class_fn(_.bound.ctx, inner)) _.add(own_sym, Decl{ Class: id });
            }
        }
    }

    fn addContainers(*_) {
        let ei: usize = 0;
        while (ei < _.hir.enums.len) : (ei += 1) {
            const decl = Decl{ Enum: @intCast(ei) };
            if ((_.hir.enums[ei].flags & FLAG_AMBIENT) == 0) {
                if (sym := _.bound.declared_binding_symbol_fn(_.bound.ctx, decl)) _.addContainer(sym, decl);
            }
        }
        let mi: usize = 0;
        while (mi < _.hir.module_count) : (mi += 1) {
            const mid: ModuleId = @intCast(mi);
            const decl = Decl{ Module: mid };
            if (_.bound.makes_namespace_obj_fn(_.bound.ctx, mid)) {
                if (sym := _.bound.declared_binding_symbol_fn(_.bound.ctx, decl)) _.addContainer(sym, decl);
            }
        }
        for (pair of _.bound.container_parameters) {
            const dr = _.bound.symbols[@as(usize, @intCast(pair.symbol))].decls;
            if (dr.len > 0) _.add(pair.symbol, _.bound.decls_pool[@as(usize, @intCast(dr.start))]);
        }
    }

    fn addExpressions(*_) {
        for (entry of _.bound.declared_symbols) {
            switch (entry.decl) { .ExportExpr => _.add(entry.symbol, entry.decl), else => {} }
        }
        let idx: usize = 0;
        while (idx < _.bound.import_equals_symbols.len) : (idx += 1) {
            _.add(_.bound.import_equals_symbols[idx], Decl{ ImportEquals: @intCast(idx) });
        }
    }

    fn isMappedWrapperParameter(symbol: SymbolId): bool {
        return _.bound.file_uses_arguments
            && _.hir.has_mapped_file_args
            && containsSymbol(_.bound.redeclared_commonjs_variables, symbol);
    }

    fn classify(symbol: SymbolId): BindingStability {
        const kind = _.bound.binding_kind_fn(_.bound.ctx, symbol);
        if (kind == .NoBinding) return .NoBinding;
        if (kind == .Import) return .Linked;
        const idx: usize = @intCast(symbol);
        const container = _.bound.symbols[idx].parent;
        if (container != ID_NONE && container != _.bound.file_symbol) return .ContainerMember;
        if (!kind.isImmutable() && hasBit(_.bound.eval_visible_symbols, idx)) return .VisibleToEval;
        if (kind == .Parameter && _.bound.is_mapped_argument_fn(_.bound.ctx, symbol, true)) return .MappedArgument;
        if (kind == .Var && _.isMappedWrapperParameter(symbol)) return .MappedArgument;
        const is_hoisted = kind == .Var || kind == .TypeScriptContainer;
        return switch (_.initializers[idx]) {
            .One => .Stable,
            .None => if (is_hoisted) .Stable else .NotInitializedOnce,
            .Several => .NotInitializedOnce,
        };
    }
}

pub fn computeStability(hir: HirView, bound: BoundView): StabilityResult {
    const count = bound.symbols.len;
    let res = StabilityResult{};
    if (count == 0) return res;
    let init_buf = (unsafe { std.heap.page_allocator.alloc(Initializers, count) }) catch return res;
    for (*slot of init_buf) slot.* = .None;
    let pass = StabilityPass{ hir: hir, bound: bound, initializers: init_buf };
    pass.addPatterns(); pass.addFunctions(); pass.addClasses(); pass.addContainers(); pass.addExpressions();

    let stabs = (unsafe { std.heap.page_allocator.alloc(BindingStability, count) }) catch return res;
    let i: usize = 0;
    while (i < count) : (i += 1) stabs[i] = pass.classify(@intCast(i));
    for (store of bound.stores) {
        const idx: usize = @intCast(store.symbol);
        if (idx < stabs.len && stabs[idx] == .Stable && !bound.binding_kind_fn(bound.ctx, store.symbol).isImmutable()) {
            stabs[idx] = .Stored;
        }
    }
    for (gc of hir.global_code) {
        if (gc.code != .Script) continue;
        const table_id = bound.scopes[@as(usize, @intCast(bound.fns[@as(usize, @intCast(gc.func))].scope))].locals;
        for (local of bound.table_symbols_fn(bound.ctx, table_id)) {
            if (bound.is_global_of_script_fn(bound.ctx, local)) stabs[@as(usize, @intCast(local))] = .Stored;
        }
    }
    let out_inits = (unsafe { std.heap.page_allocator.alloc(OptDecl, count) }) catch {
        unsafe { std.heap.page_allocator.free(stabs); }
        return res;
    };
    i = 0;
    while (i < count) : (i += 1) out_inits[i] = switch (pass.initializers[i]) { .One d => d, else => null };
    let out_first: []SymbolId = [];
    if (pass.init_first_len > 0) {
        const first_opt = (unsafe { std.heap.page_allocator.alloc(SymbolId, pass.init_first_len) }) catch null;
        if (first_opt != null) {
            let first_slice = first_opt.?;
            if (p := pass.init_first_ptr) {
                let k: usize = 0;
                while (k < pass.init_first_len) : (k += 1) first_slice[k] = unsafe { p[k] };
            }
            sortU32(first_slice);
            out_first = first_slice;
        }
    }
    let has_mapped = false;
    for (s of stabs) if (s == .MappedArgument) { has_mapped = true; break; }
    res.stabilities = stabs; res.initializers = out_inits;
    res.initialized_first = out_first; res.depends_on_sloppy_mode = has_mapped;
    return res;
}

fn isRepeated(hir: HirView, bound: BoundView, statement: StmtId): bool {
    let cur = statement;
    while (true) {
        const parent: StmtId = switch (bound.parent_of_stmt_fn(bound.ctx, cur)) {
            .Stmt p => if (p != ID_NONE) p else return true,
            .FnBody => return false, .File => return false, .Module => return false, else => return true,
        };
        switch (hir.stmts[@as(usize, @intCast(parent))]) {
            .For init_stmt => { if (init_stmt != cur) return true; },
            .NonLoop => {}, .ExportDefault => {}, .ExportAssign => {}, .Loop => { return true; },
        }
        cur = parent;
    }
}

fn findPatternInitializer(hir: HirView, bound: BoundView, name: PatId): BindingInitializer {
    let path = SmallAtomPath{};
    let pattern = name;
    let declaration: VarDeclId = ID_NONE;
    while (true) {
        switch (bound.pat_parent[@as(usize, @intCast(pattern))]) {
            .Var d => { declaration = d; break; },
            .Prop pp => {
                let key_atom: Atom = 0;
                switch (hir.runtime_binding_key_fn(hir.ctx, pp.property)) {
                    .Name k => key_atom = k,
                    .Other => { return .Opaque; },
                }
                const prop = hir.props[@as(usize, @intCast(pp.property))];
                if (prop.is_rest || prop.has_default || !path.push(key_atom)) return .Opaque;
                pattern = pp.parent;
            },
            else => { return .Opaque; },
        }
    }
    const source = hir.var_decls[@as(usize, @intCast(declaration))].init;
    if (source == ID_NONE) return .Opaque;
    if (path.len == 0) return BindingInitializer{ Expression: source };
    path.reverse();
    return BindingInitializer{ PatternProperty: PatternPropInit{ source: source, path: path } };
}

pub fn findBindingInitializer(hir: HirView, bound: BoundView, symbol: SymbolId): BindingInitializer {
    if (bound.binding_kind_fn(bound.ctx, symbol) == .Import) return .Import;
    const found_decl = bound.initializing_decl_fn(bound.ctx, symbol);
    if (found_decl == null) return .Opaque;
    const decl = found_decl.?;
    return switch (decl) {
        .Class c => BindingInitializer{ Class: c },
        .Fn f => BindingInitializer{ Function: f },
        .Module m => BindingInitializer{ Namespace: m },
        .Enum e => BindingInitializer{ Enum: e },
        .Var name => switch (bound.pat_parent[@as(usize, @intCast(name))]) {
            .Var d => {
                const src = hir.var_decls[@as(usize, @intCast(d))].init;
                return if (src != ID_NONE) BindingInitializer{ Expression: src } else .Opaque;
            },
            else => findPatternInitializer(hir, bound, name),
        },
        .Require name => switch (bound.pat_parent[@as(usize, @intCast(name))]) {
            .Var d => {
                const src = hir.var_decls[@as(usize, @intCast(d))].init;
                return if (src != ID_NONE) BindingInitializer{ Expression: src } else .Opaque;
            },
            else => findPatternInitializer(hir, bound, name),
        },
        .ExportExpr stmt => switch (hir.stmts[@as(usize, @intCast(stmt))]) {
            .ExportDefault val => BindingInitializer{ Expression: val },
            .ExportAssign val => BindingInitializer{ Expression: val },
            else => .Opaque,
        },
        .ImportEquals imp => switch (hir.import_equals_targets[@as(usize, @intCast(imp))]) {
            .Entity => BindingInitializer{ EntityName: imp },
            .Require => .Import,
        },
        else => .Opaque,
    };
}

fn patternRoot(bound: BoundView, name: PatId): PatParent {
    let cur = name;
    while (true) {
        const p = bound.pat_parent[@as(usize, @intCast(cur))];
        switch (p) { .Prop pp => cur = pp.parent, .Elem parent => cur = parent, else => { return p; } }
    }
}
fn declListContains(pool: []const Decl, dr: DeclRange, target: Decl): bool {
    const start: usize = @intCast(dr.start);
    const end = start + @as(usize, @intCast(dr.len));
    let i = start;
    while (i < end) : (i += 1) if (pool[i].eql(target)) return true;
    return false;
}
fn findSymbolPair(pairs: []const SymbolPair, key: u32): SymbolId? {
    let lo: usize = 0; let hi = pairs.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (pairs[mid].key == key) return pairs[mid].symbol;
        if (pairs[mid].key < key) lo = mid + 1 else hi = mid;
    }
    return null;
}
fn containsSymbol(slice: []const SymbolId, target: SymbolId): bool {
    for (s of slice) if (s == target) return true;
    return false;
}
fn hasBit(words: []const u64, index: usize): bool {
    const word = index / 64;
    if (word >= words.len) return false;
    return ((words[word] >> @as(u6, @intCast(index % 64))) & 1) != 0;
}
fn sortU32(items: []u32) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1] > key) : (j -= 1) items[j] = items[j - 1];
        items[j] = key;
    }
}
