// Source: bun-v1.5.0 src/sema/import_sites/touched_exports.rs | Eco: standalone
//! Determines whether import sites touch specific exports or reach modules dynamically.

pub type Atom = u32; pub type ExprId = u32; pub type StmtId = u32; pub type FnId = u32;
pub type VarDeclId = u32; pub type PatId = u32; pub type ImportId = u32; pub type SymbolId = u32;
pub const ATOM_ARGUMENTS: Atom = 1; pub const ATOM_EXPORTS: Atom = 2; pub const ATOM_DEFAULT: Atom = 3;

pub enum BinOp: u8 { And, EqEq, NotEq, EqEqEq, NotEqEq, Instanceof, Other }
pub enum UnOp: u8 { Not, Typeof, Other }
pub enum FnKind: u8 { Arrow, Other }
pub enum CommonJsVar: u8 { Module, Require }
pub union(enum) Binding { Symbol: SymbolId, Free: void, Other: void }
pub union(enum) Parent { Expr: ExprId, Stmt: StmtId, VarInit: VarDeclId, Other: void }
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Other: void }
pub union(enum) PropKey { Name: Atom, Other: void }
pub union(enum) MemberKey { Name: Atom, Other: void }
pub union(enum) StmtKind { With: void, Expr: void, Other: void }

pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct MemberAccess { of: ExprId, key: MemberKey }
pub struct ObjPatProp { is_rest: bool, key: PropKey }
pub struct NamedImport { imported: Atom }
pub struct ImportInfo { type_only: bool, has_default: bool, has_namespace: bool, named: []const NamedImport }

pub union(enum) ExprKind { Ident: Atom, Binary: BinaryInfo, Unary: UnOp, CallLike: ExprId, Other: void }
pub union(enum) PatKind { Ident: void, Object: []const ObjPatProp, Other: void }
pub union(enum) ImportSiteKind {
    Require: ExprId, ImportMetaRequire: ExprId, Import: ImportId,
    RequireResolve: ExprId, ImportMetaResolve: ExprId, Other: void,
}
pub struct SpanRange { pos: u32, end: u32 }
pub struct ExprInfo { kind: ExprKind = .Other, pos: u32 = 0, end: u32 = 0 }
pub struct FnInfo { kind: FnKind = .Other, owner: FnOwner = .Other }

pub struct SymbolTrail {
    inline_buf: [4]SymbolId = [0, 0, 0, 0],
    len_val: usize = 0,
    heap_ptr: ([*]SymbolId!)? = null,
    heap_cap: usize = 0,
    fn contains(sym: SymbolId): bool {
        let i: usize = 0;
        while (i < _.len_val) : (i += 1) {
            let cur = _.inline_buf[i];
            if (p := _.heap_ptr) cur = unsafe { p[i] };
            if (cur == sym) return true;
        }
        return false;
    }
    fn push(*_, sym: SymbolId) {
        if (_.heap_ptr == null && _.len_val < 4) { _.inline_buf[_.len_val] = sym; _.len_val += 1; return; }
        if (_.heap_ptr == null) {
            unsafe {
                const mem = std.heap.c_allocator.alloc(SymbolId, 8) catch @panic("OOM");
                @memcpy(mem[0..4], _.inline_buf[0..4]);
                _.heap_ptr = mem.ptr; _.heap_cap = mem.len;
            }
        } else if (_.len_val == _.heap_cap) {
            unsafe {
                const mem = std.heap.c_allocator.realloc(_.heap_ptr.?[0.._.heap_cap], _.heap_cap * 2) catch @panic("OOM");
                _.heap_ptr = mem.ptr; _.heap_cap = mem.len;
            }
        }
        unsafe { _.heap_ptr.?[_.len_val] = sym; }
        _.len_val += 1;
    }
    ~init() { unsafe { if (p := _.heap_ptr) std.heap.c_allocator.free(p[0.._.heap_cap]); } _.heap_ptr = null; _.heap_cap = 0; _.len_val = 0; }
}

pub struct TouchedExportsCtx {
    ctx: *!? = null,
    exprs: []const ExprInfo = [],
    stmts: []const StmtKind = [],
    stmt_spans: []const SpanRange = [],
    fns: []const FnInfo = [],
    imports: []const ImportInfo = [],
    parent_of_expr: *const fn (*!?, ExprId) Parent,
    binding_of_expr: *const fn (*!?, ExprId) Binding,
    member_key: *const fn (*!?, ExprId) MemberAccess?,
    var_decl_pat: *const fn (*!?, VarDeclId) PatId,
    pat_kind: *const fn (*!?, PatId) PatKind,
    atom_bytes: *const fn (*!?, Atom) []const u8,
    is_free_commonjs: *const fn (*!?, ExprId, CommonJsVar) bool,
    has_type_assertion: *const fn (*!?, ExprId) bool,
    initialized_binding: *const fn (*!?, PatId) Binding,
    is_stable_binding: *const fn (*!?, SymbolId) bool,
    is_exported: *const fn (*!?, SymbolId) bool,
    is_visible_to_eval: *const fn (*!?, SymbolId) bool,
    may_change_or_hand_on: *const fn ([]const u8) bool,
}

