// Source: bun-v1.5.0 src/sema/bind/runtime/references.rs | Eco: standalone
//! Computes runtime identifier bindings, hoisted var initializations, redeclared CommonJS
//! bindings, dynamic lookups, exports, entity roots, and labeled jump targets.

pub type Atom = u32; pub type ExprId = u32; pub type PatId = u32; pub type StmtId = u32;
pub type FnId = u32; pub type ScopeId = u32; pub type SymbolId = u32; pub type TableId = u32;
pub type MemberId = u32; pub type JsxId = u32; pub type ImportSpecId = u32; pub type ExportSpecId = u32; pub type ImportEqualsId = u32;

pub const ATOM_EMPTY: Atom = 0; pub const ATOM_ARGUMENTS: Atom = 1; pub const ATOM_BUN_BUNDLE: Atom = 2;
pub const ATOM_REQUIRE: Atom = 3; pub const ATOM_MODULE: Atom = 4; pub const ATOM_EXPORTS: Atom = 5;
pub const ATOM_FILENAME: Atom = 6; pub const ATOM_DIRNAME: Atom = 7;
pub const ID_NONE: u32 = 0xFFFF_FFFF; pub const IDENTS_IN_RUN: usize = 64;
pub const RARE_ODD_JUMP: u32 = 1 << 0; pub const FLAG_TYPE_ONLY: u32 = 1 << 0; pub const FLAG_AMBIENT: u32 = 1 << 1;

pub const FN_FLAG_HAS_ARGUMENTS_VARIABLE: u16 = 1 << 0; pub const FN_FLAG_USES_ARGUMENTS: u16 = 1 << 1;
pub const FN_FLAG_HANDS_ARGUMENTS_ON: u16 = 1 << 2; pub const FN_FLAG_READS_ELEMENTS_OF_ARGUMENTS: u16 = 1 << 3;
pub const FN_FLAG_MAY_READ_ABOVE_ARGUMENTS: u16 = 1 << 4; pub const FN_FLAG_MENTIONS_OWN_NAME: u16 = 1 << 5;
pub const FN_FLAG_HAS_DIRECT_EVAL: u16 = 1 << 6;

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

pub enum BindingKind: u8 { NoBinding = 0, Var = 1, Let = 2, Const = 3, Parameter = 4, Function = 5, FunctionName = 6, Class = 7, Import = 8, SimpleCatchParameter = 9, TypeScriptContainer = 10 }
pub enum DeclarationKind: u8 { Var, Parameter, TopLevelFunction, BlockFunction, Lexical, Import, SimpleCatchParameter, Enum, Namespace, ImportEquals, ImplicitBlockFunction, BlockScopedRequire, NoBinding }
pub enum ScopeKind: u8 { File, Fn, Module, Enum, Class, ClassDecorators, FieldInitializer, ImplicitBlock, Block }
pub enum GlobalCode: u8 { Script, Module, CommonJs }
pub enum VarKind: u8 { Var, Let, Const }

pub enum CommonJsVariable: u8 {
    Require, Module, Exports, Filename, Dirname,
    fn name(): Atom {
        return switch (_) { .Require => ATOM_REQUIRE, .Module => ATOM_MODULE, .Exports => ATOM_EXPORTS, .Filename => ATOM_FILENAME, .Dirname => ATOM_DIRNAME };
    }
}

pub const COMMONJS_VARIABLES: [5]CommonJsVariable = [.Require, .Module, .Exports, .Filename, .Dirname];

pub union(enum) CodeUnit { File: void, Function: FnId, FieldInitializer: MemberId }

pub union(enum) Binding {
    Symbol: SymbolId, Free: void, Arguments: CodeUnit, CommonJs: CommonJsVariable,
    fn eql(other: Binding): bool {
        return switch (_) {
            .Symbol a => switch (other) { .Symbol b => a == b, else => false },
            .Free => switch (other) { .Free => true, else => false },
            .CommonJs a => switch (other) { .CommonJs b => a == b, else => false },
            .Arguments a => switch (other) {
                .Arguments b => switch (a) {
                    .File => switch (b) { .File => true, else => false },
                    .Function x => switch (b) { .Function y => x == y, else => false },
                    .FieldInitializer x => switch (b) { .FieldInitializer y => x == y, else => false },
                },
                else => false,
            },
        };
    }
}

pub union(enum) Parent { None: void, File: void, Stmt: StmtId, Expr: ExprId }
pub union(enum) Decl { Var: PatId, Require: PatId, Fn: FnId, Other: u32 }
pub union(enum) ExprKind { Ident: Atom, Jsx: JsxId, Call: ExprId, Member: ExprId, Other: void }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub union(enum) StmtKind { Break: Atom, Continue: Atom, Labeled: LabeledStmt, ForIn: LoopLeft, ForOf: LoopLeft, Other: void }

