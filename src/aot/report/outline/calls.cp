// Source: bun-v1.5.0 src/aot/report/outline/calls.rs | Eco: decouple

import blocks from "../blocks.cp";
import tree_mod from "./tree.cp";

pub const ExprId = tree_mod.ExprId;
pub const StmtId = tree_mod.StmtId;
pub const CallId = tree_mod.CallId;
pub const FnId = tree_mod.FnId;
pub const PatId = tree_mod.PatId;
pub const SymbolId = tree_mod.SymbolId;
pub const Atom = tree_mod.Atom;
pub const Node = tree_mod.Node;
pub const Way = tree_mod.Way;
pub const Tree = tree_mod.Tree;
pub const NONE_ID = tree_mod.NONE_ID;

pub const MAX_EXCLUSIVE_CALLS: usize = 4;
pub const METHODS_THAT_LOOP: [14][]const u8 = [
    "every", "filter", "find", "findIndex", "findLast", "findLastIndex",
    "flatMap", "forEach", "map", "reduce", "reduceRight", "some", "sort", "toSorted",
];

fn isMethodThatLoops(name: []const u8): bool {
    for (m of METHODS_THAT_LOOP) { if (std.mem.eql(u8, m, name)) return true; }
    return false;
}

/// Of these, only one is reached.
pub struct Calls {
    items: std.array_list.Managed(ExprId),
    static fn init(allocator: std.mem.Allocator): Calls {
        return Calls{ items: std.array_list.Managed(ExprId).init(allocator) };
    }
    fn clone(allocator: std.mem.Allocator): Calls! {
        let out = std.array_list.Managed(ExprId).init(allocator);
        errdefer out.deinit();
        out.appendSlice(_.items.items)?;
        return Calls{ items: move out };
    }
    ~init() { _.items.deinit(); }
}

pub struct RunFrom {
    calls: Calls,
    export_sym: SymbolId?,
    ~init() { _.calls.~init(); }
}

pub union(enum) Run {
    InPlace,
    PerElement: ExprId,
    From: RunFrom,
    Unknown,
    ~init() {
        switch (*_) {
            .From *f => f.~init(),
            else => {},
        }
    }
}

/// A function that runs once if the places that call it do.
pub struct Callee {
    start: u32,
    callers: std.array_list.Managed(u32),
    export_sym: u32?,
    static fn init(allocator: std.mem.Allocator, start: u32, export_sym: u32?): Callee {
        return Callee{ start: start, callers: std.array_list.Managed(u32).init(allocator), export_sym: export_sym };
    }
    ~init() { _.callers.deinit(); }
}

/// No callers if the export gets into other hands.
pub struct UseOfExport {
    export_sym: u32,
    callers: std.array_list.Managed(u32)?,
    ~init() { if (*c := _.callers) c.deinit(); }
}

pub struct LoopedList { list: ExprId, name: []const u8 }
pub enum MemberKind: u8 { Constructor, Method, Property, Getter, Setter, StaticBlock }
pub enum PropKeyTag: u8 { Name, Private, Computed }
pub struct PropKey {
    tag: PropKeyTag,
    atom: Atom = Atom{ raw: NONE_ID },
    fn namedAtom(): Atom? { return if ((_.tag == .Name || _.tag == .Private) && _.atom.isSome()) _.atom else null; }
}
pub struct MemberNode { kind: MemberKind, key: PropKey, start: u32, end: u32, is_static: bool = false }
pub struct ClassNode {
    start: u32,
    has_extends: bool = false,
    is_stmt_owner: bool = false,
    declared_symbol: SymbolId = SymbolId{ raw: NONE_ID },
    inner_symbol: SymbolId = SymbolId{ raw: NONE_ID },
    members_start: u32 = 0,
    members_len: u32 = 0,
}
pub struct ParamMeta { pat: PatId, is_ident: bool, declared_symbol: SymbolId }
pub struct VarDeclMeta { pat: PatId, is_ident: bool, ident_name: Atom, declared_symbol: SymbolId }
pub struct FnCallMeta { uses_arguments: bool = false, mentions_own_name: bool = false, declared_symbol: SymbolId = SymbolId{ raw: NONE_ID } }

