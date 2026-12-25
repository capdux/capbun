// Source: bun-v1.5.0 src/aot/report/outline/handovers.rs | Eco: decouple

import blocks from "../blocks.cp";
import tree_mod from "./tree.cp";
import calls_mod from "./calls.cp";
import values_mod from "./values.cp";

pub const TextSpan = tree_mod.TextSpan;
pub const ExprId = tree_mod.ExprId;
pub const CallId = tree_mod.CallId;
pub const FnId = tree_mod.FnId;
pub const SymbolId = tree_mod.SymbolId;
pub const Atom = tree_mod.Atom;
pub const Tree = tree_mod.Tree;
pub const NONE_ID = tree_mod.NONE_ID;
pub const Tracer = values_mod.Tracer;
pub const MAX_DEFINITIONS = values_mod.MAX_DEFINITIONS;

pub const MAX_RELAYS_FOLLOWED: usize = 3;
pub const MAX_RECIPIENTS_OF_PARAMETER: usize = 2;

pub const GLOBALS_THAT_ONLY_LOOK: [11][]const u8 = [
    "Array", "BigInt", "Boolean", "JSON", "Map", "Math", "Number", "Set", "String", "WeakMap", "WeakSet",
];
pub const STATIC_METHODS_THAT_ONLY_LOOK: [8][]const u8 = [
    "all", "entries", "freeze", "json", "keys", "ownKeys", "resolve", "values",
];
pub const STATIC_METHODS_THAT_CHANGE_SHAPE: [6][]const u8 = [
    "assign", "defineProperties", "defineProperty", "deleteProperty", "set", "setPrototypeOf",
];
const COLLECTION_METHODS: [20][]const u8 = [
    "add", "at", "clear", "concat", "delete", "entries", "every", "fill", "filter", "find",
    "findIndex", "forEach", "get", "has", "includes", "indexOf", "join", "keys", "map", "push",
];

fn strInSlice(list: []const []const u8, target: []const u8): bool {
    for (s of list) { if (std.mem.eql(u8, s, target)) return true; }
    return false;
}

pub fn isMethodOfCollection(name: []const u8): bool { return strInSlice(&COLLECTION_METHODS, name); }

/// The kinds that are more likely to be to blame come first.
pub enum HandoverKind: u8 {
    Decorator = 0, Cast = 1, Call = 2, Store = 3, StoreByKey = 4, Import = 5, Throw = 6, Builtin = 7, Console = 8,
}

pub union(enum) Subject { TypeNamedAt: u32, Field: Atom, ObjectLiteralAt: u32, ArrayLiteralAt: u32 }
pub struct RecipientArg { name: Atom, index: u32 }

pub struct Recipient {
    kind: HandoverKind, operation_at: u32, module_of_operation: u32?,
    is_behind_relay: bool, file_of_import: u32?, argument: RecipientArg?,
    static fn at(operation_at: u32, kind: HandoverKind): Recipient {
        return Recipient{ kind: kind, operation_at: operation_at, module_of_operation: null, is_behind_relay: false, file_of_import: null, argument: null };
    }
}

/// A place where objects may get into the hands of code that the compiler can't see.
pub struct Handover { at: u32, subject: Subject, to: Recipient }
pub struct ForeignCall { at: u32, file_of_import: u32?, method: Atom? }

/// A function of the program that hands over what it gets.
pub struct Relay {
    name: Atom,
    arg_start: u32,
    arg_end: u32,
    to: Recipient,
    fn containsArg(index: u32): bool { return index >= _.arg_start && index < _.arg_end; }
}

pub struct OffsetPair { first: u32, second: u32 }
pub struct FieldTypeEntry {
    field: Atom,
    names: std.array_list.Managed(u32),
    ~init() { _.names.deinit(); }
}

pub enum TypeNodeTag: u8 { Ref, Union, Array, Readonly, Object, Other }
pub struct TypeNode {
    tag: TypeNodeTag, pos: u32, last_name_pos: u32 = 0, has_name: bool = false,
    elem_ty: u32 = NONE_ID, list_start: u32 = 0, list_len: u32 = 0,
}
pub struct InterfaceDecl { name_pos: u32, members_start: u32, members_len: u32 }
pub struct AliasDecl { name_pos: u32, ty_id: u32 }
pub struct TypeMemberDecl { name_pos: u32 }
pub struct DecoratorEntry { expr: ExprId }