pub struct LabeledStmt { label: Atom, body: StmtId } pub struct LoopLeft { left: StmtId }
pub struct RuntimeBindOptions { object_prototype_takes_names: bool = false }
pub struct IdentScope { ident: ExprId, scope: ScopeId } pub struct ExprBinding { expr: ExprId, binding: Binding }
pub struct PatBinding { pat: PatId, binding: Binding } pub struct PatScope { pat: PatId, scope: ScopeId }
pub struct ExprScope { expr: ExprId, scope: ScopeId } pub struct SymCommonJs { symbol: SymbolId, variable: CommonJsVariable }
pub struct ExportBinding { spec: ExportSpecId, binding: Binding } pub struct EntityRootBinding { id: ImportEqualsId, binding: Binding }
pub struct JumpTarget { jump: StmtId, target: StmtId } pub struct ImportMetaUse { may_be_modified: bool = false, has_path_written: bool = false }
pub struct DirectEval { scope: ScopeId, is_sloppy: bool, function: FnId = ID_NONE }
pub struct ParameterVarCopy { function: FnId, parameter: SymbolId = ID_NONE, variable: SymbolId = ID_NONE }
pub struct AnnexBFunction { arguments_of: CodeUnit? = null } pub struct TableEntry { name: Atom, symbol: SymbolId }
pub struct AppendedEntry { scope: ScopeId, name: Atom, symbol: SymbolId, decl_kind: DeclarationKind }
pub struct ScopeRecord { kind: ScopeKind, parent: ScopeId = ID_NONE, locals: TableId = ID_NONE }
pub struct SymbolRecord { name: Atom, decls: []const Decl = [], export_symbol: SymbolId = ID_NONE, is_var: bool = false }
pub struct ExprNode { kind: ExprKind, pos: u32 = 0 } pub struct PatNode { kind: PatKind, pos: u32 = 0 }
pub struct StmtNode { kind: StmtKind } pub struct JsxNode { tag: ExprId = ID_NONE, close_tag: ExprId = ID_NONE }
pub struct ImportSpecNode { local: Atom, type_only: bool = false } pub struct ExportSpecNode { local: Atom, type_only: bool = false }
pub struct ImportNode { spec: Atom, stmt: StmtId, type_only: bool = false, named: []const ImportSpecId = [] }
pub struct ExportNode { has_module_specifier: bool = false, type_only: bool = false, items: []const ExportSpecId = [] }
pub struct VarDeclNode { kind: VarKind, pat: PatId, has_init: bool = false, pos: u32 = 0 }
pub struct ImportEqualsNode { is_require: bool = false, flags: u32 = 0, root_atom: Atom = ATOM_EMPTY }
pub struct LoadedImportPair { alias_atom: Atom, variable_atom: Atom } pub struct GlobalCodeSpan { start: u32, kind: GlobalCode }
pub struct Found { binding: Binding = .Free, scope: ScopeId = ID_NONE, dynamic_scope: ScopeId = ID_NONE, behind_eval: bool = false }

pub fn isIntrinsicJsxName(name_bytes: []const u8): bool {
    if (name_bytes.len == 0) return false;
    const first = name_bytes[0];
    return (first >= 'a' && first <= 'z') || std.mem.indexOfScalar(u8, name_bytes, '-') != null;
}

pub struct RuntimeReferences {
    evaluated_idents: BitSet = BitSet{}, idents_behind_eval_variables: BitSet = BitSet{},
    ident_bindings: List<ExprBinding> = List<ExprBinding>{}, ident_binding_runs: List<u32> = List<u32>{},
    initialized_bindings: List<PatBinding> = List<PatBinding>{}, redeclared_commonjs_variables: List<SymCommonJs> = List<SymCommonJs>{},
    dynamic_ident_lookups: List<ExprScope> = List<ExprScope>{}, dynamic_declarator_lookups: List<PatScope> = List<PatScope>{},
    exported_bindings: List<ExportBinding> = List<ExportBinding>{}, entity_root_bindings: List<EntityRootBinding> = List<EntityRootBinding>{},
    jump_targets: List<JumpTarget> = List<JumpTarget>{}, symbols_named_by_exports: BitSet = BitSet{},

