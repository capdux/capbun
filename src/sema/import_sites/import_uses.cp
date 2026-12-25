// Source: bun-v1.5.0 src/sema/import_sites/import_uses.rs | Eco: standalone
//! Tracks which imported value symbols are used, read live, or referenced only in dead code.

pub type Atom = u32; pub type ExprId = u32; pub type ImportId = u32; pub type ImportEqualsId = u32;
pub type ExportSpecId = u32; pub type SymbolId = u32; pub type StmtId = u32; pub type ModuleId = u32;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const ATOM_EVAL: Atom = 1;
pub const FLAG_TYPE_ONLY: u32 = 1 << 0; pub const FLAG_AMBIENT: u32 = 1 << 1;
pub const FLAG_EXPORT: u32 = 1 << 2; pub const FLAG_REPLACED_BODY: u32 = 1 << 3;

pub union(enum) Binding { Symbol: SymbolId, Other: void }
pub union(enum) Parent { None: void, File: void, Module: ModuleId, Other: void }
pub union(enum) Decl { ImportEquals: ImportEqualsId, Other: void }
pub union(enum) ExprKind { Ident: Atom, Dot: ExprId, Other: void }
pub union(enum) PatKind { Ident: Atom, Other: void }
pub union(enum) TypeNodeKind { Typeof: ExprId, Other: void }
pub union(enum) NodeData { Expr: ExprId, Other: void }
pub enum ImplicitRefKind: u8 { JsxFactory, JsxFragment, DefinedPath, DecoratorMetadata }
pub enum AliasEvaluation: u8 { Never, WhenUsed, Always }

pub struct ExprInfo { kind: ExprKind = .Other, pos: u32 = 0 }
pub struct ImportInfo { type_only: bool = false, has_namespace: bool = false }
pub struct ImportEqualsInfo { flags: u32 = 0, stmt: StmtId = 0 }
pub struct ExportInfo { type_only: bool = false, has_module_specifier: bool = false, items: []const ExportSpecId = [] }
pub struct FnInfo { name: Atom = 0, flags: u32 = 0 }
pub struct ImplicitRef { binding: Binding = .Other, kind: ImplicitRefKind = .DecoratorMetadata, node: NodeData = .Other }

pub struct PositionSet {
    ptr: ([*]u64!)? = null,
    words_len: usize = 0,
    static fn init(count: usize): PositionSet {
        const words = (count + 63) / 64;
        if (words == 0) return PositionSet{};
        unsafe {
            const mem = std.heap.c_allocator.alloc(u64, words) catch @panic("OOM");
            @memset(mem, 0);
            return PositionSet{ ptr: mem.ptr, words_len: mem.len };
        }
    }
    fn contains(idx: usize): bool {
        const w = idx / 64;
        if (w >= _.words_len) return false;
        if (p := _.ptr) { const sh: u6 = @intCast(idx % 64); return unsafe { ((p[w] >> sh) & 1) != 0 }; }
        return false;
    }
    fn insert(*_, idx: usize) {
        const w = idx / 64;
        if (w >= _.words_len || _.ptr == null) return;
        const sh: u6 = @intCast(idx % 64);
        unsafe { let p = _.ptr.?; p[w] |= (@as(u64, 1) << sh); }
    }
    fn hasAny(): bool {
        if (p := _.ptr) {
            let i: usize = 0;
            while (i < _.words_len) : (i += 1) { if (unsafe { p[i] != 0 }) return true; }
        }
        return false;
    }
    fn bitCap(): usize { return _.words_len * 64; }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.words_len]); } _.ptr = null; _.words_len = 0; }
}

pub struct IdList {
    ptr: ([*]u32!)? = null,
    len_val: usize = 0,
    cap_val: usize = 0,
    fn slice(): []const u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn sliceMut(*_): []u32 { if (p := _.ptr) return unsafe { p[0.._.len_val] }; let e: [0]u32 = undefined; return e[0..0]; }
    fn push(*_, item: u32) {
        if (_.len_val == _.cap_val) {
            const nc: usize = if (_.cap_val == 0) 8 else _.cap_val * 2;
            unsafe {
                const mem = if (p := _.ptr) std.heap.c_allocator.realloc(p[0.._.cap_val], nc) catch @panic("OOM")
                else std.heap.c_allocator.alloc(u32, nc) catch @panic("OOM");
                _.ptr = mem.ptr; _.cap_val = mem.len;
            }
        }
        unsafe { if (_.ptr != null) { let p = _.ptr.?; p[_.len_val] = item; } }
        _.len_val += 1;
    }
    fn pop(*_): u32? {
        if (_.len_val == 0) return null;
        _.len_val -= 1;
        if (p := _.ptr) return unsafe { p[_.len_val] };
        return null;
    }
    ~init() { unsafe { if (p := _.ptr) std.heap.c_allocator.free(p[0.._.cap_val]); } _.ptr = null; _.len_val = 0; _.cap_val = 0; }
}