pub struct HandoverLinks {
    is_in_program: bool,
    export_file_by_expr: []const u32,
    export_file_by_import: []const u32,
    fn exportBehindMember(callee: ExprId): u32? {
        if (callee.idx() >= _.export_file_by_expr.len || _.export_file_by_expr[callee.idx()] == NONE_ID) return null;
        return _.export_file_by_expr[callee.idx()];
    }
    fn exportBehindImport(sym: SymbolId): u32? {
        if (sym.idx() >= _.export_file_by_import.len || _.export_file_by_import[sym.idx()] == NONE_ID) return null;
        return _.export_file_by_import[sym.idx()];
    }
}

pub struct HandoverMeta {
    type_nodes: []const TypeNode, type_ids: []const u32, interfaces: []const InterfaceDecl,
    aliases: []const AliasDecl, type_members: []const TypeMemberDecl, decorators: []const DecoratorEntry,
    fn_ret_ty: []const u32, as_expr_ty: []const u32, member_field_atoms: []const Atom, member_field_tys: []const u32,
}

pub fn namesInType(
    allocator: std.mem.Allocator,
    type_nodes: []const TypeNode,
    type_ids: []const u32,
    written: u32,
): std.array_list.Managed(u32)! {
    let names = std.array_list.Managed(u32).init(allocator);
    errdefer names.deinit();
    if (written != NONE_ID && @as(usize, written) < type_nodes.len) {
        let pending = std.array_list.Managed(u32).init(allocator);
        defer pending.deinit();
        pending.append(written)?;
        while (pending.items.len > 0) {
            const next = pending.pop().?;
            if (next == NONE_ID || @as(usize, next) >= type_nodes.len) continue;
            const tn = type_nodes[@as(usize, next)];
            if (tn.tag == .Ref) {
                if (tn.has_name) names.append(tn.last_name_pos)?;
                let i = @as(usize, tn.list_start);
                const e = i + @as(usize, tn.list_len);
                while (i < e && i < type_ids.len) : (i += 1) pending.append(type_ids[i])?;
            } else if (tn.tag == .Union) {
                let i = @as(usize, tn.list_start);
                const e = i + @as(usize, tn.list_len);
                while (i < e && i < type_ids.len) : (i += 1) pending.append(type_ids[i])?;
            } else if (tn.tag == .Array || tn.tag == .Readonly) {
                if (tn.elem_ty != NONE_ID) pending.append(tn.elem_ty)?;
            }
        }
    }
    return move names;
}

pub struct DeparturePair { expr: ExprId, to: Recipient }
pub struct HandoverResult {
    handovers: std.array_list.Managed(Handover),
    relays: std.array_list.Managed(Relay),
    fields_of_literals: std.array_list.Managed(OffsetPair),
    ~init() { _.handovers.deinit(); _.relays.deinit(); _.fields_of_literals.deinit(); }
}
struct SourceItem { at: u32, to: Recipient, source: TextSpan, is_whole: bool }

pub struct HandoverAnalyzer {
    allocator: std.mem.Allocator,
    tracer: *Tracer,
    hmeta: *const HandoverMeta,

    fn isOwnClass(name: ExprId): bool {
        if (sym := _.tracer.tree.symbolOf(name)) {
            if (sym.idx() < _.tracer.meta.symbol_meta.len) return _.tracer.meta.symbol_meta[sym.idx()].kind == .Class;
        }
        return false;
    }

    fn lastTokenPos(expr: ExprId): u32 {
        const node = _.tracer.tree.hir.exprs[expr.idx()];
        return if (node.tag == .Dot) node.name_pos else node.pos;
    }

    fn recipientOfArguments(site: CallId, links: *const HandoverLinks): Recipient? {
        const tree = _.tracer.tree;
        const callee_expr = tree.callee(site);
        let obj = callee_expr;
        let method: []const u8 = "";
        if (nm := tree.namedMember(callee_expr)) { obj = nm.object; method = nm.name; }
        const at = _.lastTokenPos(callee_expr);
        if (sym := tree.symbolOf(obj)) {
            if (sym.idx() < _.tracer.meta.symbol_meta.len && _.tracer.meta.symbol_meta[sym.idx()].kind == .Import) {
                let exp_file = links.exportBehindMember(callee_expr);
                if (exp_file == null) exp_file = links.exportBehindImport(sym);
                let rec = Recipient.at(at, .Import);
                rec.file_of_import = exp_file;
                return rec;
            }
        }
        const g = tree.global(obj);
        let kind: HandoverKind = .Builtin;
        if (g.len == 0) {
            if (tree.functionAt(callee_expr) != null || _.isOwnClass(callee_expr)) return null;
            kind = .Call;
        } else if (std.mem.eql(u8, g, "console")) {
            kind = .Console;
        } else if (strInSlice(&GLOBALS_THAT_ONLY_LOOK, g) || strInSlice(&STATIC_METHODS_THAT_ONLY_LOOK, method)) {
            return null;
        }
        return Recipient.at(at, kind);
    }