    ~init() {
        _.evaluated_idents.~init(); _.idents_behind_eval_variables.~init();
        _.ident_bindings.~init(); _.ident_binding_runs.~init();
        _.initialized_bindings.~init(); _.redeclared_commonjs_variables.~init();
        _.dynamic_ident_lookups.~init(); _.dynamic_declarator_lookups.~init();
        _.exported_bindings.~init(); _.entity_root_bindings.~init();
        _.jump_targets.~init(); _.symbols_named_by_exports.~init();
    }

    fn sortAll(*_) {
        let eb = _.ident_bindings.sliceMut();
        let i: usize = 1;
        while (i < eb.len) : (i += 1) {
            const key = eb[i];
            let j = i;
            while (j > 0 && eb[j - 1].expr > key.expr) : (j -= 1) eb[j] = eb[j - 1];
            eb[j] = key;
        }
        let pb = _.initialized_bindings.sliceMut();
        i = 1;
        while (i < pb.len) : (i += 1) {
            const key = pb[i];
            let j = i;
            while (j > 0 && pb[j - 1].pat > key.pat) : (j -= 1) pb[j] = pb[j - 1];
            pb[j] = key;
        }
    }
}

fn dedupPatBindings(list: *List<PatBinding>) {
    if (list.len_val <= 1) return;
    let items = list.sliceMut();
    let w: usize = 1;
    let r: usize = 1;
    while (r < items.len) : (r += 1) {
        if (items[r].pat != items[w - 1].pat) {
            items[w] = items[r];
            w += 1;
        }
    }
    list.len_val = w;
}

pub struct HirFile {
    exprs: []const ExprNode = [], pats: []const PatNode = [], stmts: []const StmtNode = [],
    jsx: []const JsxNode = [], imports: []const ImportNode = [], import_specs: []const ImportSpecNode = [],
    exports: []const ExportNode = [], export_specs: []const ExportSpecNode = [],
    var_decls: []const VarDeclNode = [], import_equals: []const ImportEqualsNode = [],
    loaded_imports: []const LoadedImportPair = [], global_codes: []const GlobalCodeSpan = [],
    atom_texts: []const []const u8 = [], rare_syntax: u32 = 0, known_eval_limit: u32 = 0xFFFF_FFFF,

    fn isInKnownEvaluation(pos: u32): bool { return pos <= _.known_eval_limit; }
    fn atomBytes(atom: Atom): []const u8 {
        const idx = @as(usize, atom);
        return if (idx < _.atom_texts.len) _.atom_texts[idx] else "";
    }
    fn findNameOfLoadedImport(root: Atom): Atom? {
        for (pair of _.loaded_imports) if (pair.alias_atom == root) return pair.variable_atom;
        return null;
    }
}

pub struct RuntimeScopes {
    appended_bindings: []const AppendedEntry = [],
    hoisted_requires: []const PatScope = [],

    fn findAppended(scope: ScopeId, name: Atom): AppendedEntry? {
        for (entry of _.appended_bindings) if (entry.scope == scope && entry.name == name) return entry;
        return null;
    }
}

pub struct BoundBuilder {
    scopes: []const ScopeRecord = [], tables: []const []const TableEntry = [],
    symbols: []const SymbolRecord = [], entries: []const TableEntry = [],
    expr_parents: []const Parent = [], stmt_parents: []const Parent = [],
    var_stmt: []const StmtId = [], stmt_scope: []const ScopeId = [],
    export_scope: []const ScopeId = [], import_equals_scope: []const ScopeId = [],
    hoisted_vars: []const PatScope = [], type_query_operands: []const ExprId = [],
    pat_symbols: []const SymbolId = [], binding_kinds: []const BindingKind = [],
    parameter_var_copies: []const ParameterVarCopy = [], annex_b_functions: []const AnnexBFunction = [],
    function_flags: []u16 = [], type_only_exprs: []const ExprId = [],
    type_only_scopes: []const ScopeId = [], dynamic_scopes: []const ScopeId = [],
    direct_evals: []const DirectEval = [],
    may_name_own_require: bool = false, may_name_own_path: bool = false,
    depends_on_sloppy_mode: bool = false, import_meta_may_be_modified: bool = false,
    writes_import_meta_path: bool = false, file_uses_arguments: bool = false,

