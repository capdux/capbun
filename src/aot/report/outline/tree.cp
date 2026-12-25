// Source: bun-v1.5.0 src/aot/report/outline/tree.rs | Eco: decouple

import blocks from "../blocks.cp";

pub const Blocks = blocks.Blocks;
pub const IndexRange = blocks.IndexRange;
pub const NONE_ID: u32 = std.math.maxInt(u32);

pub struct TextSpan {
    start: u32, end: u32,
    static fn empty(): TextSpan { return TextSpan{ start: 0, end: 0 }; }
    fn contains(offset: u32): bool { return offset >= _.start && offset < _.end; } fn isEmpty(): bool { return _.start >= _.end; }
    fn len(): u32 { return if (_.end > _.start) _.end - _.start else 0; } fn eql(other: TextSpan): bool { return _.start == other.start && _.end == other.end; }
}
pub struct ExprId {
    raw: u32,
    static fn none(): ExprId { return ExprId{ raw: NONE_ID }; }
    fn isSome(): bool { return _.raw != NONE_ID; } fn some(): ExprId? { return if (_.raw != NONE_ID) _ else null; }
    fn idx(): usize { return @as(usize, _.raw); } fn eql(other: ExprId): bool { return _.raw == other.raw; }
}
pub struct StmtId {
    raw: u32,
    static fn none(): StmtId { return StmtId{ raw: NONE_ID }; }
    fn isSome(): bool { return _.raw != NONE_ID; } fn some(): StmtId? { return if (_.raw != NONE_ID) _ else null; }
    fn idx(): usize { return @as(usize, _.raw); } fn eql(other: StmtId): bool { return _.raw == other.raw; }
}
pub struct CallId { raw: u32, fn idx(): usize { return @as(usize, _.raw); } fn eql(other: CallId): bool { return _.raw == other.raw; } }
pub struct FnId { raw: u32, fn idx(): usize { return @as(usize, _.raw); } fn eql(other: FnId): bool { return _.raw == other.raw; } }
pub struct PatId { raw: u32, fn idx(): usize { return @as(usize, _.raw); } fn eql(other: PatId): bool { return _.raw == other.raw; } }
pub struct PropId { raw: u32, fn idx(): usize { return @as(usize, _.raw); } }
pub struct VarDeclId { raw: u32, fn idx(): usize { return @as(usize, _.raw); } }
pub struct SymbolId {
    raw: u32,
    static fn none(): SymbolId { return SymbolId{ raw: NONE_ID }; }
    fn isSome(): bool { return _.raw != NONE_ID; } fn some(): SymbolId? { return if (_.raw != NONE_ID) _ else null; }
    fn idx(): usize { return @as(usize, _.raw); } fn eql(other: SymbolId): bool { return _.raw == other.raw; }
}
pub struct Atom {
    raw: u32,
    static fn none(): Atom { return Atom{ raw: NONE_ID }; }
    fn isSome(): bool { return _.raw != NONE_ID; } fn eql(other: Atom): bool { return _.raw == other.raw; }
}
pub enum BinOp: u8 { Add, Sub, Mul, And, Or, Nullish, Comma, Other }
pub enum Chain: u8 { No, Optional, Continue }
pub enum ExprTag: u8 {
    Ident, This, Null, True, False, Number, String, BigInt, Array, Object, Fn,
    Dot, Index, Call, New, TaggedTemplate, Await, Yield, Spread, Cond, Binary,
    Unary, Assign, TypeAssertion, As, Missing, Other,
}
pub struct ExprNode {
    tag: ExprTag, pos: u32, end: u32, name_pos: u32 = 0, atom: Atom = Atom{ raw: NONE_ID },
    obj: ExprId = ExprId{ raw: NONE_ID }, index_expr: ExprId = ExprId{ raw: NONE_ID },
    call_id: CallId = CallId{ raw: NONE_ID }, fn_id: FnId = FnId{ raw: NONE_ID },
    bin_op: BinOp = BinOp.Other, has_assign_op: bool = false, chain: Chain = Chain.No,
    cond_yes: ExprId = ExprId{ raw: NONE_ID }, inner_expr: ExprId = ExprId{ raw: NONE_ID },
    list_start: u32 = 0, list_len: u32 = 0,
}
pub struct CallSite { callee: ExprId, args_start: u32, args_len: u32, chain: Chain = Chain.No }
pub enum StmtTag: u8 { Expr, Return, If, Switch, Try, For, ForIn, ForOf, While, DoWhile, Break, Continue, Throw, Other }
pub struct StmtNode {
    tag: StmtTag, start: u32, end: u32, expr: ExprId = ExprId{ raw: NONE_ID },
    yes_stmt: StmtId = StmtId{ raw: NONE_ID }, block_stmt: StmtId = StmtId{ raw: NONE_ID },
    handler_stmt: StmtId = StmtId{ raw: NONE_ID }, init_stmt: StmtId = StmtId{ raw: NONE_ID },
    cases_start: u32 = 0, cases_len: u32 = 0, has_label: bool = false,
}
pub struct CaseNode { pos: u32, end: u32 }
pub enum FnBodyTag: u8 { Expr, Block, None }
pub struct FnNode {
    body_tag: FnBodyTag, body_expr: ExprId = ExprId{ raw: NONE_ID }, anchor: u32 = 0,
    name: Atom = Atom{ raw: NONE_ID }, params_start: u32 = 0, params_len: u32 = 0,
}
pub enum FnOwnerTag: u8 { Stmt, Expr, Member, Other }
pub struct FnBoundInfo {
    owner_tag: FnOwnerTag, owner_expr: ExprId = ExprId{ raw: NONE_ID }, owner_member: u32 = NONE_ID,
    returns_start: u32 = 0, returns_len: u32 = 0, yields_start: u32 = 0, yields_len: u32 = 0,
}
pub enum BindingTag: u8 { Symbol, Arguments, CommonJs, Free }
pub struct Binding { tag: BindingTag, symbol: SymbolId = SymbolId{ raw: NONE_ID } }
pub struct SymbolInfo { has_parent: bool = false, decls_start: u32 = 0, decls_len: u32 = 0 }
pub enum ParentTag: u8 { None, File, Module, FnBody, MemberInit, Expr, Stmt, VarInit, Prop, PropKey, Case, Other }
pub struct Parent {
    tag: ParentTag, id: u32 = NONE_ID,
    fn eql(other: Parent): bool { return _.tag == other.tag && _.id == other.id; }
}
pub enum PatParentTag: u8 { None, Var, Param, Prop, Elem }
pub struct PatParent { tag: PatParentTag, outer: PatId = PatId{ raw: NONE_ID }, id: u32 = NONE_ID }
pub struct HirFile {
    text: []const u8, exprs: []const ExprNode, stmts: []const StmtNode, calls: []const CallSite,
    cases: []const CaseNode, fns: []const FnNode, expr_ids: []const ExprId,
    export_spec_count: u32 = 0, import_equals_count: u32 = 0,
    fn skipTypeAssertions(expression: ExprId): ExprId {
        let cur = expression;
        while (cur.isSome() && cur.idx() < _.exprs.len) {
            const node = _.exprs[cur.idx()];
            if (node.tag == .TypeAssertion || node.tag == .As) { cur = node.inner_expr; } else { break; }
        }
        return cur;
    }
    fn callArgs(site: CallId): []const ExprId {
        const c = _.calls[site.idx()];
        const s = @as(usize, c.args_start);
        return _.expr_ids[s .. s + @as(usize, c.args_len)];
    }
}
pub struct BoundInfo {
    exported_bindings: []const Binding, entity_root_bindings: []const Binding, implicit_ref_bindings: []const Binding,
    expr_is_eval_ident: []const bool, expr_bindings: []const Binding, symbols: []const SymbolInfo,
    symbol_stable: []const bool, symbol_init_fn: []const u32, decl_exported_by_container: []const bool,
    pat_parent: []const PatParent, fns: []const FnBoundInfo, return_stmts: []const StmtId,
    yield_exprs: []const ExprId, expr_parent: []const Parent, stmt_parent: []const Parent,
    var_stmt: []const StmtId, prop_owner: []const ExprId, case_stmt: []const StmtId, jump_targets: []const StmtId,
    fn isEvaluatedIdent(e: ExprId): bool { return e.idx() < _.expr_is_eval_ident.len && _.expr_is_eval_ident[e.idx()]; }
    fn binding(e: ExprId): Binding { return if (e.idx() < _.expr_bindings.len) _.expr_bindings[e.idx()] else Binding{ tag: .Free }; }
    fn isStableBinding(s: SymbolId): bool { return s.idx() < _.symbol_stable.len && _.symbol_stable[s.idx()]; }
    fn bindingInitFunction(s: SymbolId): FnId? {
        if (s.idx() >= _.symbol_init_fn.len || _.symbol_init_fn[s.idx()] == NONE_ID) return null;
        return FnId{ raw: _.symbol_init_fn[s.idx()] };
    }
    fn parentOfExpr(e: ExprId): Parent { return if (e.idx() < _.expr_parent.len) _.expr_parent[e.idx()] else Parent{ tag: .None }; }
    fn parentOfStmt(s: StmtId): Parent { return if (s.idx() < _.stmt_parent.len) _.stmt_parent[s.idx()] else Parent{ tag: .None }; }
    fn outermostTypeAssertion(hir: *const HirFile, expression: ExprId): ExprId {
        let cur = expression;
        while (true) {
            const p = _.parentOfExpr(cur);
            if (p.tag == .Expr && p.id != NONE_ID && @as(usize, p.id) < hir.exprs.len) {
                const ptag = hir.exprs[@as(usize, p.id)].tag;
                if (ptag == .TypeAssertion || ptag == .As) { cur = ExprId{ raw: p.id }; continue; }
            }
            break;
        }
        return cur;
    }
    fn jumpTarget(jump: StmtId): StmtId? { return if (jump.idx() < _.jump_targets.len) _.jump_targets[jump.idx()].some() else null; }
}
pub union(enum) Node {
    Expr: ExprId, Stmt: StmtId,
    fn eql(other: Node): bool {
        return switch (_) {
            .Expr a => switch (other) { .Expr b => a.eql(b), .Stmt => false },
            .Stmt a => switch (other) { .Stmt b => a.eql(b), .Expr => false },
        };
    }
}