pub struct CallAnalysisCtx {
    tree: *const Tree,
    params: []const ParamMeta,
    var_decls: []const VarDeclMeta,
    fn_meta: []const FnCallMeta,
    classes: []const ClassNode,
    members: []const MemberNode,
    props_keys: []const PropKey,
    param_symbol_fn: []const u32,
    has_decorators: bool = false,

    fn callsArgumentOnce(call: ExprId, site: CallId, index: usize): bool {
        const callee_expr = _.tree.callee(site);
        if (m := _.tree.namedMember(callee_expr)) {
            const obj_tag = _.tree.kind(m.object);
            const is_result = obj_tag == .Call || obj_tag == .New;
            if (std.mem.eql(u8, m.name, "catch")) return index == 0 && is_result;
            if (std.mem.eql(u8, m.name, "finally") || std.mem.eql(u8, m.name, "nextTick")) return index == 0;
            if (std.mem.eql(u8, m.name, "once")) return index == 1;
            if (std.mem.eql(u8, m.name, "then")) return index <= 1;
            return false;
        }
        const g = _.tree.global(callee_expr);
        if (std.mem.eql(u8, g, "define")) return true;
        if (std.mem.eql(u8, g, "Promise") || std.mem.eql(u8, g, "queueMicrotask") || std.mem.eql(u8, g, "setImmediate")) return index == 0;
        if (std.mem.eql(u8, g, "setTimeout")) return index == 0 && (_.isDropped(call) || !_.tree.refreshes_timers);
        return false;
    }

    /// The list that the call loops over, and the name of the method.
    fn listLoopedOver(site: CallId, callback: usize): LoopedList? {
        if (m := _.tree.namedMember(_.tree.callee(site))) {
            const is_array_from = std.mem.eql(u8, m.name, "from") && std.mem.eql(u8, _.tree.global(m.object), "Array");
            if (callback == 0 && isMethodThatLoops(m.name)) return LoopedList{ list: m.object, name: m.name };
            if (callback == 1 && (is_array_from || isMethodThatLoops(m.name))) {
                if (list := _.tree.argument(site, 0)) {
                    const is_seed = std.mem.startsWith(u8, m.name, "reduce") && _.tree.hir.calls[site.idx()].args_len == 2;
                    if (!is_seed && _.tree.functionAt(list) == null) return LoopedList{ list: list, name: m.name };
                }
            }
        }
        return null;
    }

    fn isCall(function: ExprId): bool {
        if (_.tree.callOf(function) != null) return true;
        if (mem := _.tree.memberOf(function)) {
            if (m := _.tree.namedMember(mem)) {
                if ((std.mem.eql(u8, m.name, "call") || std.mem.eql(u8, m.name, "apply")) && _.tree.callOf(mem) != null) return true;
            }
        }
        if (cw := _.tree.callWith(function)) {
            if (_.callsArgumentOnce(cw.call_expr, cw.site, cw.index)) return true;
        }
        return false;
    }

    fn wayFromCommonNode(to_expr: ExprId, other: ExprId): tree_mod.AboveNode? {
        const other_pos = _.tree.hir.exprs[other.idx()].pos;
        let cur = Node{ .Expr = to_expr };
        while (step := _.tree.above(cur)) {
            if (_.tree.rangeOfNode(step.node).contains(other_pos)) return step;
            cur = step.node;
        }
        return null;
    }

    fn excludeEachOther(a: ExprId, b: ExprId): bool {
        if (wa := _.wayFromCommonNode(a, b)) {
            if (wb := _.wayFromCommonNode(b, a)) {
                if (!wa.node.eql(wb.node)) return false;
                return switch (wa.way) {
                    .Branch ba => switch (wb.way) { .Branch bb => ba != bb, else => false },
                    else => false,
                };
            }
        }
        return false;
    }

    /// Nothing if one of them isn't a call, or if two of them can be reached.
    fn asCalls(allocator: std.mem.Allocator, uses: []const ExprId): Calls?! {
        let calls = Calls.init(allocator);
        errdefer calls.~init();
        for (it of uses) {
            if (calls.items.items.len >= MAX_EXCLUSIVE_CALLS || !_.isCall(it)) { calls.~init(); return null; }
            for (other of calls.items.items) {
                if (!_.excludeEachOther(it, other)) { calls.~init(); return null; }
            }
            calls.items.append(it)?;
        }
        return move calls;
    }