    fn findInTable(table_id: TableId, name: Atom): SymbolId? {
        if (table_id == ID_NONE || @as(usize, table_id) >= _.tables.len) return null;
        for (entry of _.tables[@as(usize, table_id)]) if (entry.name == name) return entry.symbol;
        return null;
    }
    fn parentOfExpr(expr: ExprId): Parent { return if (@as(usize, expr) < _.expr_parents.len) _.expr_parents[@as(usize, expr)] else .None; }
    fn parentOfStmt(stmt: StmtId): Parent { return if (@as(usize, stmt) < _.stmt_parents.len) _.stmt_parents[@as(usize, stmt)] else .None; }
    fn exportedValue(symbol: SymbolId): SymbolId {
        const idx = @as(usize, symbol);
        return if (idx < _.symbols.len && _.symbols[idx].export_symbol != ID_NONE) _.symbols[idx].export_symbol else symbol;
    }
    fn declaredPatternSymbol(pat: PatId): SymbolId { return if (@as(usize, pat) < _.pat_symbols.len) _.pat_symbols[@as(usize, pat)] else ID_NONE; }
    fn hasTypeOnlyExpr(expr: ExprId): bool { for (e of _.type_only_exprs) if (e == expr) return true; return false; }
    fn hasTypeOnlyScope(scope: ScopeId): bool { for (s of _.type_only_scopes) if (s == scope) return true; return false; }
    fn isTypeQueried(expr: ExprId): bool {
        let lo: usize = 0; let hi: usize = _.type_query_operands.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const cur = _.type_query_operands[mid];
            if (cur == expr) return true;
            if (cur < expr) lo = mid + 1 else hi = mid;
        }
        return false;
    }
}

pub struct Lookup {
    hir: HirFile, bound: BoundBuilder, scopes: RuntimeScopes,

    fn localBinding(scope_kind: ScopeKind, name: Atom, local: SymbolId): Binding? {
        if (name == ATOM_ARGUMENTS && scope_kind == .Fn) return Binding{ .Arguments = .File };
        return Binding{ .Symbol = _.bound.exportedValue(local) };
    }
    fn findBinding(start_scope: ScopeId, name: Atom): Binding { return _.find(start_scope, name, 0).binding; }
    fn find(start_scope: ScopeId, name: Atom, pos: u32): Found {
        * = pos;
        let cur = start_scope;
        let dyn_scope: ScopeId = ID_NONE;
        while (cur != ID_NONE && @as(usize, cur) < _.bound.scopes.len) {
            const sc = _.bound.scopes[@as(usize, cur)];
            if (dyn_scope == ID_NONE) {
                for (ds of _.bound.dynamic_scopes) if (ds == cur) { dyn_scope = cur; break; }
            }
            if (local := _.bound.findInTable(sc.locals, name)) {
                if (b := _.localBinding(sc.kind, name, local)) return Found{ binding: b, scope: cur, dynamic_scope: dyn_scope };
            }
            if (app := _.scopes.findAppended(cur, name)) {
                if (b := _.localBinding(sc.kind, name, app.symbol)) return Found{ binding: b, scope: cur, dynamic_scope: dyn_scope };
            }
            cur = sc.parent;
        }
        for (cjs of COMMONJS_VARIABLES) {
            if (cjs.name() == name) return Found{ binding: Binding{ .CommonJs = cjs }, dynamic_scope: dyn_scope };
        }
        return Found{ binding: .Free, dynamic_scope: dyn_scope };
    }
}

pub fn countEntriesInFrontOfRuns(ident_bindings: []const ExprBinding): List<u32> {
    let runs = List<u32>{};
    if (ident_bindings.len == 0) return runs;
    const last_expr = ident_bindings[ident_bindings.len - 1].expr;
    runs.ensureCap(@as(usize, last_expr) / IDENTS_IN_RUN + 2);
    let idx: u32 = 0;
    for (entry of ident_bindings) {
        const bucket = @as(usize, entry.expr) / IDENTS_IN_RUN;
        while (runs.len_val <= bucket) runs.push(idx);
        idx += 1;
    }
    runs.push(@as(u32, @intCast(ident_bindings.len)));
    return runs;
}

pub fn isLoopHead(hir: HirFile, parent: Parent, stmt: StmtId): bool {
    const owner_id = switch (parent) { .Stmt id => id, else => return false };
    const idx = @as(usize, owner_id);
    if (idx >= hir.stmts.len) return false;
    return switch (hir.stmts[idx].kind) { .ForIn l => l.left == stmt, .ForOf l => l.left == stmt, else => false };
}

pub fn findLabeledStmt(hir: HirFile, bound: BoundBuilder, jump: StmtId, label: Atom): StmtId? {
    let parent = bound.parentOfStmt(jump);
    while (true) {
        const stmt = switch (parent) { .Stmt s => s, else => return null };
        if (stmt == ID_NONE || @as(usize, stmt) >= hir.stmts.len) return null;
        switch (hir.stmts[@as(usize, stmt)].kind) {
            .Labeled l => { if (l.label == label) return stmt; },
            else => {},
        }
        parent = bound.parentOfStmt(stmt);
    }
}