    fn changesShapeOfArgument(site: CallId): bool {
        const tree = _.tracer.tree;
        const nm_opt = tree.namedMember(tree.callee(site));
        if (nm_opt == null) return false;
        const nm = nm_opt.?;
        const g = tree.global(nm.object);
        if ((!std.mem.eql(u8, g, "Object") && !std.mem.eql(u8, g, "Reflect")) || !strInSlice(&STATIC_METHODS_THAT_CHANGE_SHAPE, nm.name)) {
            return false;
        }
        if (arg0 := tree.argument(site, 0)) {
            const k = tree.kind(arg0);
            if (k == .Object || k == .New) return false;
        }
        return true;
    }

    /// The call that gets the function, or the object literal that it's a method of.
    fn callThatGets(function: FnId): CallId? {
        const tree = _.tracer.tree;
        if (function.idx() >= tree.bound.fns.len) return null;
        const info = tree.bound.fns[function.idx()];
        if (info.owner_tag != .Expr || !info.owner_expr.isSome()) return null;
        let arg = info.owner_expr;
        while (true) {
            const p = tree.bound.parentOfExpr(arg);
            if (p.tag == .Prop && @as(usize, p.id) < tree.bound.prop_owner.len) {
                if (owner := tree.bound.prop_owner[@as(usize, p.id)].some()) { arg = owner; continue; }
                return null;
            }
            break;
        }
        if (cw := tree.callWith(arg)) return cw.site;
        return null;
    }

    /// What a value gives away: itself, or what it wraps.
    fn partsOf(value: ExprId): std.array_list.Managed(ExprId)! {
        const tree = _.tracer.tree;
        let out = std.array_list.Managed(ExprId).init(_.allocator);
        errdefer out.deinit();
        const node = tree.hir.exprs[tree.hir.skipTypeAssertions(value).idx()];
        if (node.tag == .Array) {
            let i = @as(usize, node.list_start);
            const e = i + @as(usize, node.list_len);
            while (i < e) : (i += 1) {
                const elem = tree.hir.expr_ids[i];
                const enode = tree.hir.exprs[elem.idx()];
                out.append(if (enode.tag == .Spread) enode.inner_expr else elem)?;
            }
        } else if (node.tag == .Object) {
            let i = @as(usize, node.list_start);
            const e = i + @as(usize, node.list_len);
            while (i < e) : (i += 1) {
                const v = _.tracer.meta.props[i].value;
                if (v.isSome()) out.append(v)?;
            }
        } else {
            const vnode = tree.hir.exprs[value.idx()];
            out.append(if (vnode.tag == .Spread) vnode.inner_expr else value)?;
        }
        return move out;
    }

    fn declaredSubjects(value_in: ExprId): std.array_list.Managed(Subject)! {
        const tree = _.tracer.tree;
        let out = std.array_list.Managed(Subject).init(_.allocator);
        errdefer out.deinit();
        let val = tree.hir.skipTypeAssertions(value_in);
        while (tree.kind(val) == .Index) val = tree.hir.skipTypeAssertions(tree.hir.exprs[val.idx()].obj);
        const vnode = tree.hir.exprs[val.idx()];
        if (vnode.tag == .Dot && vnode.atom.isSome()) {
            out.append(Subject{ .Field = vnode.atom })?;
        } else {
            let written: u32 = NONE_ID;
            if (sym := tree.symbolOf(val)) {
                if (sym.idx() < _.tracer.meta.symbol_meta.len) {
                    const smeta = _.tracer.meta.symbol_meta[sym.idx()];
                    if (smeta.decls_len > 0) {
                        const d = _.tracer.meta.decls[@as(usize, smeta.decls_start)];
                        if (d.is_var_param_req && d.pat.idx() < tree.bound.pat_parent.len) {
                            const pp = tree.bound.pat_parent[d.pat.idx()];
                            if (pp.tag == .Var && @as(usize, pp.id) < _.tracer.meta.var_decls.len) {
                                written = _.tracer.meta.var_decls[@as(usize, pp.id)].ty_id;
                            } else if (pp.tag == .Param && @as(usize, pp.id) < _.tracer.meta.params.len) {
                                written = _.tracer.meta.params[@as(usize, pp.id)].ty_id;
                            }
                        }
                    }
                }
            }
            let names = namesInType(_.allocator, _.hmeta.type_nodes, _.hmeta.type_ids, written)?;
            defer names.deinit();
            for (pos of names.items) out.append(Subject{ .TypeNamedAt = pos })?;
        }
        return move out;
    }