    fn asCallsFromPairs(allocator: std.mem.Allocator, pairs: []const tree_mod.SymbolExprPair): Calls?! {
        let calls = Calls.init(allocator);
        errdefer calls.~init();
        for (pair of pairs) {
            const it = pair.expr;
            if (calls.items.items.len >= MAX_EXCLUSIVE_CALLS || !_.isCall(it)) { calls.~init(); return null; }
            for (other of calls.items.items) {
                if (!_.excludeEachOther(it, other)) { calls.~init(); return null; }
            }
            calls.items.append(it)?;
        }
        return move calls;
    }

    fn callsParameterOnce(allocator: std.mem.Allocator, function: FnId, index: usize): bool! {
        const fn_node = _.tree.hir.fns[function.idx()];
        if (index >= @as(usize, fn_node.params_len)) return false;
        const param_idx = @as(usize, fn_node.params_start) + index;
        if (param_idx >= _.params.len) return false;
        const param = _.params[param_idx];
        if (!param.is_ident || !param.declared_symbol.isSome() || !_.tree.isConstant(param.declared_symbol)) return false;
        if (function.idx() < _.fn_meta.len && _.fn_meta[function.idx()].uses_arguments) return false;
        const opt_calls = _.asCallsFromPairs(allocator, _.tree.referencesTo(param.declared_symbol))?;
        if (calls := opt_calls) {
            defer calls.~init();
            for (call_expr of calls.items.items) {
                const around = _.tree.functionAround(call_expr);
                if (around == null || !around.?.eql(function)) return false;
                let cur = Node{ .Expr = call_expr };
                while (step := _.tree.above(cur)) {
                    if (step.way.eql(Way{ .Repeatedly = {} })) return false;
                    cur = step.node;
                }
            }
            return true;
        }
        return false;
    }

    fn runThrough(allocator: std.mem.Allocator, symbol: SymbolId): Run! {
        if (!symbol.isSome() || !_.tree.isConstant(symbol)) return Run{ .Unknown = {} };
        const opt_calls = _.asCallsFromPairs(allocator, _.tree.referencesTo(symbol))?;
        if (calls := opt_calls) {
            const exp: SymbolId? = if (_.tree.isExported(symbol)) symbol else null;
            return Run{ .From = RunFrom{ calls: move calls, export_sym: exp } };
        }
        return Run{ .Unknown = {} };
    }

    fn mayUseArgumentsCallee(function: FnId): bool {
        return _.tree.mentions_callee && function.idx() < _.fn_meta.len && _.fn_meta[function.idx()].uses_arguments;
    }

    fn runOfDeclaration(allocator: std.mem.Allocator, function: FnId): Run! {
        if (_.mayUseArgumentsCallee(function) || function.idx() >= _.fn_meta.len) return Run{ .Unknown = {} };
        return _.runThrough(allocator, _.fn_meta[function.idx()].declared_symbol);
    }

    fn runOfExpression(allocator: std.mem.Allocator, expression: ExprId, function: FnId): Run! {
        if ((function.idx() < _.fn_meta.len && _.fn_meta[function.idx()].mentions_own_name) || _.mayUseArgumentsCallee(function)) {
            return Run{ .Unknown = {} };
        }
        if (_.isCall(expression)) return Run{ .InPlace = {} };
        if (cw := _.tree.callWith(expression)) {
            if (_.listLoopedOver(cw.site, cw.index) != null) return Run{ .PerElement = _.tree.callee(cw.site) };
            if (callee_fn := _.tree.functionAt(_.tree.callee(cw.site))) {
                if (_.callsParameterOnce(allocator, callee_fn, cw.index)? && _.tree.argument(cw.site, cw.index) != null) {
                    return Run{ .InPlace = {} };
                }
            }
            return Run{ .Unknown = {} };
        }
        if (variable := _.variableSetTo(expression)) return _.runThrough(allocator, variable);
        return Run{ .Unknown = {} };
    }