pub fn findArgumentsVariables(hir: HirFile, bound: BoundBuilder, scopes: RuntimeScopes): List<PatBinding> {
    let variables = List<PatBinding>{};
    let has_args = false;
    for (entry of bound.entries) if (entry.name == ATOM_ARGUMENTS) { has_args = true; break; }
    if (!has_args) return variables;
    const lookup = Lookup{ hir: hir, bound: bound, scopes: scopes };
    let idx: usize = 0;
    while (idx < bound.scopes.len) : (idx += 1) {
        const scope_id = @as(ScopeId, @intCast(idx));
        const sc = bound.scopes[idx];
        const table_local = bound.findInTable(sc.locals, ATOM_ARGUMENTS);
        const app_local: SymbolId? = if (a := scopes.findAppended(scope_id, ATOM_ARGUMENTS)) a.symbol else null;
        const cands: [2]SymbolId? = [table_local, app_local];
        for (cand of cands) {
            if (local := cand) {
                if (b := lookup.localBinding(sc.kind, ATOM_ARGUMENTS, local)) {
                    const is_args = switch (b) { .Arguments => true, else => false };
                    if (!is_args || @as(usize, local) >= bound.symbols.len) continue;
                    for (decl of bound.symbols[@as(usize, local)].decls) {
                        switch (decl) {
                            .Var pat => variables.push(PatBinding{ pat: pat, binding: b }),
                            .Require pat => variables.push(PatBinding{ pat: pat, binding: b }),
                            else => {},
                        }
                    }
                }
            }
        }
    }
    return variables;
}

pub struct ReferencePass {
    lookup: Lookup, idents: []const IdentScope, options: RuntimeBindOptions,
    references: RuntimeReferences = RuntimeReferences{}, uses_arguments: List<CodeUnit> = List<CodeUnit>{},
    hands_arguments_on: List<FnId> = List<FnId>{}, reads_elements_of_arguments: List<FnId> = List<FnId>{},
    may_read_above_arguments: List<FnId> = List<FnId>{}, mentions_own_name: List<FnId> = List<FnId>{},
    has_direct_eval: List<FnId> = List<FnId>{}, import_meta: ImportMetaUse? = null,

    ~init() {
        _.uses_arguments.~init(); _.hands_arguments_on.~init();
        _.reads_elements_of_arguments.~init(); _.may_read_above_arguments.~init();
        _.mentions_own_name.~init(); _.has_direct_eval.~init();
    }

    fn findNamesTakenOutByBundler(): List<SymbolId> {
        let out = List<SymbolId>{};
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        for (imp of hir.imports) {
            if (imp.spec != ATOM_BUN_BUNDLE || imp.type_only) continue;
            const is_file = switch (bound.parentOfStmt(imp.stmt)) { .File => true, else => false };
            if (!is_file) continue;
            for (spec_id of imp.named) {
                if (@as(usize, spec_id) >= hir.import_specs.len) continue;
                const spec = hir.import_specs[@as(usize, spec_id)];
                if (spec.type_only) continue;
                switch (_.lookup.findBinding(0, spec.local)) {
                    .Symbol sym => out.push(sym),
                    else => {},
                }
            }
        }
        return out;
    }

    fn isUnresolvedJsxName(ident: ExprId, name: Atom): bool {
        const hir = _.lookup.hir;
        if (hir.jsx.len == 0) return false;
        const pe = switch (_.lookup.bound.parentOfExpr(ident)) { .Expr p => p, else => return false };
        if (pe == ID_NONE || @as(usize, pe) >= hir.exprs.len) return false;
        const j = switch (hir.exprs[@as(usize, pe)].kind) { .Jsx id => id, else => return false };
        if (@as(usize, j) >= hir.jsx.len) return false;
        const jsx = hir.jsx[@as(usize, j)];
        return ident == jsx.close_tag || (ident == jsx.tag && isIntrinsicJsxName(hir.atomBytes(name)));
    }

    fn isUnevaluatedIdent(ident: ExprId, scope: ScopeId, name: Atom): bool {
        * = scope;
        return name == ATOM_EMPTY || _.lookup.bound.hasTypeOnlyExpr(ident)
            || _.lookup.bound.isTypeQueried(ident) || _.isUnresolvedJsxName(ident, name);
    }