fn eqBytes(a: []const u8, b: []const u8): bool { return std.mem.eql(u8, a, b); }

pub fn isOnlyTested(c: TouchedExportsCtx, e: ExprId): bool {
    const above = switch (c.parent_of_expr(c.ctx, e)) { .Expr id => id, else => return false };
    return switch (c.exprs[above].kind) {
        .Binary bin => switch (bin.op) {
            .And => bin.left == e,
            .EqEq, .NotEq, .EqEqEq, .NotEqEq => true,
            else => false,
        },
        .Unary op => op == .Not || op == .Typeof,
        else => false,
    };
}

pub fn standsInFunctionWithArguments(c: TouchedExportsCtx, e: ExprId): bool {
    const is_declared = switch (c.binding_of_expr(c.ctx, e)) { .Symbol _ => true, else => false };
    if (is_declared) return true;
    const e_pos = c.exprs[e].pos;
    for (f of c.fns) {
        if (f.kind == .Arrow) continue;
        switch (f.owner) {
            .Expr w => { if (e_pos >= c.exprs[w].pos && e_pos < c.exprs[w].end) return true; },
            .Stmt d => { if (e_pos >= c.stmt_spans[d].pos && e_pos < c.stmt_spans[d].end) return true; },
            .Other => {},
        }
    }
    return false;
}

fn leadsOnOffModule(m: []const u8): bool {
    return eqBytes(m, "parent") || eqBytes(m, "children") || eqBytes(m, "require") ||
        eqBytes(m, "constructor") || eqBytes(m, "__proto__");
}

fn leadsOnOffProcess(m: []const u8): bool {
    return eqBytes(m, "mainModule") || eqBytes(m, "binding") || eqBytes(m, "_linkedBinding") ||
        eqBytes(m, "getBuiltinModule") || eqBytes(m, "constructor") || eqBytes(m, "__proto__");
}

fn leadsOnOffGlobalObject(m: []const u8): bool {
    return eqBytes(m, "process") || eqBytes(m, "eval") || eqBytes(m, "Function") ||
        eqBytes(m, "globalThis") || eqBytes(m, "global") || eqBytes(m, "self") || eqBytes(m, "window") ||
        eqBytes(m, "require") || eqBytes(m, "module") || eqBytes(m, "constructor") || eqBytes(m, "__proto__");
}

fn leadsOnOffAnything(m: []const u8): bool {
    return eqBytes(m, "mainModule") || eqBytes(m, "_cache") || eqBytes(m, "_load");
}

fn requireNonResolve(m: []const u8): bool { return !eqBytes(m, "resolve"); }

pub fn isModuleThatReachesModules(name: []const u8): bool {
    const stripped = if (std.mem.startsWith(u8, name, "node:")) name[5..] else name;
    return eqBytes(stripped, "module") || eqBytes(stripped, "process") ||
        eqBytes(stripped, "vm") || eqBytes(stripped, "repl") || eqBytes(stripped, "inspector");
}

fn isCallee(c: TouchedExportsCtx, e: ExprId): bool {
    const user = switch (c.parent_of_expr(c.ctx, e)) { .Expr id => id, else => return false };
    return switch (c.exprs[user].kind) { .CallLike callee => callee == e, else => false };
}

fn readsMembersThatLeadNowhere(c: TouchedExportsCtx, e: ExprId, leads_on: *const fn ([]const u8) bool): bool {
    return switch (c.parent_of_expr(c.ctx, e)) {
        .Expr above => {
            if (ma := c.member_key(c.ctx, above)) {
                if (ma.of == e) {
                    switch (ma.key) {
                        .Name read => return !leads_on(c.atom_bytes(c.ctx, read)) || isOnlyTested(c, above),
                        .Other => {},
                    }
                }
            }
            return isOnlyTested(c, e);
        },
        .VarInit decl => switch (c.pat_kind(c.ctx, c.var_decl_pat(c.ctx, decl))) {
            .Object props => {
                for (prop of props) {
                    if (prop.is_rest) return false;
                    switch (prop.key) {
                        .Name read => { if (leads_on(c.atom_bytes(c.ctx, read))) return false; },
                        .Other => return false,
                    }
                }
                return true;
            },
            else => false,
        },
        else => false,
    };
}