    fn nameCalled(site: CallId): Atom? {
        const tree = _.tracer.tree;
        const callee_expr = tree.callee(site);
        const node = tree.hir.exprs[callee_expr.idx()];
        if (node.tag == .Ident && node.atom.isSome()) return node.atom;
        if (node.tag == .Dot && node.atom.isSome()) {
            if (nm := tree.namedMember(callee_expr)) { if (!isMethodOfCollection(nm.name)) return node.atom; }
        }
        return null;
    }

    fn parameterAt(value_in: ExprId): u32? {
        const tree = _.tracer.tree;
        let val = tree.hir.skipTypeAssertions(value_in);
        while (tree.kind(val) == .Index) val = tree.hir.skipTypeAssertions(tree.hir.exprs[val.idx()].obj);
        if (sym := tree.symbolOf(val)) {
            if (sym.idx() < _.tracer.meta.symbol_meta.len) {
                const smeta = _.tracer.meta.symbol_meta[sym.idx()];
                if (smeta.decls_len == 1) {
                    const d = _.tracer.meta.decls[@as(usize, smeta.decls_start)];
                    if (d.pat.idx() < tree.bound.pat_parent.len) {
                        const pp = tree.bound.pat_parent[d.pat.idx()];
                        if (pp.tag == .Param && tree.isConstant(sym)) return pp.id;
                    }
                }
            }
        }
        return null;
    }

    fn findRelays(departures: *std.array_list.Managed(DeparturePair)): std.array_list.Managed(Relay)! {
        let relays = std.array_list.Managed(Relay).init(_.allocator);
        errdefer relays.deinit();
        let counts = std.AutoHashMap(u32, usize).init(_.allocator);
        defer counts.deinit();
        let pending_start: usize = 0;
        let pending_end: usize = departures.items.len;
        let round: usize = 0;
        while (round < MAX_RELAYS_FOLLOWED) : (round += 1) {
            const known = departures.items.len;
            let idx = pending_start;
            while (idx < pending_end) : (idx += 1) {
                const dep = departures.items[idx];
                if (dep.to.kind == .Call && dep.to.argument == null) continue;
                let relayed_to = dep.to;
                relayed_to.is_behind_relay = true;
                let parts = _.partsOf(dep.expr)?;
                defer parts.deinit();
                for (part of parts.items) {
                    if (param_id := _.parameterAt(part)) {
                        const next_count = (counts.get(param_id) ?? 0) + 1;
                        counts.put(param_id, next_count)?;
                        if (next_count > MAX_RECIPIENTS_OF_PARAMETER || @as(usize, param_id) >= _.tracer.meta.params.len) continue;
                        const param = _.tracer.meta.params[@as(usize, param_id)];
                        const arg_start = @as(u32, @intCast(param.index_in_fn));
                        const arg_end = if (param.is_rest) std.math.maxInt(u32) else arg_start + 1;
                        let sites = _.tracer.meta.call_ctx.callsOfFunction(_.allocator, param.fn_id)?;
                        defer sites.deinit();
                        for (site of sites.items) {
                            const args = _.tracer.tree.hir.callArgs(site);
                            let ai: u32 = 0;
                            while (@as(usize, ai) < args.len) : (ai += 1) {
                                if (ai >= arg_start && ai < arg_end) departures.append(DeparturePair{ expr: args[@as(usize, ai)], to: relayed_to })?;
                            }
                        }
                        if (fname := _.tracer.meta.call_ctx.nameOfFunction(param.fn_id)) {
                            relays.append(Relay{ name: fname, arg_start: arg_start, arg_end: arg_end, to: relayed_to })?;
                        }
                    }
                }
            }
            pending_start = known;
            pending_end = departures.items.len;
        }
        return move relays;
    }