    fn resolveIdents(*_) {
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        const taken_out = _.findNamesTakenOutByBundler();
        for (item of _.idents) {
            const ident = item.ident;
            const scope = item.scope;
            if (@as(usize, ident) >= hir.exprs.len) continue;
            const name = switch (hir.exprs[@as(usize, ident)].kind) { .Ident n => n, else => continue };
            if (_.isUnevaluatedIdent(ident, scope, name)) continue;
            _.references.evaluated_idents.insert(@as(usize, ident));
            let found = _.lookup.find(scope, name, hir.exprs[@as(usize, ident)].pos);
            switch (found.binding) {
                .Symbol sym => {
                    for (t of taken_out.slice()) {
                        if (t == sym) { found.binding = .Free; found.scope = ID_NONE; break; }
                    }
                },
                else => {},
            }
            _.references.ident_bindings.push(ExprBinding{ expr: ident, binding: found.binding });
            switch (found.binding) {
                .Symbol sym => {
                    const s_idx = @as(usize, sym);
                    if (s_idx < bound.binding_kinds.len && bound.binding_kinds[s_idx] == .FunctionName
                        && s_idx < bound.symbols.len && bound.symbols[s_idx].decls.len > 0) {
                        switch (bound.symbols[s_idx].decls[0]) {
                            .Fn func => {
                                const m = _.mentions_own_name.slice();
                                if (m.len == 0 || m[m.len - 1] != func) _.mentions_own_name.push(func);
                            },
                            else => {},
                        }
                    }
                },
                .Arguments unit => {
                    _.uses_arguments.push(unit);
                    switch (unit) {
                        .Function func => {
                            const is_member = switch (bound.parentOfExpr(ident)) {
                                .Expr pe => @as(usize, pe) < hir.exprs.len && switch (hir.exprs[@as(usize, pe)].kind) { .Member => true, else => false },
                                else => false,
                            };
                            if (!is_member) _.hands_arguments_on.push(func);
                            if (_.options.object_prototype_takes_names) _.may_read_above_arguments.push(func);
                        },
                        else => {},
                    }
                },
                else => {},
            }
            let dyn_scope = found.dynamic_scope;
            if (found.behind_eval) {
                _.references.idents_behind_eval_variables.insert(@as(usize, ident));
                if (dyn_scope == ID_NONE) dyn_scope = found.scope;
            }
            if (dyn_scope != ID_NONE) _.references.dynamic_ident_lookups.push(ExprScope{ expr: ident, scope: dyn_scope });
        }
        _.references.sortAll();
    }

    fn declaredVarSymbol(pat: PatId): SymbolId {
        const sym = _.lookup.bound.declaredPatternSymbol(pat);
        return if (sym == ID_NONE) ID_NONE else _.lookup.bound.exportedValue(sym);
    }

    fn resolveHoistedVars(*_) {
        const hir = _.lookup.hir;
        const lists: [2][]const PatScope = [_.lookup.bound.hoisted_vars, _.lookup.scopes.hoisted_requires];
        for (list of lists) {
            for (ps of list) {
                if (@as(usize, ps.pat) >= hir.pats.len) continue;
                const name = switch (hir.pats[@as(usize, ps.pat)].kind) { .Ident n => n, else => continue };
                const binding = _.lookup.findBinding(ps.scope, name);
                const expected = Binding{ .Symbol = _.declaredVarSymbol(ps.pat) };
                if (!binding.eql(expected)) _.references.initialized_bindings.push(PatBinding{ pat: ps.pat, binding: binding });
            }
        }
    }

    fn resolveVarsOfScripts(*_) {
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        let has_script = false;
        for (gc of hir.global_codes) if (gc.kind == .Script) { has_script = true; break; }
        if (!has_script) return;
        let idx: usize = 0;
        while (idx < hir.var_decls.len) : (idx += 1) {
            const decl = hir.var_decls[idx];
            if (idx >= bound.var_stmt.len) continue;
            const stmt = bound.var_stmt[idx];
            if (decl.kind != .Var || stmt == ID_NONE || !hir.isInKnownEvaluation(decl.pos)) continue;
            if (@as(usize, stmt) >= bound.stmt_scope.len || @as(usize, decl.pat) >= hir.pats.len) continue;
            const scope = bound.stmt_scope[@as(usize, stmt)];
            switch (hir.pats[@as(usize, decl.pat)].kind) {
                .Ident name => {
                    if (_.lookup.findBinding(scope, name).eql(.Free)) {
                        _.references.initialized_bindings.push(PatBinding{ pat: decl.pat, binding: .Free });
                    }
                },
                else => {},
            }
        }
    }