/// The way from a node to one right below it.
pub union(enum) Way {
    Always,
    /// One of several, of which only one is taken.
    Branch: u32,
    Sometimes,
    Repeatedly,
    fn eql(other: Way): bool {
        return switch (_) {
            .Always => switch (other) { .Always => true, else => false },
            .Branch a => switch (other) { .Branch b => a == b, else => false },
            .Sometimes => switch (other) { .Sometimes => true, else => false },
            .Repeatedly => switch (other) { .Repeatedly => true, else => false },
        };
    }
}
pub struct SymbolExprPair { symbol: SymbolId, expr: ExprId }
pub struct MemberSpan { object: ExprId, name: TextSpan }
pub struct NamedMember { object: ExprId, name: []const u8 }
pub struct UserOf { outer: ExprId, user: ExprId? }
pub struct CallWith { call_expr: ExprId, site: CallId, index: usize }
pub struct AboveNode { node: Node, way: Way }
pub struct Tree {
    hir: *const HirFile, bound: *const BoundInfo, references: std.array_list.Managed(SymbolExprPair),
    references_by_symbol: Blocks, named_by_exports: std.AutoHashMap(u32, void),
    named_without_expression: std.AutoHashMap(u32, void), mentions_callee: bool, refreshes_timers: bool,
    static fn init(allocator: std.mem.Allocator, hir: *const HirFile, bound: *const BoundInfo): Tree! {
        let named_by_exports = std.AutoHashMap(u32, void).init(allocator);
        errdefer named_by_exports.deinit();
        for (b of bound.exported_bindings) { if (b.tag == .Symbol && b.symbol.isSome()) named_by_exports.put(b.symbol.raw, {})?; }
        let named_without_expression = std.AutoHashMap(u32, void).init(allocator);
        errdefer named_without_expression.deinit();
        for (b of bound.entity_root_bindings) { if (b.tag == .Symbol && b.symbol.isSome()) named_without_expression.put(b.symbol.raw, {})?; }
        for (b of bound.implicit_ref_bindings) { if (b.tag == .Symbol && b.symbol.isSome()) named_without_expression.put(b.symbol.raw, {})?; }
        let refs = std.array_list.Managed(SymbolExprPair).init(allocator);
        errdefer refs.deinit();
        let sym_ids = std.array_list.Managed(u32).init(allocator);
        defer sym_ids.deinit();
        let i: u32 = 0;
        while (@as(usize, i) < hir.exprs.len) : (i += 1) {
            const eid = ExprId{ raw: i };
            if (hir.exprs[eid.idx()].tag == .Ident && bound.isEvaluatedIdent(eid)) {
                const b = bound.binding(eid);
                if (b.tag == .Symbol && b.symbol.isSome()) { refs.append(SymbolExprPair{ symbol: b.symbol, expr: eid })?; sym_ids.append(b.symbol.raw)?; }
            }
        }
        let by_symbol = blocks.sortById(SymbolExprPair, allocator, refs.items, sym_ids.items)?;
        errdefer by_symbol.~init();
        return Tree{
            hir: hir, bound: bound, references: move refs, references_by_symbol: move by_symbol,
            named_by_exports: move named_by_exports, named_without_expression: move named_without_expression,
            mentions_callee: std.mem.indexOf(u8, hir.text, "callee") != null,
            refreshes_timers: std.mem.indexOf(u8, hir.text, "refresh") != null,
        };
    }
    ~init() { _.references.deinit(); _.references_by_symbol.~init(); _.named_by_exports.deinit(); _.named_without_expression.deinit(); }
    fn exprCount(): u32 { return @as(u32, @intCast(_.hir.exprs.len)); }
    fn stmtCount(): u32 { return @as(u32, @intCast(_.hir.stmts.len)); }
    fn kind(expression: ExprId): ExprTag { return _.hir.exprs[expression.idx()].tag; }
    fn range(expression: ExprId): TextSpan {
        const node = _.hir.exprs[expression.idx()];
        return TextSpan{ start: node.pos, end: node.end };
    }
    fn rangeOfNode(node: Node): TextSpan {
        return switch (node) {
            .Expr e => _.range(e),
            .Stmt s => TextSpan{ start: _.hir.stmts[s.idx()].start, end: _.hir.stmts[s.idx()].end },
        };
    }
    /// A node that the loader has written may have no text.
    fn text(span: TextSpan): []const u8 {
        const s = @as(usize, span.start);
        const e = @as(usize, span.end);
        return if (s <= e && e <= _.hir.text.len) _.hir.text[s..e] else "";
    }
    fn betweenQuotes(literal: ExprId): TextSpan {
        const node = _.hir.exprs[literal.idx()];
        return TextSpan{ start: node.pos + 1, end: if (node.end > 0) node.end - 1 else 0 };
    }
    fn identifier(expression: ExprId): []const u8 { return if (_.kind(expression) == .Ident) _.text(_.range(expression)) else ""; }
    /// The name of a variable that the file doesn't declare.
    fn global(expression: ExprId): []const u8 { return if (_.symbolOf(expression) != null) "" else _.identifier(expression); }
    /// The object, and the name. That is empty if it's computed.
    fn member(expr: ExprId): MemberSpan? {
        const node = _.hir.exprs[expr.idx()];
        if (node.tag == .Dot) return MemberSpan{ object: node.obj, name: TextSpan{ start: node.name_pos, end: node.end } };
        if (node.tag == .Index) {
            const name_span = if (_.kind(node.index_expr) == .String) _.betweenQuotes(node.index_expr) else TextSpan.empty();
            return MemberSpan{ object: node.obj, name: name_span };
        }
        return null;
    }
    fn namedMember(expr: ExprId): NamedMember? {
        if (m := _.member(expr)) return NamedMember{ object: _.hir.skipTypeAssertions(m.object), name: _.text(m.name) };
        return null;
    }
    fn callee(site: CallId): ExprId { return _.hir.skipTypeAssertions(_.hir.calls[site.idx()].callee); }
    fn argument(site: CallId, index: usize): ExprId? {
        const args = _.hir.callArgs(site);
        if (index >= args.len) return null;
        let i: usize = 0;
        while (i <= index) : (i += 1) { if (_.kind(args[i]) == .Spread) return null; }
        return args[index];
    }
    fn symbolOf(expression: ExprId): SymbolId? {
        if (_.kind(expression) != .Ident || !_.bound.isEvaluatedIdent(expression)) return null;
        const b = _.bound.binding(expression);
        return if (b.tag == .Symbol && b.symbol.isSome()) b.symbol else null;
    }
    fn referencesTo(symbol: SymbolId): []const SymbolExprPair {
        const rng = _.references_by_symbol.around(symbol.raw);
        return _.references.items[rng.start..rng.end];
    }
    fn isExported(symbol: SymbolId): bool {
        if (symbol.idx() < _.bound.symbols.len && _.bound.symbols[symbol.idx()].has_parent) return true;
        return _.named_by_exports.contains(symbol.raw);
    }
    /// It keeps its first value, and each use in the file is among its references.
    fn isConstant(symbol: SymbolId): bool {
        if (symbol.idx() >= _.bound.symbols.len) return false;
        const local = _.bound.symbols[symbol.idx()];
        let is_member_of_namespace = false;
        if (!local.has_parent) {
            let i = @as(usize, local.decls_start);
            const e = i + @as(usize, local.decls_len);
            while (i < e && i < _.bound.decl_exported_by_container.len) : (i += 1) {
                if (_.bound.decl_exported_by_container[i]) { is_member_of_namespace = true; break; }
            }
        }
        return _.bound.isStableBinding(symbol) && !_.named_without_expression.contains(symbol.raw) && !is_member_of_namespace;
    }
    /// The function that is written there, or that a constant holds.
    fn functionAt(expression: ExprId): FnId? {
        const node = _.hir.exprs[expression.idx()];
        if (node.tag == .Fn) return node.fn_id;
        if (sym := _.symbolOf(expression)) { if (_.bound.isStableBinding(sym)) return _.bound.bindingInitFunction(sym); }
        return null;
    }
    fn rootOfPattern(name: PatId): PatParent {
        let cur = name;
        while (cur.idx() < _.bound.pat_parent.len) {
            const p = _.bound.pat_parent[cur.idx()];
            if (p.tag == .Prop || p.tag == .Elem) { cur = p.outer; } else { return p; }
        }
        return PatParent{ tag: .None };
    }
    fn isConversion(function: ExprId): bool {
        const id = _.identifier(function);
        return std.mem.eql(u8, id, "BigInt") || std.mem.eql(u8, id, "Boolean") || std.mem.eql(u8, id, "Number") || std.mem.eql(u8, id, "String");
    }
    /// `readFileSync` and the like.
    fn isBlockingFunction(function: ExprId): bool {
        const name = if (m := _.namedMember(function)) m.name else _.identifier(function);
        return std.mem.endsWith(u8, name, "Sync") && name.len > 4 && _.functionAt(function) == null;
    }
    /// What it returns or yields.
    fn resultsOf(allocator: std.mem.Allocator, function: FnId): std.array_list.Managed(ExprId)! {
        let out = std.array_list.Managed(ExprId).init(allocator);
        errdefer out.deinit();
        const fn_node = _.hir.fns[function.idx()];
        if (fn_node.body_tag == .Expr && fn_node.body_expr.isSome()) out.append(fn_node.body_expr)?;
        if (function.idx() < _.bound.fns.len) {
            const info = _.bound.fns[function.idx()];
            let i = @as(usize, info.returns_start);
            const re = i + @as(usize, info.returns_len);
            while (i < re && i < _.bound.return_stmts.len) : (i += 1) {
                const st = _.bound.return_stmts[i];
                if (st.isSome() && _.hir.stmts[st.idx()].tag == .Return && _.hir.stmts[st.idx()].expr.isSome()) {
                    out.append(_.hir.stmts[st.idx()].expr)?;
                }
            }
            i = @as(usize, info.yields_start);
            const ye = i + @as(usize, info.yields_len);
            while (i < ye && i < _.bound.yield_exprs.len) : (i += 1) {
                const ye_id = _.bound.yield_exprs[i];
                if (ye_id.isSome() && _.hir.exprs[ye_id.idx()].tag == .Yield && _.hir.exprs[ye_id.idx()].inner_expr.isSome()) {
                    out.append(_.hir.exprs[ye_id.idx()].inner_expr)?;
                }
            }
        }
        return move out;
    }
    /// The function is written as an argument, or as a property of an object.
    fn isHandedOn(function: FnId): bool {
        if (function.idx() >= _.bound.fns.len) return false;
        const info = _.bound.fns[function.idx()];
        if (info.owner_tag == .Expr && info.owner_expr.isSome()) {
            return _.callWith(info.owner_expr) != null || _.bound.parentOfExpr(info.owner_expr).tag == .Prop;
        }
        return false;
    }
    /// `expression` with the type assertions around it, and the expression that holds these.
    fn userOf(expression: ExprId): UserOf {
        const outer = _.bound.outermostTypeAssertion(_.hir, expression);
        const p = _.bound.parentOfExpr(outer);
        if (p.tag == .Expr && p.id != NONE_ID) return UserOf{ outer: outer, user: ExprId{ raw: p.id } };
        return UserOf{ outer: outer, user: null };
    }
    fn callOf(callee_expr: ExprId): CallId? {
        const u = _.userOf(callee_expr);
        if (user := u.user) {
            const node = _.hir.exprs[user.idx()];
            if ((node.tag == .Call || node.tag == .New) && _.hir.calls[node.call_id.idx()].callee.eql(u.outer)) return node.call_id;
        }
        return null;
    }
    /// The call that gets `argument`, and its index there.
    fn callWith(arg: ExprId): CallWith? {
        const u = _.userOf(arg);
        if (user := u.user) {
            const node = _.hir.exprs[user.idx()];
            if (node.tag != .Call && node.tag != .New) return null;
            const args = _.hir.callArgs(node.call_id);
            let idx: usize = 0;
            while (idx < args.len) : (idx += 1) {
                if (args[idx].eql(u.outer)) return CallWith{ call_expr: user, site: node.call_id, index: idx };
            }
        }
        return null;
    }
    fn memberOf(object: ExprId): ExprId? {
        const u = _.userOf(object);
        if (user := u.user) {
            if (m := _.member(user)) { if (m.object.eql(u.outer)) return user; }
        }
        return null;
    }
    fn parentOf(node: Node): Parent {
        return switch (node) { .Expr e => _.bound.parentOfExpr(e), .Stmt s => _.bound.parentOfStmt(s) };
    }
    /// Of a function, or of what is evaluated like one.
    fn isAtTop(node: Node): bool {
        const p = _.parentOf(node);
        return p.tag == .File || p.tag == .FnBody || p.tag == .MemberInit || p.tag == .Module;
    }
    /// Nothing at the top, in a pattern or in the head of a class.
    fn above(node: Node): AboveNode? {
        const p = _.parentOf(node);
        let parent_node: Node = Node{ .Expr = ExprId.none() };
        if (p.tag == .Expr) { if (p.id == NONE_ID) return null; parent_node = Node{ .Expr = ExprId{ raw: p.id } }; }
        else if (p.tag == .Stmt) { if (p.id == NONE_ID) return null; parent_node = Node{ .Stmt = StmtId{ raw: p.id } }; }
        else if (p.tag == .VarInit) { const idx = @as(usize, p.id); if (idx >= _.bound.var_stmt.len || !_.bound.var_stmt[idx].isSome()) return null; parent_node = Node{ .Stmt = _.bound.var_stmt[idx] }; }
        else if (p.tag == .Prop || p.tag == .PropKey) { const idx = @as(usize, p.id); if (idx >= _.bound.prop_owner.len || !_.bound.prop_owner[idx].isSome()) return null; parent_node = Node{ .Expr = _.bound.prop_owner[idx] }; }
        else if (p.tag == .Case) { const idx = @as(usize, p.id); if (idx >= _.bound.case_stmt.len || !_.bound.case_stmt[idx].isSome()) return null; parent_node = Node{ .Stmt = _.bound.case_stmt[idx] }; }
        else { return null; }
        return AboveNode{ node: parent_node, way: _.wayBetween(parent_node, node) };
    }
    /// The range of the clause of a `switch`.
    fn caseWith(above_node: Node, below: Node): TextSpan? {
        const stmt = switch (above_node) { .Stmt s => s, .Expr => return null };
        const snode = _.hir.stmts[stmt.idx()];
        if (snode.tag != .Switch) return null;
        const cs = @as(usize, snode.cases_start);
        const cases = _.hir.cases[cs .. cs + @as(usize, snode.cases_len)];
        const at = _.rangeOfNode(below).start;
        let lo: usize = 0;
        let hi: usize = cases.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (cases[mid].pos <= at) { lo = mid + 1; } else { hi = mid; }
        }
        if (lo == 0) return null;
        return TextSpan{ start: cases[lo - 1].pos, end: cases[lo - 1].end };
    }
    /// The branch of `above` that holds `below`.
    fn rangeOfBranch(above_node: Node, below: Node): TextSpan {
        if (c := _.caseWith(above_node, below)) return c;
        return _.rangeOfNode(below);
    }
    /// The block of the `try` that catches what is thrown at `statement`.
    fn blockThatCatches(statement: StmtId): Node? {
        let below = Node{ .Stmt = statement };
        while (step := _.above(below)) {
            switch (step.node) {
                .Stmt st => {
                    const snode = _.hir.stmts[st.idx()];
                    if (snode.tag == .Try && snode.handler_stmt.isSome() && below.eql(Node{ .Stmt = snode.block_stmt })) return below;
                },
                .Expr => {},
            }
            below = step.node;
        }
        return null;
    }
    /// Nothing for a `return`.
    fn targetOfJump(jump: StmtId): Node? {
        const snode = _.hir.stmts[jump.idx()];
        let leaves_switch = false;
        if (snode.tag == .Break) { leaves_switch = true; } else if (snode.tag == .Continue) { leaves_switch = false; } else if (snode.tag == .Throw) { return _.blockThatCatches(jump); } else { return null; }
        if (snode.has_label) {
            if (t := _.bound.jumpTarget(jump)) return Node{ .Stmt = t };
            return null;
        }
        let cur = Node{ .Stmt = jump };
        while (step := _.above(cur)) {
            if (step.way.eql(Way{ .Repeatedly = {} })) return step.node;
            if (leaves_switch) {
                switch (step.node) {
                    .Stmt st => { if (_.hir.stmts[st.idx()].tag == .Switch) return step.node; },
                    .Expr => {},
                }
            }
            cur = step.node;
        }
        return null;
    }
    fn wayBetween(above_node: Node, below: Node): Way {
        switch (above_node) {
            .Expr e => {
                const node = _.hir.exprs[e.idx()];
                if (node.tag == .Cond) {
                    if (below.eql(Node{ .Expr = node.obj })) return Way{ .Always = {} };
                    return Way{ .Branch = if (below.eql(Node{ .Expr = node.cond_yes })) 1 else 0 };
                }
                if (node.tag == .Binary && (node.bin_op == .And || node.bin_op == .Or || node.bin_op == .Nullish)) {
                    return if (below.eql(Node{ .Expr = node.obj })) Way{ .Always = {} } else Way{ .Sometimes = {} };
                }
                if (node.tag == .Assign && node.has_assign_op && (node.bin_op == .And || node.bin_op == .Or || node.bin_op == .Nullish)) {
                    return if (below.eql(Node{ .Expr = node.obj })) Way{ .Always = {} } else Way{ .Sometimes = {} };
                }
                if (node.tag == .Call && _.hir.calls[node.call_id.idx()].chain != .No) {
                    return if (below.eql(Node{ .Expr = _.hir.calls[node.call_id.idx()].callee })) Way{ .Always = {} } else Way{ .Sometimes = {} };
                }
                if (node.tag == .Index && node.chain != .No) {
                    return if (below.eql(Node{ .Expr = node.obj })) Way{ .Always = {} } else Way{ .Sometimes = {} };
                }
                return Way{ .Always = {} };
            },
            .Stmt s => {
                const snode = _.hir.stmts[s.idx()];
                if (snode.tag == .If) {
                    if (below.eql(Node{ .Expr = snode.expr })) return Way{ .Always = {} };
                    return Way{ .Branch = if (below.eql(Node{ .Stmt = snode.yes_stmt })) 1 else 0 };
                }
                if (snode.tag == .Try && below.eql(Node{ .Stmt = snode.handler_stmt })) return Way{ .Sometimes = {} };
                if (snode.tag == .For) return if (below.eql(Node{ .Stmt = snode.init_stmt })) Way{ .Always = {} } else Way{ .Repeatedly = {} };
                if (snode.tag == .ForIn || snode.tag == .ForOf) return if (below.eql(Node{ .Expr = snode.expr })) Way{ .Always = {} } else Way{ .Repeatedly = {} };
                if (snode.tag == .While || snode.tag == .DoWhile) return Way{ .Repeatedly = {} };
                if (snode.tag == .Switch) {
                    if (c := _.caseWith(above_node, below)) return Way{ .Branch = c.start };
                    return Way{ .Always = {} };
                }
                return Way{ .Always = {} };
            },
        }
    }
    /// The function whose body holds `expression`, with no other function in between.
    fn functionAround(expression: ExprId): FnId? {
        let top = Node{ .Expr = expression };
        while (step := _.above(top)) top = step.node;
        const p = _.parentOf(top);
        return if (p.tag == .FnBody && p.id != NONE_ID) FnId{ raw: p.id } else null;
    }
}