    fn functionWithParameter(name: ExprId): FnId? {
        if (sym := _.tree.symbolOf(name)) {
            if (sym.idx() < _.param_symbol_fn.len && _.param_symbol_fn[sym.idx()] != NONE_ID) {
                return FnId{ raw: _.param_symbol_fn[sym.idx()] };
            }
        }
        return null;
    }

    fn nameOfMethod(callee_expr: ExprId): []const u8 {
        if (m := _.tree.namedMember(callee_expr)) return m.name;
        return "";
    }

    fn variableSetTo(value: ExprId): SymbolId? {
        const p = _.tree.bound.parentOfExpr(_.tree.userOf(value).outer);
        if (p.tag != .VarInit || @as(usize, p.id) >= _.var_decls.len) return null;
        const decl = _.var_decls[@as(usize, p.id)];
        return if (decl.is_ident) decl.declared_symbol.some() else null;
    }

    /// Those that name a variable of the file.
    fn callsOfFunction(allocator: std.mem.Allocator, function: FnId): std.array_list.Managed(CallId)! {
        let out = std.array_list.Managed(CallId).init(allocator);
        errdefer out.deinit();
        if (function.idx() < _.tree.bound.fns.len) {
            const info = _.tree.bound.fns[function.idx()];
            let sym_opt: SymbolId? = null;
            if (info.owner_tag == .Stmt && function.idx() < _.fn_meta.len) {
                sym_opt = _.fn_meta[function.idx()].declared_symbol.some();
            } else if (info.owner_tag == .Expr && info.owner_expr.isSome()) {
                sym_opt = _.variableSetTo(info.owner_expr);
            }
            if (sym := sym_opt) {
                if (_.tree.isConstant(sym)) {
                    for (pair of _.tree.referencesTo(sym)) {
                        if (site := _.tree.callOf(pair.expr)) out.append(site)?;
                    }
                }
            }
        }
        return move out;
    }

    /// The name that it's called by.
    fn nameOfFunction(function: FnId): Atom? {
        const fn_node = _.tree.hir.fns[function.idx()];
        const own_name: Atom? = if (fn_node.name.isSome()) fn_node.name else null;
        if (function.idx() >= _.tree.bound.fns.len) return own_name;
        const info = _.tree.bound.fns[function.idx()];
        if (info.owner_tag == .Member) {
            const mid = @as(usize, info.owner_member);
            return if (mid < _.members.len) _.members[mid].key.namedAtom() else null;
        }
        if (info.owner_tag == .Expr && info.owner_expr.isSome()) {
            const p = _.tree.bound.parentOfExpr(_.tree.userOf(info.owner_expr).outer);
            if (p.tag == .MemberInit && @as(usize, p.id) < _.members.len) return _.members[@as(usize, p.id)].key.namedAtom();
            if (p.tag == .Prop && @as(usize, p.id) < _.props_keys.len) return _.props_keys[@as(usize, p.id)].namedAtom();
            if (p.tag == .VarInit && @as(usize, p.id) < _.var_decls.len) {
                const decl = _.var_decls[@as(usize, p.id)];
                return if (decl.is_ident && decl.ident_name.isSome()) decl.ident_name else own_name;
            }
            if (p.tag == .Expr && p.id != NONE_ID) {
                const user = _.tree.hir.exprs[@as(usize, p.id)];
                if (user.tag == .Assign && user.obj.isSome()) {
                    const target = _.tree.hir.exprs[user.obj.idx()];
                    if ((target.tag == .Ident || target.tag == .Dot) && target.atom.isSome()) return target.atom;
                }
            }
        }
        return own_name;
    }

    fn isDropped(value: ExprId): bool {
        const p = _.tree.bound.parentOfExpr(value);
        return p.tag == .Stmt && p.id != NONE_ID && _.tree.hir.stmts[@as(usize, p.id)].tag == .Expr;
    }
}

pub enum RegionKind: u8 { Function, FunctionRunInPlace, FunctionRunPerElement, Loop, LoopHead }
pub struct OutlineRegion { kind: RegionKind, parent: u32?, start: u32, end: u32, runs_once: bool = false }
pub union(enum) Obstacle { None, Loop, Function: u32 }
pub struct CallByName { offset: u32, name: Atom }