    fn collectDepartures(links: *const HandoverLinks): std.array_list.Managed(DeparturePair)! {
        const tree = _.tracer.tree;
        let out = std.array_list.Managed(DeparturePair).init(_.allocator);
        errdefer out.deinit();
        let ei: u32 = 0;
        while (@as(usize, ei) < tree.hir.exprs.len) : (ei += 1) {
            const node = tree.hir.exprs[@as(usize, ei)];
            if (node.tag == .Call || node.tag == .New || node.tag == .TaggedTemplate) {
                const to_opt = _.recipientOfArguments(node.call_id, links);
                if (to_opt == null) continue;
                const to = to_opt.?;
                const called_name: Atom? = if (to.kind == .Call || to.kind == .Import) _.nameCalled(node.call_id) else null;
                const args = tree.hir.callArgs(node.call_id);
                let ai: u32 = 0;
                while (@as(usize, ai) < args.len) : (ai += 1) {
                    const arg_val = args[@as(usize, ai)];
                    let arg_to = to;
                    if (cn := called_name) arg_to.argument = RecipientArg{ name: cn, index: ai };
                    out.append(DeparturePair{ expr: arg_val, to: arg_to })?;
                    if (tree.kind(arg_val) == .Ident) {
                        if (func := tree.functionAt(arg_val)) {
                            if (_.tracer.meta.call_ctx.listLoopedOver(node.call_id, 0) == null) {
                                let res = tree.resultsOf(_.allocator, func)?;
                                defer res.deinit();
                                for (r of res.items) out.append(DeparturePair{ expr: r, to: to })?;
                            }
                        }
                    }
                }
            } else if (node.tag == .Assign) {
                if (m := tree.member(tree.hir.skipTypeAssertions(node.obj))) {
                    out.append(DeparturePair{ expr: node.inner_expr, to: Recipient.at(_.lastTokenPos(m.object), .Store) })?;
                }
            } else if (node.tag == .Fn) {
                if (site := _.callThatGets(node.fn_id)) {
                    if (_.tracer.meta.call_ctx.listLoopedOver(site, 0) == null) {
                        if (to := _.recipientOfArguments(site, links)) {
                            let res = tree.resultsOf(_.allocator, node.fn_id)?;
                            defer res.deinit();
                            for (r of res.items) out.append(DeparturePair{ expr: r, to: to })?;
                        }
                    }
                }
            }
        }
        for (st of tree.hir.stmts) {
            if (st.tag == .Throw && st.expr.isSome()) out.append(DeparturePair{ expr: st.expr, to: Recipient.at(st.start, .Throw) })?;
        }
        return move out;
    }

    fn mayBeFromOutside(*_, value: ExprId): bool! {
        let traced = _.tracer.trace(value, 0)?;
        defer traced.~init();
        switch (traced.source) {
            .Made e => {
                const node = _.tracer.tree.hir.exprs[e.idx()];
                return node.tag == .Call && _.tracer.tree.functionAt(_.tracer.tree.callee(node.call_id)) == null;
            },
            .Global => return true,
            else => return false,
        }
    }