pub struct ImportUses {
    is_import: PositionSet,
    used_live: PositionSet,
    used_anywhere: PositionSet,
    read_live: PositionSet,
    static fn init(symbol_count: usize): ImportUses {
        return ImportUses{
            is_import: PositionSet.init(symbol_count), used_live: PositionSet.init(symbol_count),
            used_anywhere: PositionSet.init(symbol_count), read_live: PositionSet.init(symbol_count),
        };
    }
    fn addUse(*_, symbol: SymbolId, is_live: bool) {
        if (symbol == SYMBOL_NONE || !_.is_import.contains(symbol)) return;
        _.used_anywhere.insert(symbol);
        if (is_live) _.used_live.insert(symbol);
    }
    fn diffSets(inc: PositionSet, exc: PositionSet): IdList {
        let out = IdList{};
        let i: usize = 0;
        while (i < inc.bitCap()) : (i += 1) { if (inc.contains(i) && !exc.contains(i)) out.push(@intCast(i)); }
        return out;
    }
    fn unusedSymbols(): IdList { return _.diffSets(_.is_import, _.used_live); }
    fn symbolsUsedWithoutARead(): IdList { return _.diffSets(_.used_live, _.read_live); }
    fn symbolsUsedOnlyInDeadCode(): IdList { return _.diffSets(_.used_anywhere, _.used_live); }
}

pub struct ImportUsesCtx {
    ctx: *!? = null, symbol_count: usize = 0,
    exprs: []const ExprInfo = [], imports: []const ImportInfo = [],
    import_equals: []const ImportEqualsInfo = [], exports: []const ExportInfo = [],
    fns: []const FnInfo = [], class_names: []const Atom = [],
    pats: []const PatKind = [], types: []const TypeNodeKind = [], implicit_refs: []const ImplicitRef = [],
    value_import_symbols: *const fn (*!?, ImportId) []const SymbolId,
    declared_symbol: *const fn (*!?, Decl) SymbolId,
    parent_of_stmt: *const fn (*!?, StmtId) Parent,
    parent_of_expr: *const fn (*!?, ExprId) Parent,
    makes_namespace_object: *const fn (*!?, ModuleId) bool,
    entity_root_binding: *const fn (*!?, ImportEqualsId) Binding,
    symbol_decls: *const fn (*!?, SymbolId) []const Decl,
    symbol_name: *const fn (*!?, SymbolId) Atom,
    is_evaluated_ident: *const fn (*!?, ExprId) bool,
    is_in_known_eval: *const fn (*!?, u32) bool,
    binding_of_expr: *const fn (*!?, ExprId) Binding,
    is_dead_expr: *const fn (*!?, ExprId) bool,
    is_export_spec_type_only: *const fn (*!?, ExportSpecId) bool,
    exported_binding: *const fn (*!?, ExportSpecId) Binding,
}

pub fn namesEval(e: ExprInfo): bool {
    return switch (e.kind) { .Ident name => name == ATOM_EVAL, else => false };
}

pub fn findImportsOfUnusedNames(c: ImportUsesCtx): IdList {
    for (e of c.exprs) { if (namesEval(e)) return IdList{}; }
    const uses = computeImportUses(c);
    let out = IdList{};
    let idx: usize = 0;
    while (idx < c.imports.len) : (idx += 1) {
        const imp_id: ImportId = @intCast(idx);
        const imp = c.imports[idx];
        if (imp.type_only || imp.has_namespace) continue;
        const syms = c.value_import_symbols(c.ctx, imp_id);
        if (syms.len == 0) continue;
        let all_unused = true;
        for (sym of syms) {
            if (uses.used_anywhere.contains(sym)) { all_unused = false; break; }
        }
        if (all_unused) out.push(imp_id);
    }
    return out;
}

fn findImportSymbols(c: ImportUsesCtx, is_import: *PositionSet) {
    let idx: usize = 0;
    while (idx < c.imports.len) : (idx += 1) {
        if (!c.imports[idx].type_only) {
            for (sym of c.value_import_symbols(c.ctx, @intCast(idx))) is_import.insert(sym);
        }
    }
    idx = 0;
    while (idx < c.import_equals.len) : (idx += 1) {
        const sym = c.declared_symbol(c.ctx, Decl{ ImportEquals: @intCast(idx) });
        if (sym != SYMBOL_NONE && (c.import_equals[idx].flags & FLAG_TYPE_ONLY) == 0) is_import.insert(sym);
    }
}

fn aliasEvaluation(c: ImportUsesCtx, alias: ImportEqualsId): AliasEvaluation {
    const imp = c.import_equals[alias];
    if ((imp.flags & (FLAG_TYPE_ONLY | FLAG_AMBIENT)) != 0) return .Never;
    return switch (c.parent_of_stmt(c.ctx, imp.stmt)) {
        .None => .Never,
        .File => if ((imp.flags & FLAG_EXPORT) == 0) .WhenUsed else .Always,
        .Module ns => if (c.makes_namespace_object(c.ctx, ns)) .Always else .Never,
        .Other => .Always,
    };
}