    fn findRedeclaredCommonjsVariables(*_) {
        const bound = _.lookup.bound;
        if (bound.scopes.len == 0) return;
        const file_scope = bound.scopes[0];
        for (variable of COMMONJS_VARIABLES) {
            const atom = variable.name();
            if (local := bound.findInTable(file_scope.locals, atom)) {
                const s_idx = @as(usize, local);
                if (s_idx < bound.symbols.len && bound.symbols[s_idx].is_var) {
                    _.references.redeclared_commonjs_variables.push(SymCommonJs{ symbol: bound.exportedValue(local), variable: variable });
                    continue;
                }
            }
            if (app := _.lookup.scopes.findAppended(0, atom)) {
                if (app.decl_kind == .Var) {
                    _.references.redeclared_commonjs_variables.push(SymCommonJs{ symbol: app.symbol, variable: variable });
                }
            }
        }
    }

    fn collectDynamicDeclarators(*_) {
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        if (bound.dynamic_scopes.len == 0) return;
        let idx: usize = 0;
        while (idx < hir.var_decls.len) : (idx += 1) {
            const decl = hir.var_decls[idx];
            if (idx >= bound.var_stmt.len) continue;
            const stmt = bound.var_stmt[idx];
            if (decl.kind != .Var || stmt == ID_NONE) continue;
            const parent = bound.parentOfStmt(stmt);
            const is_none = switch (parent) { .None => true, else => false };
            if (is_none || (!decl.has_init && !isLoopHead(hir, parent, stmt))) continue;
            if (@as(usize, stmt) >= bound.stmt_scope.len || @as(usize, decl.pat) >= hir.pats.len) continue;
            const scope = bound.stmt_scope[@as(usize, stmt)];
            switch (hir.pats[@as(usize, decl.pat)].kind) {
                .Ident name => {
                    const found = _.lookup.find(scope, name, hir.pats[@as(usize, decl.pat)].pos);
                    if (found.dynamic_scope != ID_NONE) {
                        _.references.dynamic_declarator_lookups.push(PatScope{ pat: decl.pat, scope: found.dynamic_scope });
                    }
                },
                else => {},
            }
        }
    }

    fn resolveExports(*_) {
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        let idx: usize = 0;
        while (idx < hir.exports.len) : (idx += 1) {
            if (idx >= bound.export_scope.len) continue;
            const scope = bound.export_scope[idx];
            const exp = hir.exports[idx];
            if (exp.has_module_specifier || exp.type_only || scope == ID_NONE || bound.hasTypeOnlyScope(scope)) continue;
            for (spec_id of exp.items) {
                if (@as(usize, spec_id) >= hir.export_specs.len) continue;
                const spec = hir.export_specs[@as(usize, spec_id)];
                if (spec.type_only) continue;
                _.references.exported_bindings.push(ExportBinding{ spec: spec_id, binding: _.lookup.findBinding(scope, spec.local) });
            }
        }
    }

    fn resolveEntityRoots(*_) {
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        let idx: usize = 0;
        while (idx < hir.import_equals.len) : (idx += 1) {
            const imp = hir.import_equals[idx];
            if (imp.is_require || idx >= bound.import_equals_scope.len) continue;
            const scope = bound.import_equals_scope[idx];
            if ((imp.flags & (FLAG_TYPE_ONLY | FLAG_AMBIENT)) != 0 || scope == ID_NONE || bound.hasTypeOnlyScope(scope)) continue;
            if (imp.root_atom == ATOM_EMPTY) continue;
            let binding = _.lookup.findBinding(scope, imp.root_atom);
            if (binding.eql(.Free)) {
                if (loaded := hir.findNameOfLoadedImport(imp.root_atom)) binding = _.lookup.findBinding(scope, loaded);
            }
            _.references.entity_root_bindings.push(EntityRootBinding{ id: @as(ImportEqualsId, @intCast(idx)), binding: binding });
        }
    }

    fn collectJumpTargets(*_) {
        const hir = _.lookup.hir;
        const bound = _.lookup.bound;
        if ((hir.rare_syntax & RARE_ODD_JUMP) == 0) return;
        let idx: usize = 0;
        while (idx < hir.stmts.len) : (idx += 1) {
            const label = switch (hir.stmts[idx].kind) { .Break l => l, .Continue l => l, else => continue };
            const jump = @as(StmtId, @intCast(idx));
            const is_none = switch (bound.parentOfStmt(jump)) { .None => true, else => false };
            if (label == ATOM_EMPTY || is_none) continue;
            if (target := findLabeledStmt(hir, bound, jump, label)) {
                _.references.jump_targets.push(JumpTarget{ jump: jump, target: target });
            }
        }
    }