    fn findHandovers(*_, links: *const HandoverLinks, class_name_at: *const fn (u32) u32?): HandoverResult! {
        const tree = _.tracer.tree;
        let handovers = std.array_list.Managed(Handover).init(_.allocator);
        errdefer handovers.deinit();
        for (dec_entry of _.hmeta.decorators) {
            const at = tree.hir.exprs[dec_entry.expr.idx()].pos;
            if (cls := class_name_at(at)) handovers.append(Handover{ at: at, subject: Subject{ .TypeNamedAt = cls }, to: Recipient.at(at, .Decorator) })?;
        }
        let ei: u32 = 0;
        while (@as(usize, ei) < tree.hir.exprs.len) : (ei += 1) {
            const node = tree.hir.exprs[@as(usize, ei)];
            if (node.tag == .As && node.inner_expr.isSome() && @as(usize, ei) < _.hmeta.as_expr_ty.len) {
                const ty_id = _.hmeta.as_expr_ty[@as(usize, ei)];
                if (ty_id != NONE_ID) {
                    let names = namesInType(_.allocator, _.hmeta.type_nodes, _.hmeta.type_ids, ty_id)?;
                    defer names.deinit();
                    if (names.items.len > 0 && _.mayBeFromOutside(node.inner_expr)?) {
                        const at = _.hmeta.type_nodes[@as(usize, ty_id)].pos;
                        for (npos of names.items) handovers.append(Handover{ at: at, subject: Subject{ .TypeNamedAt = npos }, to: Recipient.at(at, .Cast) })?;
                    }
                }
            }
        }
        for (vd of _.tracer.meta.var_decls) {
            if (vd.init_expr.isSome() && vd.ty_id != NONE_ID) {
                let names = namesInType(_.allocator, _.hmeta.type_nodes, _.hmeta.type_ids, vd.ty_id)?;
                defer names.deinit();
                if (names.items.len > 0 && _.mayBeFromOutside(vd.init_expr)?) {
                    const at = _.hmeta.type_nodes[@as(usize, vd.ty_id)].pos;
                    for (npos of names.items) handovers.append(Handover{ at: at, subject: Subject{ .TypeNamedAt = npos }, to: Recipient.at(at, .Cast) })?;
                }
            }
        }
        let departures = _.collectDepartures(links)?;
        defer departures.deinit();
        let relays = _.findRelays(*departures)?;
        errdefer relays.deinit();
        let sources = std.array_list.Managed(SourceItem).init(_.allocator);
        defer sources.deinit();
        for (dep of departures.items) {
            let parts = _.partsOf(dep.expr)?;
            defer parts.deinit();
            for (part of parts.items) {
                const at = tree.hir.exprs[part.idx()].pos;
                let subjects = _.declaredSubjects(part)?;
                defer subjects.deinit();
                if (tree.kind(part) == .This) { if (cls := class_name_at(at)) subjects.append(Subject{ .TypeNamedAt = cls })?; }
                let traced = _.tracer.trace(part, 0)?;
                defer traced.~init();
                switch (traced.source) {
                    .Made made => {
                        if (traced.depth_in_source != .InField) {
                            sources.append(SourceItem{ at: at, to: dep.to, source: tree.range(made), is_whole: traced.depth_in_source == .Outermost })?;
                        }
                    },
                    else => {},
                }
                for (subj of subjects.items) handovers.append(Handover{ at: at, subject: subj, to: dep.to })?;
            }
        }
        let objects = std.AutoHashMap(TextSpan, ExprId).init(_.allocator);
        defer objects.deinit();
        ei = 0;
        while (@as(usize, ei) < tree.hir.exprs.len) : (ei += 1) {
            const eid = ExprId{ raw: ei };
            const k = tree.kind(eid);
            if (k == .New || k == .Object || k == .Array) objects.put(tree.range(eid), eid)?;
        }
        values_mod.sortEntries(_.allocator, _.tracer.entries.items)?;
        let literals = std.AutoHashMap(u32, void).init(_.allocator);
        defer literals.deinit();
        let fields = std.array_list.Managed(OffsetPair).init(_.allocator);
        errdefer fields.deinit();
        for (src of sources.items) {
            let given = std.array_list.Managed(TextSpan).init(_.allocator);
            defer given.deinit();
            if (src.is_whole) given.append(src.source)?;
            let taken: usize = 0;
            for (fe of values_mod.entriesOf(_.tracer.entries.items, src.source)) {
                if (fe.kind.isMapped()) continue;
                if (taken >= MAX_DEFINITIONS) break;
                taken += 1;
                given.append(fe.value)?;
                let ntaken: usize = 0;
                for (ne of values_mod.entriesOf(_.tracer.entries.items, fe.value)) {
                    if (ne.kind.isMapped()) continue;
                    if (ntaken >= MAX_DEFINITIONS) break;
                    ntaken += 1;
                    given.append(ne.value)?;
                }
            }
            for (span of given.items) {
                if (obj := objects.get(span)) {
                    const onode = tree.hir.exprs[obj.idx()];
                    if (onode.tag == .New) {
                        handovers.append(Handover{ at: src.at, subject: Subject{ .TypeNamedAt = _.lastTokenPos(tree.callee(onode.call_id)) }, to: src.to })?;
                    } else if (onode.tag == .Object) {
                        handovers.append(Handover{ at: src.at, subject: Subject{ .ObjectLiteralAt = onode.pos }, to: src.to })?;
                        if (!literals.contains(obj.raw)) {
                            literals.put(obj.raw, {})?;
                            let pi = @as(usize, onode.list_start);
                            const pe = pi + @as(usize, onode.list_len);
                            while (pi < pe) : (pi += 1) {
                                const p = _.tracer.meta.props[pi];
                                if (p.key_is_name) fields.append(OffsetPair{ first: onode.pos, second: p.pos })?;
                            }
                        }
                    } else {
                        handovers.append(Handover{ at: src.at, subject: Subject{ .ArrayLiteralAt = onode.pos }, to: src.to })?;
                    }
                }
            }
        }
        if (fields.items.len > 1) {
            let keys = std.array_list.Managed(u32).init(_.allocator);
            defer keys.deinit();
            for (fp of fields.items) keys.append(fp.first)?;
            let b = blocks.sortByOffset(OffsetPair, _.allocator, fields.items, keys.items)?;
            b.~init();
        }
        return HandoverResult{ handovers: move handovers, relays: move relays, fields_of_literals: move fields };
    }
}

