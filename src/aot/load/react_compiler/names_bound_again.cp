// Source: bun-v1.5.0 src/aot/load/react_compiler/names_bound_again.rs | Eco: decouple

pub const Atom = u32; pub const ExprId = u32; pub const FnId = u32; pub const StmtId = u32; pub const SymbolId = u32;
pub const FLAG_REPLACED_BODY: u32 = 1 << 0;

pub struct TextRange { pos: u32 = 0, end: u32 = 0 }
pub union(enum) ExprKind { Ident: Atom, Other: void }
pub struct ExprNode { kind: ExprKind = ExprKind{ Other: {} }, pos: u32 = 0, end: u32 = 0 }
pub struct StmtNode { loc: TextRange = TextRange{} }
pub struct FuncNode { flags: u32 = 0, start: u32 = 0 }
pub struct DeclLoc { pos: u32 = 0 }
pub struct HirFile { exprs: []const ExprNode, stmts: []const StmtNode, fns: []const FuncNode, members: []const StmtNode, names: []const DeclLoc, classes: []const FuncNode, enums: []const DeclLoc }
pub union(enum) FnOwner { Expr: ExprId, Stmt: StmtId, Member: StmtId, TypeOwner: u32, None: void }
pub struct BoundFn { owner: FnOwner = FnOwner{ None: {} } }
pub union(enum) Decl {
    Var: u32, Param: u32, Require: u32, Fn: FnId, ClassDecl: u32, EnumDecl: u32,
    ImportDefault: u32, ImportNamespace: u32, ImportSpec: u32, ImportEquals: u32, Module: u32, Other: void,
    fn eql(other: Decl): bool { return std.meta.eql(_, other); }
}
pub struct SymbolRecord { decls: []const Decl }
pub union(enum) Binding {
    Symbol: SymbolId, Arguments: u32, Unbound: void,
    fn eql(other: Binding): bool { return std.meta.eql(_, other); }
}
pub struct Bound {
    fns: []const BoundFn, expr_bindings: []const Binding, symbols: []const SymbolRecord,
    fn binding(expr: ExprId): Binding { return if (expr < _.expr_bindings.len) _.expr_bindings[expr] else Binding{ Unbound: {} }; }
    fn symbol(id: SymbolId): SymbolRecord { return _.symbols[id]; }
}
pub struct SpanRange { start: u32, end: u32 }
pub struct ReboundName { position: u32, name: Atom }

fn find_replaced_functions(allocator: std.mem.Allocator, written: *const HirFile, compiled: *const HirFile, bound: *const Bound): std.array_list.Managed(SpanRange)! {
    let ranges = std.array_list.Managed(SpanRange).init(allocator);
    errdefer ranges.deinit();
    const limit = @min(compiled.fns.len, written.fns.len);
    let idx: usize = 0;
    while (idx < limit) : (idx += 1) {
        if ((compiled.fns[idx].flags & FLAG_REPLACED_BODY) == 0) continue;
        const end_pos: u32 = switch (bound.fns[idx].owner) {
            .Expr owner => written.exprs[owner].end,
            .Stmt owner => written.stmts[owner].loc.end,
            .Member owner => written.members[owner].loc.end,
            .TypeOwner => continue, .None => continue,
        };
        ranges.append(SpanRange{ start: written.fns[idx].start, end: end_pos })?;
    }
    return ranges;
}

fn find_position(written: *const HirFile, declaration: Decl): u32? {
    return switch (declaration) {
        .Var name => written.names[name].pos, .Param name => written.names[name].pos, .Require name => written.names[name].pos,
        .Fn fid => written.fns[fid].start, .ClassDecl cid => written.classes[cid].start, .EnumDecl eid => written.enums[eid].pos,
        .ImportDefault => 0, .ImportNamespace => 0, .ImportSpec => 0, .ImportEquals => 0, .Module => 0, .Other => null,
    };
}

fn find_function_around(replaced: []const SpanRange, at: u32): SpanRange? {
    let best: SpanRange? = null;
    for (range of replaced) {
        if (range.start <= at && at < range.end) { if (cur := best) { if (range.start < cur.start) best = range; } else best = range; }
    }
    return best;
}

pub fn find_name_bound_elsewhere(allocator: std.mem.Allocator, written: *const HirFile, compiled: *const HirFile, before: *const Bound, after: *const Bound): (ReboundName?)! {
    let replaced = find_replaced_functions(allocator, written, compiled, before)?;
    defer replaced.deinit();
    let names_written = std.AutoHashMap(u32, ExprId).init(allocator);
    defer names_written.deinit();
    let wi: usize = 0;
    while (wi < written.exprs.len) : (wi += 1) {
        const expr = written.exprs[wi];
        const is_name = switch (expr.kind) { .Ident => true, else => false };
        if (is_name && find_function_around(replaced.items, expr.pos) != null) names_written.put(expr.pos, @as(ExprId, @intCast(wi)))?;
    }
    let ci: usize = written.exprs.len;
    while (ci < compiled.exprs.len) : (ci += 1) {
        const copy = @as(ExprId, @intCast(ci));
        const name = switch (compiled.exprs[copy].kind) { .Ident atom => atom, else => continue };
        const position = compiled.exprs[copy].pos;
        let original: ExprId = 0;
        if (orig := names_written.get(position)) { original = orig; } else continue;
        const matches_orig = switch (written.exprs[original].kind) { .Ident orig_atom => orig_atom == name, else => false };
        if (!matches_orig) continue;
        let surrounding = SpanRange{ start: 0, end: 0 };
        if (r := find_function_around(replaced.items, position)) { surrounding = r; } else continue;
        const was_bind = before.binding(original);
        const is_bind = after.binding(copy);
        let is_bound_as_before = false;
        switch (was_bind) {
            .Symbol was_sym => {
                const decls = before.symbol(was_sym).decls;
                if (decls.len == 0) continue;
                const declaration = decls[0];
                let declared_at: u32 = 0;
                if (dp := find_position(written, declaration)) { declared_at = dp; } else continue;
                if (surrounding.start <= declared_at && declared_at < surrounding.end) continue;
                is_bound_as_before = switch (is_bind) {
                    .Symbol is_sym => blk: { const ad = after.symbol(is_sym).decls; break :blk ad.len > 0 && ad[0].eql(declaration); },
                    else => false,
                };
            },
            .Arguments => { is_bound_as_before = switch (is_bind) { .Arguments => true, else => false }; },
            else => { is_bound_as_before = was_bind.eql(is_bind); },
        }
        if (!is_bound_as_before) return ReboundName{ position: position, name: name };
    }
    return null;
}