    fn finishResults(*_) {
        _.references.sortAll();
        _.references.ident_binding_runs.~init();
        _.references.ident_binding_runs = countEntriesInFrontOfRuns(_.references.ident_bindings.slice());
        dedupPatBindings(*_.references.initialized_bindings);
        for (eb of _.references.exported_bindings.slice()) {
            switch (eb.binding) { .Symbol sym => _.references.symbols_named_by_exports.insert(@as(usize, sym)), else => {} }
        }
        for (er of _.references.entity_root_bindings.slice()) {
            switch (er.binding) { .Symbol sym => _.references.symbols_named_by_exports.insert(@as(usize, sym)), else => {} }
        }
    }
}

fn namesRequireOrOwnPath(b: Binding): bool {
    return switch (b) { .CommonJs c => c == .Require || c == .Module || c == .Filename || c == .Dirname, else => false };
}

fn namesOwnPath(b: Binding): bool {
    return switch (b) { .CommonJs c => c == .Filename || c == .Dirname, else => false };
}

pub fn computeReferences(hir: HirFile, bound: *BoundBuilder, idents: []const IdentScope, scopes: RuntimeScopes, options: RuntimeBindOptions): RuntimeReferences {
    const args_vars = findArgumentsVariables(hir, bound, scopes);
    for (entry of args_vars.slice()) {
        switch (entry.binding) {
            .Arguments unit => switch (unit) {
                .Function f => { if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_HAS_ARGUMENTS_VARIABLE; } },
                else => {},
            },
            else => {},
        }
    }
    for (copy of bound.parameter_var_copies) {
        if (copy.parameter == ID_NONE && @as(usize, copy.function) < bound.function_flags.len) {
            bound.function_flags[@as(usize, copy.function)] |= FN_FLAG_HAS_ARGUMENTS_VARIABLE | FN_FLAG_USES_ARGUMENTS | FN_FLAG_HANDS_ARGUMENTS_ON;
        }
    }
    let has_sloppy_eval = false;
    for (ev of bound.direct_evals) if (ev.is_sloppy) { has_sloppy_eval = true; break; }

    const lookup = Lookup{ hir: hir, bound: bound, scopes: scopes };
    let pass = ReferencePass{ lookup: lookup, idents: idents, options: options };
    pass.resolveIdents();
    pass.resolveHoistedVars();
    pass.resolveVarsOfScripts();
    for (av of args_vars.slice()) pass.references.initialized_bindings.push(av);
    pass.findRedeclaredCommonjsVariables();
    pass.collectDynamicDeclarators();
    pass.resolveExports();
    pass.resolveEntityRoots();
    pass.collectJumpTargets();
    pass.finishResults();

    let has_req = pass.import_meta != null;
    if (!has_req) for (ib of pass.references.ident_bindings.slice()) if (namesRequireOrOwnPath(ib.binding)) { has_req = true; break; }
    if (!has_req) for (rc of pass.references.redeclared_commonjs_variables.slice()) if (rc.variable == .Require || rc.variable == .Module) { has_req = true; break; }
    bound.may_name_own_require = has_req;

    let has_path = pass.import_meta != null;
    if (!has_path) for (ib of pass.references.ident_bindings.slice()) if (namesOwnPath(ib.binding)) { has_path = true; break; }
    bound.may_name_own_path = has_path;
    bound.depends_on_sloppy_mode = bound.depends_on_sloppy_mode || has_sloppy_eval;
    if (im := pass.import_meta) {
        bound.import_meta_may_be_modified = im.may_be_modified;
        bound.writes_import_meta_path = im.has_path_written;
    }

    for (ab of bound.annex_b_functions) {
        if (unit := ab.arguments_of) {
            switch (unit) {
                .Function f => { if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_HANDS_ARGUMENTS_ON | FN_FLAG_USES_ARGUMENTS; } },
                .File => bound.file_uses_arguments = true,
                .FieldInitializer => {},
            }
        }
    }
    for (unit of pass.uses_arguments.slice()) {
        switch (unit) {
            .File => bound.file_uses_arguments = true,
            .Function f => { if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_USES_ARGUMENTS; } },
            .FieldInitializer => {},
        }
    }
    for (f of pass.hands_arguments_on.slice()) if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_HANDS_ARGUMENTS_ON; }
    for (f of pass.reads_elements_of_arguments.slice()) if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_READS_ELEMENTS_OF_ARGUMENTS; }
    for (f of pass.may_read_above_arguments.slice()) if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_MAY_READ_ABOVE_ARGUMENTS; }
    for (f of pass.mentions_own_name.slice()) if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_MENTIONS_OWN_NAME; }
    for (f of pass.has_direct_eval.slice()) if (@as(usize, f) < bound.function_flags.len) { bound.function_flags[@as(usize, f)] |= FN_FLAG_HAS_DIRECT_EVAL; }

    return move pass.references;
}