pub struct OutlineHandovers {
    names_of_functions: std.array_list.Managed(Atom),
    handovers: std.array_list.Managed(Handover),
    relays: std.array_list.Managed(Relay),
    foreign_calls: std.array_list.Managed(ForeignCall),
    calls_that_change_shapes: std.array_list.Managed(u32),
    fields_of_types: std.array_list.Managed(OffsetPair),
    types_of_fields: std.array_list.Managed(FieldTypeEntry),
    fields_of_literals: std.array_list.Managed(OffsetPair),

    static fn init(allocator: std.mem.Allocator): OutlineHandovers {
        return OutlineHandovers{
            names_of_functions: std.array_list.Managed(Atom).init(allocator), handovers: std.array_list.Managed(Handover).init(allocator),
            relays: std.array_list.Managed(Relay).init(allocator), foreign_calls: std.array_list.Managed(ForeignCall).init(allocator),
            calls_that_change_shapes: std.array_list.Managed(u32).init(allocator), fields_of_types: std.array_list.Managed(OffsetPair).init(allocator),
            types_of_fields: std.array_list.Managed(FieldTypeEntry).init(allocator), fields_of_literals: std.array_list.Managed(OffsetPair).init(allocator),
        };
    }

    ~init() {
        _.names_of_functions.deinit(); _.handovers.deinit(); _.relays.deinit(); _.foreign_calls.deinit();
        _.calls_that_change_shapes.deinit(); _.fields_of_types.deinit();
        for (*t of _.types_of_fields.items) t.~init();
        _.types_of_fields.deinit(); _.fields_of_literals.deinit();
    }

    fn addTypes(*_, allocator: std.mem.Allocator, hmeta: *const HandoverMeta)! {
        for (iface of hmeta.interfaces) {
            let i = @as(usize, iface.members_start);
            const e = i + @as(usize, iface.members_len);
            while (i < e && i < hmeta.type_members.len) : (i += 1) {
                _.fields_of_types.append(OffsetPair{ first: iface.name_pos, second: hmeta.type_members[i].name_pos })?;
            }
        }
        for (alias of hmeta.aliases) {
            if (alias.ty_id != NONE_ID && @as(usize, alias.ty_id) < hmeta.type_nodes.len) {
                const tn = hmeta.type_nodes[@as(usize, alias.ty_id)];
                if (tn.tag == .Object) {
                    let i = @as(usize, tn.list_start);
                    const e = i + @as(usize, tn.list_len);
                    while (i < e && i < hmeta.type_members.len) : (i += 1) {
                        _.fields_of_types.append(OffsetPair{ first: alias.name_pos, second: hmeta.type_members[i].name_pos })?;
                    }
                }
            }
        }
        let fi: usize = 0;
        while (fi < hmeta.member_field_atoms.len && fi < hmeta.member_field_tys.len) : (fi += 1) {
            let names = namesInType(allocator, hmeta.type_nodes, hmeta.type_ids, hmeta.member_field_tys[fi])?;
            _.types_of_fields.append(FieldTypeEntry{ field: hmeta.member_field_atoms[fi], names: move names })?;
        }
    }

    fn addForeignCalls(*_, allocator: std.mem.Allocator, analyzer: *const HandoverAnalyzer, links: *const HandoverLinks)! {
        const tree = analyzer.tracer.tree;
        let ei: u32 = 0;
        while (@as(usize, ei) < tree.hir.exprs.len) : (ei += 1) {
            const node = tree.hir.exprs[@as(usize, ei)];
            if (node.tag != .Call && node.tag != .New && node.tag != .TaggedTemplate) continue;
            if (tree.hir.calls[node.call_id.idx()].args_len == 0) continue;
            const callee_expr = tree.callee(node.call_id);
            if (tree.functionAt(callee_expr) != null || analyzer.isOwnClass(callee_expr)) continue;
            const to = analyzer.recipientOfArguments(node.call_id, links);
            const at = analyzer.lastTokenPos(callee_expr);
            let method_atom: Atom? = null;
            if (t := to) { if (t.kind == .Call && tree.kind(callee_expr) == .Dot) method_atom = tree.hir.exprs[callee_expr.idx()].atom; }
            _.foreign_calls.append(ForeignCall{ at: at, file_of_import: if (t := to) t.file_of_import else null, method: method_atom })?;
            if (analyzer.changesShapeOfArgument(node.call_id)) _.calls_that_change_shapes.append(at)?;
        }
        if (_.foreign_calls.items.len > 1) {
            let offsets = std.array_list.Managed(u32).init(allocator);
            defer offsets.deinit();
            for (fc of _.foreign_calls.items) offsets.append(fc.at)?;
            let b = blocks.sortByOffset(ForeignCall, allocator, _.foreign_calls.items, offsets.items)?;
            b.~init();
        }
    }