fn addEntityRootUses(c: ImportUsesCtx, uses: *ImportUses) {
    let live_aliases = IdList{};
    let idx: usize = 0;
    while (idx < c.import_equals.len) : (idx += 1) {
        const alias: ImportEqualsId = @intCast(idx);
        const sym = c.declared_symbol(c.ctx, Decl{ ImportEquals: alias });
        const eval_kind = aliasEvaluation(c, alias);
        if (eval_kind == .Never) continue;
        const is_live = if (eval_kind == .Always) true else (sym == SYMBOL_NONE || uses.used_live.contains(sym));
        if (is_live) uses.addUse(sym, true);
        const root = switch (c.entity_root_binding(c.ctx, alias)) { .Symbol s => s, .Other => continue };
        uses.addUse(root, false);
        if (is_live) live_aliases.push(alias);
    }
    while (alias := live_aliases.pop()) {
        const root = switch (c.entity_root_binding(c.ctx, alias)) { .Symbol s => s, .Other => continue };
        if (!uses.is_import.contains(root) || uses.used_live.contains(root)) continue;
        uses.addUse(root, true);
        for (d of c.symbol_decls(c.ctx, root)) {
            switch (d) { .ImportEquals newly_live => live_aliases.push(newly_live), .Other => {} }
        }
    }
}

fn binSearchU32(sorted: []const u32, target: u32): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid] == target) return true;
        if (sorted[mid] < target) lo = mid + 1 else hi = mid;
    }
    return false;
}

fn addUsesInReplacedBodies(c: ImportUsesCtx, uses: *ImportUses) {
    let has_replaced = false;
    for (f of c.fns) { if ((f.flags & FLAG_REPLACED_BODY) != 0) { has_replaced = true; break; } }
    if (!has_replaced) return;
    let map = std.AutoHashMap(Atom, SymbolId).init(std.heap.c_allocator);
    defer map.deinit();
    let idx: usize = 0;
    while (idx < uses.is_import.bitCap()) : (idx += 1) {
        if (uses.is_import.contains(idx) && !uses.used_anywhere.contains(idx)) {
            const sym: SymbolId = @intCast(idx);
            map.put(c.symbol_name(c.ctx, sym), sym) catch @panic("OOM");
        }
    }
    for (p of c.pats) { switch (p) { .Ident name => { * = map.remove(name); }, .Other => {} } }
    for (f of c.fns) * = map.remove(f.name);
    for (cn of c.class_names) * = map.remove(cn);
    let type_ops = IdList{};
    for (tn of c.types) {
        switch (tn) {
            .Typeof expr_id => {
                let op = expr_id;
                while (true) {
                    switch (c.exprs[op].kind) { .Dot obj => op = obj, else => break }
                }
                type_ops.push(op);
            },
            .Other => {},
        }
    }
    std.mem.sort(u32, type_ops.sliceMut(), {}, std.sort.asc(u32));
    const sorted_ops = type_ops.slice();
    idx = 0;
    while (idx < c.exprs.len) : (idx += 1) {
        const e: ExprId = @intCast(idx);
        switch (c.exprs[idx].kind) {
            .Ident name => {
                if (sym := map.get(name)) {
                    const is_orphan = switch (c.parent_of_expr(c.ctx, e)) { .None => true, else => false };
                    if (is_orphan && !binSearchU32(sorted_ops, e)) uses.addUse(sym, false);
                }
            },
            else => {},
        }
    }
}

pub fn computeImportUses(c: ImportUsesCtx): ImportUses {
    let uses = ImportUses.init(c.symbol_count);
    findImportSymbols(c, &uses.is_import);
    if (!uses.is_import.hasAny()) return uses;
    let idx: usize = 0;
    while (idx < c.exprs.len) : (idx += 1) {
        const e: ExprId = @intCast(idx);
        if (c.is_evaluated_ident(c.ctx, e) && !c.is_in_known_eval(c.ctx, c.exprs[idx].pos)) {
            switch (c.binding_of_expr(c.ctx, e)) {
                .Symbol sym => {
                    const is_live = !c.is_dead_expr(c.ctx, e);
                    uses.addUse(sym, is_live);
                    if (is_live) uses.read_live.insert(sym);
                },
                .Other => {},
            }
        }
    }
    addUsesInReplacedBodies(c, &uses);
    for (exp of c.exports) {
        if (exp.type_only || exp.has_module_specifier) continue;
        for (spec of exp.items) {
            if (!c.is_export_spec_type_only(c.ctx, spec)) {
                switch (c.exported_binding(c.ctx, spec)) { .Symbol sym => uses.addUse(sym, true), .Other => {} }
            }
        }
    }
    for (iref of c.implicit_refs) {
        const sym = switch (iref.binding) { .Symbol s => s, .Other => continue };
        const is_live = switch (iref.kind) {
            .DecoratorMetadata => true,
            else => switch (iref.node) { .Expr e => !c.is_dead_expr(c.ctx, e), .Other => true },
        };
        uses.addUse(sym, is_live);
    }
    addEntityRootUses(c, &uses);
    return uses;
}