pub struct OutlineCalls {
    regions: std.array_list.Managed(OutlineRegion),
    uses_of_exports: std.array_list.Managed(UseOfExport),
    callees: std.array_list.Managed(Callee),
    names_of_functions: std.array_list.Managed(Atom),
    own_calls: std.array_list.Managed(u32),
    calls_by_name: std.array_list.Managed(CallByName),

    static fn init(allocator: std.mem.Allocator): OutlineCalls {
        return OutlineCalls{
            regions: std.array_list.Managed(OutlineRegion).init(allocator),
            uses_of_exports: std.array_list.Managed(UseOfExport).init(allocator),
            callees: std.array_list.Managed(Callee).init(allocator),
            names_of_functions: std.array_list.Managed(Atom).init(allocator),
            own_calls: std.array_list.Managed(u32).init(allocator),
            calls_by_name: std.array_list.Managed(CallByName).init(allocator),
        };
    }

    ~init() {
        _.regions.deinit();
        for (*u of _.uses_of_exports.items) u.~init();
        _.uses_of_exports.deinit();
        for (*c of _.callees.items) c.~init();
        _.callees.deinit();
        _.names_of_functions.deinit();
        _.own_calls.deinit();
        _.calls_by_name.deinit();
    }

    fn addNamesOfCalls(*_, ctx: *const CallAnalysisCtx, is_builtin_method_fn: *const fn ([]const u8) bool)! {
        const hir = ctx.tree.hir;
        let fi: u32 = 0;
        while (@as(usize, fi) < hir.fns.len) : (fi += 1) {
            if (hir.fns[@as(usize, fi)].body_tag != .None) {
                if (name := ctx.nameOfFunction(FnId{ raw: fi })) _.names_of_functions.append(name)?;
            }
        }
        let ei: u32 = 0;
        while (@as(usize, ei) < hir.exprs.len) : (ei += 1) {
            const eid = ExprId{ raw: ei };
            if (ctx.tree.kind(eid) != .Call) continue;
            const callee_expr = ctx.tree.callee(hir.exprs[eid.idx()].call_id);
            const cnode = hir.exprs[callee_expr.idx()];
            if (cnode.tag != .Ident && cnode.tag != .Dot) continue;
            if (f := ctx.functionWithParameter(callee_expr)) {
                if (!ctx.tree.isHandedOn(f)) _.own_calls.append(cnode.pos)?;
            } else if (!is_builtin_method_fn(ctx.nameOfMethod(callee_expr))) {
                _.calls_by_name.append(CallByName{ offset: if (cnode.tag == .Dot) cnode.name_pos else cnode.pos, name: cnode.atom })?;
            }
        }
    }

    fn findOwnCalls(*_, allocator: std.mem.Allocator, own_names: *const std.AutoHashMap(u32, void))! {
        for (item of _.calls_by_name.items) {
            if (own_names.contains(item.name.raw)) _.own_calls.append(item.offset)?;
        }
        _.calls_by_name.clearRetainingCapacity();
        if (_.own_calls.items.len > 1) {
            let offsets = std.array_list.Managed(u32).init(allocator);
            defer offsets.deinit();
            offsets.appendSlice(_.own_calls.items)?;
            let b = blocks.sortByOffset(u32, allocator, _.own_calls.items, offsets.items)?;
            b.~init();
        }
    }

    /// At the call of a parameter that the program passes, or of a name that it gives to a function and no built-in has.
    fn mayCallOwnFunction(offset: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.own_calls.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.own_calls.items[mid] < offset) { lo = mid + 1; } else if (_.own_calls.items[mid] > offset) { hi = mid; } else { return true; }
        }
        return false;
    }

    /// What may make the code at `offset` run more than once.
    fn obstacleAt(offset: u32): Obstacle {
        let cur: u32? = null;
        let idx: usize = 0;
        while (idx < _.regions.items.len) : (idx += 1) {
            const r = _.regions.items[idx];
            if (offset >= r.start && offset < r.end) cur = @as(u32, @intCast(idx));
        }
        while (c := cur) {
            const r = _.regions.items[@as(usize, c)];
            if (r.kind != .FunctionRunInPlace) return if (r.kind == .Function) Obstacle{ .Function = c } else Obstacle{ .Loop = {} };
            cur = r.parent;
        }
        return Obstacle{ .None = {} };
    }
}