    fn followRelays(*_, relays_by_name: *const std.AutoHashMap(u32, std.array_list.Managed(Relay)))! {
        let pending_start: usize = 0;
        let pending_end: usize = _.handovers.items.len;
        let round: usize = 0;
        while (round < MAX_RELAYS_FOLLOWED) : (round += 1) {
            const known = _.handovers.items.len;
            let idx = pending_start;
            while (idx < pending_end) : (idx += 1) {
                const ho = _.handovers.items[idx];
                if (arg := ho.to.argument) {
                    if (list := relays_by_name.get(arg.name.raw)) {
                        for (rel of list.items) {
                            if (rel.containsArg(arg.index)) _.handovers.append(Handover{ at: ho.at, subject: ho.subject, to: rel.to })?;
                        }
                    }
                }
            }
            pending_start = known;
            pending_end = _.handovers.items.len;
        }
    }

    fn forgetOwnCalls(*_, own_files: *const std.AutoHashMap(u32, void), own_names: *const std.AutoHashMap(u32, void)) {
        let w: usize = 0;
        for (ho of _.handovers.items) {
            const is_own = if (f := ho.to.file_of_import) own_files.contains(f) else false;
            if (!is_own) { _.handovers.items[w] = ho; w += 1; }
        }
        _.handovers.shrinkRetainingCapacity(w);
        w = 0;
        for (fc of _.foreign_calls.items) {
            const is_own_file = if (f := fc.file_of_import) own_files.contains(f) else false;
            const is_own_method = if (m := fc.method) own_names.contains(m.raw) else false;
            if (!is_own_file && !is_own_method) { _.foreign_calls.items[w] = fc; w += 1; }
        }
        _.foreign_calls.shrinkRetainingCapacity(w);
    }

    fn forgetFieldsBut(*_, typed: *const std.AutoHashMap(u32, void)) {
        let w: usize = 0;
        for (ho of _.handovers.items) {
            let keep = true;
            switch (ho.subject) { .Field a => { if (!typed.contains(a.raw)) keep = false; }, else => {} }
            if (keep) { _.handovers.items[w] = ho; w += 1; }
        }
        _.handovers.shrinkRetainingCapacity(w);
    }

    /// At a call with arguments, unless the function may be the program's.
    fn isForeignCall(offset: u32): bool {
        let lo: usize = 0;
        let hi: usize = _.foreign_calls.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const at = _.foreign_calls.items[mid].at;
            if (at < offset) { lo = mid + 1; } else if (at > offset) { hi = mid; } else { return true; }
        }
        return false;
    }

    fn fieldsOfLiteralSlice(start: u32): []const OffsetPair {
        let lo: usize = 0;
        let hi: usize = _.fields_of_literals.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.fields_of_literals.items[mid].first < start) { lo = mid + 1; } else { hi = mid; }
        }
        const first = lo;
        hi = _.fields_of_literals.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (_.fields_of_literals.items[mid].first == start) { lo = mid + 1; } else { hi = mid; }
        }
        return _.fields_of_literals.items[first..lo];
    }
}

/// A name that two functions have doesn't tell which one is called.
pub fn collectRelays(allocator: std.mem.Allocator, outlines: []OutlineHandovers?): std.AutoHashMap(u32, std.array_list.Managed(Relay))! {
    let counts = std.AutoHashMap(u32, u32).init(allocator);
    defer counts.deinit();
    for (o_opt of outlines) {
        if (o := o_opt) {
            for (name of o.names_of_functions.items) counts.put(name.raw, (counts.get(name.raw) ?? 0) + 1)?;
        }
    }
    let by_name = std.AutoHashMap(u32, std.array_list.Managed(Relay)).init(allocator);
    errdefer {
        let it = by_name.valueIterator();
        while (lst := it.next()) lst.deinit();
        by_name.deinit();
    }
    let mod_idx: usize = 0;
    while (mod_idx < outlines.len) : (mod_idx += 1) {
        if (*o := outlines[mod_idx]) {
            for (rel of o.relays.items) {
                if ((counts.get(rel.name.raw) ?? 0) == 1) {
                    let r = rel;
                    r.to.module_of_operation = @as(u32, @intCast(mod_idx));
                    if (existing := by_name.getPtr(r.name.raw)) {
                        existing.append(r)?;
                    } else {
                        let lst = std.array_list.Managed(Relay).init(allocator);
                        errdefer lst.deinit();
                        lst.append(r)?;
                        by_name.put(r.name.raw, move lst)?;
                    }
                }
            }
            o.relays.clearRetainingCapacity();
        }
    }
    return move by_name;
}