fn isMentionedHarmlessly(c: TouchedExportsCtx, e: ExprId, name: Atom): bool {
    if (c.is_free_commonjs(c.ctx, e, .Module)) return readsMembersThatLeadNowhere(c, e, leadsOnOffModule);
    if (c.is_free_commonjs(c.ctx, e, .Require)) {
        return isCallee(c, e) || readsMembersThatLeadNowhere(c, e, requireNonResolve);
    }
    if (name == ATOM_ARGUMENTS) return standsInFunctionWithArguments(c, e);
    const is_free = switch (c.binding_of_expr(c.ctx, e)) { .Free => true, else => false };
    if (!is_free) return true;
    const text = c.atom_bytes(c.ctx, name);
    if (eqBytes(text, "process")) return readsMembersThatLeadNowhere(c, e, leadsOnOffProcess);
    if (eqBytes(text, "globalThis") || eqBytes(text, "global") || eqBytes(text, "self") || eqBytes(text, "window")) {
        return readsMembersThatLeadNowhere(c, e, leadsOnOffGlobalObject);
    }
    if (eqBytes(text, "eval") || eqBytes(text, "Function")) {
        if (isOnlyTested(c, e)) return true;
        return switch (c.parent_of_expr(c.ctx, e)) {
            .Expr above => switch (c.exprs[above].kind) {
                .Binary bin => bin.op == .Instanceof && bin.right == e,
                else => false,
            },
            else => false,
        };
    }
    return true;
}

pub fn reachesModulesUnnamed(c: TouchedExportsCtx): bool {
    for (st of c.stmts) {
        if (switch (st) { .With => true, else => false }) return true;
    }
    let idx: usize = 0;
    while (idx < c.exprs.len) : (idx += 1) {
        const e: ExprId = @intCast(idx);
        switch (c.exprs[idx].kind) {
            .Ident name => { if (!isMentionedHarmlessly(c, e, name)) return true; },
            else => {
                if (ma := c.member_key(c.ctx, e)) {
                    switch (ma.key) {
                        .Name read => {
                            const bytes = c.atom_bytes(c.ctx, read);
                            if (leadsOnOffAnything(bytes) || (eqBytes(bytes, "constructor") && isCallee(c, e))) return true;
                        },
                        .Other => {},
                    }
                }
            },
        }
    }
    return false;
}

pub fn touchesExport(c: TouchedExportsCtx, site: ImportSiteKind, key: Atom): bool {
    return switch (site) {
        .Require call, .ImportMetaRequire call => {
            let trail = SymbolTrail{};
            return touchesThrough(c, call, key, &trail);
        },
        .Import imp_id => {
            const imp = c.imports[imp_id];
            const takes_all = imp.has_default || imp.has_namespace;
            if (imp.type_only || (!takes_all && imp.named.len == 0)) return false;
            if (takes_all || key == ATOM_EXPORTS) return true;
            for (n of imp.named) { if (n.imported == key || n.imported == ATOM_DEFAULT) return true; }
            return false;
        },
        .RequireResolve _, .ImportMetaResolve _ => false,
        .Other => true,
    };
}

fn touchesThrough(c: TouchedExportsCtx, start: ExprId, key: Atom, names: *SymbolTrail): bool {
    let val = start;
    while (true) {
        const above = switch (c.parent_of_expr(c.ctx, val)) { .Expr id => id, else => break };
        if (!c.has_type_assertion(c.ctx, above)) break;
        val = above;
    }
    return switch (c.parent_of_expr(c.ctx, val)) {
        .Stmt st => switch (c.stmts[st]) { .Expr => false, else => true },
        .Expr above => {
            if (key == ATOM_EXPORTS) return true;
            if (ma := c.member_key(c.ctx, above)) {
                if (ma.of == val) {
                    switch (ma.key) {
                        .Name other => { if (other != key && !c.may_change_or_hand_on(c.atom_bytes(c.ctx, other))) return false; },
                        .Other => {},
                    }
                }
            }
            return true;
        },
        .VarInit decl => {
            if (key == ATOM_EXPORTS) return true;
            const pat = c.var_decl_pat(c.ctx, decl);
            return switch (c.pat_kind(c.ctx, pat)) {
                .Ident => {
                    const sym = switch (c.initialized_binding(c.ctx, pat)) { .Symbol s => s, else => return true };
                    if (names.contains(sym)) return false;
                    names.push(sym);
                    if (!c.is_stable_binding(c.ctx, sym) || c.is_exported(c.ctx, sym) || c.is_visible_to_eval(c.ctx, sym)) return true;
                    let idx: usize = 0;
                    while (idx < c.exprs.len) : (idx += 1) {
                        const it: ExprId = @intCast(idx);
                        const is_id = switch (c.exprs[idx].kind) { .Ident _ => true, else => false };
                        if (!is_id) continue;
                        const matches_sym = switch (c.binding_of_expr(c.ctx, it)) { .Symbol s => s == sym, else => false };
                        if (matches_sym && touchesThrough(c, it, key, names)) return true;
                    }
                    return false;
                },
                .Object props => {
                    for (prop of props) {
                        if (prop.is_rest) return true;
                        switch (prop.key) {
                            .Name other => { if (other == key || c.may_change_or_hand_on(c.atom_bytes(c.ctx, other))) return true; },
                            .Other => return true,
                        }
                    }
                    return false;
                },
                .Other => true,
            };
        },
        .Other => true,
    };
}