struct ImporterRef { module_idx: usize, use_idx: usize }
struct ModuleRegionKey { module_idx: usize, region: u32 }
struct SettleCandidate { missing: u32, target: ModuleRegionKey }

/// Finds the functions that only code that runs once calls.
pub fn settle(allocator: std.mem.Allocator, outlines: []OutlineCalls?)! {
    let importers = std.AutoHashMap(u32, ImporterRef?).init(allocator);
    defer importers.deinit();

    let m_idx: usize = 0;
    while (m_idx < outlines.len) : (m_idx += 1) {
        if (outline := outlines[m_idx]) {
            let u_idx: usize = 0;
            while (u_idx < outline.uses_of_exports.items.len) : (u_idx += 1) {
                const u = outline.uses_of_exports.items[u_idx];
                const entry_val: ImporterRef? = if (u.callers != null) ImporterRef{ module_idx: m_idx, use_idx: u_idx } else null;
                importers.put(u.export_sym, if (importers.contains(u.export_sym)) null else entry_val)?;
            }
        }
    }

    let waiting = std.AutoHashMap(ModuleRegionKey, std.array_list.Managed(usize)).init(allocator);
    defer {
        let it = waiting.valueIterator();
        while (lst := it.next()) lst.deinit();
        waiting.deinit();
    }
    let candidates = std.array_list.Managed(SettleCandidate).init(allocator);
    defer candidates.deinit();
    let ready = std.array_list.Managed(ModuleRegionKey).init(allocator);
    defer ready.deinit();

    m_idx = 0;
    while (m_idx < outlines.len) : (m_idx += 1) {
        if (outline := outlines[m_idx]) {
            for (callee_item of outline.callees.items) {
                let caller_mod = m_idx;
                let callers_slice: []const u32 = callee_item.callers.items;
                if (exp := callee_item.export_sym) {
                    if (found := importers.get(exp)) {
                        if (imp := found) {
                            if (callee_item.callers.items.len > 0) continue;
                            caller_mod = imp.module_idx;
                            callers_slice = outlines[caller_mod].?.uses_of_exports.items[imp.use_idx].callers.?.items;
                        } else {
                            continue;
                        }
                    }
                }
                const region = switch (outline.obstacleAt(callee_item.start)) { .Function r => r, else => continue };
                if (callers_slice.len == 0) continue;
                let has_loop = false;
                let missing: u32 = 0;
                const caller_outline = outlines[caller_mod].?;
                for (c_off of callers_slice) {
                    switch (caller_outline.obstacleAt(c_off)) { .Loop => { has_loop = true; break; }, else => {} }
                }
                if (has_loop) continue;
                const cand_idx = candidates.items.len;
                for (c_off of callers_slice) {
                    switch (caller_outline.obstacleAt(c_off)) {
                        .Function caller_reg => {
                            missing += 1;
                            const key = ModuleRegionKey{ module_idx: caller_mod, region: caller_reg };
                            if (existing := waiting.getPtr(key)) {
                                existing.append(cand_idx)?;
                            } else {
                                let lst = std.array_list.Managed(usize).init(allocator);
                                errdefer lst.deinit();
                                lst.append(cand_idx)?;
                                waiting.put(key, move lst)?;
                            }
                        },
                        else => {},
                    }
                }
                const target_key = ModuleRegionKey{ module_idx: m_idx, region: region };
                if (missing == 0) ready.append(target_key)?;
                candidates.append(SettleCandidate{ missing: missing, target: target_key })?;
            }
        }
    }

    while (ready.items.len > 0) {
        const cur = ready.pop().?;
        if (*outline := outlines[cur.module_idx]) outline.regions.items[@as(usize, cur.region)].runs_once = true;
        if (kv := waiting.fetchRemove(cur)) {
            let waiters = kv.value;
            defer waiters.deinit();
            for (cand_idx of waiters.items) {
                candidates.items[cand_idx].missing -= 1;
                if (candidates.items[cand_idx].missing == 0) ready.append(candidates.items[cand_idx].target)?;
            }
        }
    }
}
