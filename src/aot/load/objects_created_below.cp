// Source: bun-v1.5.0 src/aot/load/objects_created_below.rs | Eco: decouple

pub type Atom = u32;
pub type SymbolId = u32;
pub type StmtId = u32;
pub type VarDeclId = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type PatId = u32;
pub type PropId = u32;
pub type FnId = u32;

pub const ATOM_NONE: Atom = 0;
pub const ATOM_PROTO: Atom = 1;
pub const ATOM_PROTOTYPE: Atom = 2;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;

pub enum TreeChange: u8 { Unchanged, Changed }
pub enum VarKind: u8 { Var, Let, Const }
pub enum Chain: u8 { No, Optional }
pub enum BinOp: u8 { Other, EqEqEq, NotEqEq }
pub enum PropKind: u8 { Init, Method, Get, Set }
pub enum Binding { Free, Symbol: SymbolId }
pub enum Decl { Var: PatId }
pub enum PropKey { Name: Atom, Computed }
pub enum Parent { File, Expr: ExprId, VarInit: VarDeclId, Prop: PropId, Stmt: StmtId, Other }

pub struct TextRange { start: u32 = 0, end: u32 = 0 }
pub struct IdSpan { start: u32 = 0, len: u32 = 0 }
pub struct CallNode { callee: ExprId, args: IdSpan, chain: Chain }
pub struct PropNode { kind: PropKind, key: PropKey, value: ExprId }
pub struct PatNode { kind: PatKind, pos: u32, end: u32 }
pub enum PatKind { Ident: Atom, Other }
pub struct VarDecl { pat: PatId, init: ExprId, kind: VarKind, loc: TextRange }

pub enum ExprKind {
    Ident: Atom, Null, True, False, Number: f64, String: Atom, Fn: FnId,
    Object: IdSpan, Call: CallId, New: CallId,
    Dot: struct { obj: ExprId, name: Atom, in_brackets: bool },
    Binary: struct { op: BinOp, left: ExprId, right: ExprId },
    Assign: struct { target: ExprId, value: ExprId },
    Other,
}

pub struct ExprNode { kind: ExprKind, pos: u32, end: u32 }
pub enum StmtKind { Expr: ExprId, Var: IdSpan, Block, If, Try, Other }
pub struct StmtNode { kind: StmtKind, pos: u32 }
pub struct AtomTable { entries: []const []const u8, fn bytes(atom: Atom): []const u8 { return _.entries[atom]; } }

pub struct HirFile {
    allocator: std.mem.Allocator, is_js_flag: bool, has_errors: bool, ran_out_of_stack: bool,
    has_with_bodies: bool, has_known_evaluations: bool, text: []const u8,
    body: std.array_list.Managed(StmtId), stmts: std.array_list.Managed(StmtNode),
    exprs: std.array_list.Managed(ExprNode), calls: std.array_list.Managed(CallNode),
    props: std.array_list.Managed(PropNode), pats: std.array_list.Managed(PatNode),
    var_decls: std.array_list.Managed(VarDecl), ids: std.array_list.Managed(u32),
    fn_count: u32, export_spec_count: u32,

    ~init() {
        _.body.deinit(); _.stmts.deinit(); _.exprs.deinit(); _.calls.deinit();
        _.props.deinit(); _.pats.deinit(); _.var_decls.deinit(); _.ids.deinit();
    }

    fn add_expr(*_, kind: ExprKind, pos: u32, end: u32): ExprId! {
        const id: ExprId = @intCast(_.exprs.items.len);
        _.exprs.append(ExprNode{ kind: kind, pos: pos, end: end })?;
        return id;
    }
    fn add_stmt(*_, kind: StmtKind, pos: u32): StmtId! {
        const id: StmtId = @intCast(_.stmts.items.len);
        _.stmts.append(StmtNode{ kind: kind, pos: pos })?;
        return id;
    }
    fn add_call(*_, call: CallNode): CallId! {
        const id: CallId = @intCast(_.calls.items.len);
        _.calls.append(call)?;
        return id;
    }
    fn add_var_decls(*_, decls: []const VarDecl): IdSpan! {
        const start: u32 = @intCast(_.var_decls.items.len);
        _.var_decls.appendSlice(decls)?;
        return IdSpan{ start: start, len: @intCast(decls.len) };
    }
    fn add_empty_fn(*_): FnId { const id = _.fn_count; _.fn_count += 1; return id; }
}

pub struct BoundInfo {
    runtime_computed: bool, has_eval_scopes: bool,
    expr_bindings: []const Binding, export_bindings: []const Binding,
    expr_parents: []const Parent, stmt_parents: []const Parent,
    var_stmt: []const StmtId?, prop_owner: []const ExprId?,
    store_targets: []const bool, pat_symbols: []const SymbolId,
    stable_symbols: []const bool, exported_pats: []const bool,

    fn binding(expr: ExprId): Binding { return _.expr_bindings[expr]; }
    fn exported_binding(spec: u32): Binding { return _.export_bindings[spec]; }
    fn parent_of_expr(expr: ExprId): Parent { return _.expr_parents[expr]; }
    fn parent_of_stmt(stmt: StmtId): Parent { return _.stmt_parents[stmt]; }
    fn is_store_target(expr: ExprId): bool { return _.store_targets[expr]; }
    fn declared_symbol(pat: PatId): SymbolId { return _.pat_symbols[pat]; }
    fn is_stable_binding(sym: SymbolId): bool { return _.stable_symbols[sym]; }
    fn is_exported_by_container(pat: PatId): bool { return _.exported_pats[pat]; }
}

struct CreatedSite { expr: ExprId, call: CallId }
struct ParentMatch { symbol: SymbolId, parent_expr: ExprId }

struct Prototype {
    statement: StmtId,
    declaration: VarDeclId,
    name: Atom,
    value: ExprId,
    above: SymbolId?,
    mentions: std.array_list.Managed(ExprId),
    created: std.array_list.Managed(CreatedSite),

    ~init() {
        _.mentions.deinit();
        _.created.deinit();
    }
}

struct Finder {
    allocator: std.mem.Allocator,
    atoms: *const AtomTable,
    hir: *const HirFile,
    bound: *const BoundInfo,

    fn is_literal_of_methods(literal: ExprId): bool {
        const props_span: IdSpan = switch (_.hir.exprs[literal].kind) {
            .Object s => s,
            else => return false,
        };
        let has_fn = false;
        let i: u32 = 0;
        while (i < props_span.len) : (i += 1) {
            const prop = _.hir.props.items[props_span.start + i];
            const is_fn = switch (_.hir.exprs.items[prop.value].kind) { .Fn => true, else => false };
            const is_const = switch (_.hir.exprs.items[prop.value].kind) {
                .Null, .True, .False, .Number, .String => true,
                else => false,
            };
            const valid_key = switch (prop.key) {
                .Name n => n != ATOM_PROTO,
                .Computed => false,
            };
            if ((prop.kind != .Method && prop.kind != .Init) || !valid_key || (!is_const && !is_fn)) {
                return false;
            }
            if (is_fn) has_fn = true;
        }
        return has_fn;
    }

    fn find_parent(call_id: CallId): ParentMatch? {
        const call = _.hir.calls.items[call_id];
        if (call.chain != .No || call.args.len != 1) return null;
        const dot = switch (_.hir.exprs.items[call.callee].kind) {
            .Dot d => d,
            else => return null,
        };
        if (dot.in_brackets) return null;
        const holder: Atom = switch (_.hir.exprs.items[dot.obj].kind) {
            .Ident h => h,
            else => return null,
        };
        if (!std.mem.eql(u8, _.atoms.bytes(dot.name), "create")
            || !std.mem.eql(u8, _.atoms.bytes(holder), "Object"))
        {
            return null;
        }
        switch (_.bound.binding(dot.obj)) {
            .Free => {},
            .Symbol => return null,
        }
        const parent_expr: ExprId = _.hir.ids.items[call.args.start];
        const is_ident = switch (_.hir.exprs.items[parent_expr].kind) { .Ident => true, else => false };
        if (!is_ident) return null;
        switch (_.bound.binding(parent_expr)) {
            .Symbol sym => return ParentMatch{ symbol: sym, parent_expr: parent_expr },
            .Free => return null,
        }
    }

    fn runs_once(expression: ExprId): bool {
        let parent = _.bound.parent_of_expr(expression);
        while (true) {
            switch (parent) {
                .File => return true,
                .Expr above => parent = _.bound.parent_of_expr(above),
                .VarInit decl => {
                    if (st := _.bound.var_stmt[decl]) parent = _.bound.parent_of_stmt(st) else return false;
                },
                .Prop prop => {
                    if (owner := _.bound.prop_owner[prop]) {
                        if (_.hir.props.items[prop].kind == .Init) {
                            parent = _.bound.parent_of_expr(owner);
                        } else return false;
                    } else return false;
                },
                .Stmt st => {
                    switch (_.hir.stmts.items[st].kind) {
                        .Expr, .Var, .Block, .If, .Try => parent = _.bound.parent_of_stmt(st),
                        else => return false,
                    }
                },
                .Other => return false,
            }
        }
    }

    fn may_read_prototype(mention: ExprId): bool {
        if (_.bound.is_store_target(mention)) return false;
        const parent = _.bound.parent_of_expr(mention);
        switch (parent) {
            .Prop prop => {
                if (_.hir.props.items[prop].kind != .Init) return false;
            },
            else => {},
        }
        if (_.runs_once(mention)) return true;
        const around: ExprId = switch (parent) { .Expr e => e, else => return false };
        switch (_.hir.exprs.items[around].kind) {
            .Binary b => return b.op == .EqEqEq || b.op == .NotEqEq,
            .Dot d => {
                if (d.obj != mention) return false;
                if (std.mem.eql(u8, _.atoms.bytes(d.name), "isPrototypeOf")) return true;
                switch (_.bound.parent_of_expr(around)) {
                    .Expr method => {
                        switch (_.hir.exprs.items[method].kind) {
                            .Dot md => {
                                if (md.obj != around) return false;
                                const mn = _.atoms.bytes(md.name);
                                return std.mem.eql(u8, mn, "call") || std.mem.eql(u8, mn, "apply");
                            },
                            else => return false,
                        }
                    },
                    else => return false,
                }
            },
            else => return false,
        }
    }

    fn find_created(): std.array_list.Managed(Prototype)! {
        let map = std.AutoHashMap(SymbolId, Prototype).init(_.allocator);
        defer {
            let it = map.valueIterator();
            while (p := it.next()) p.*.~init();
            map.deinit();
        }
        for (statement of _.hir.body.items) {
            const decl_span: IdSpan = switch (_.hir.stmts.items[statement].kind) {
                .Var s => s,
                else => continue,
            };
            let i: u32 = 0;
            while (i < decl_span.len) : (i += 1) {
                const decl_id: VarDeclId = decl_span.start + i;
                const decl = _.hir.var_decls.items[decl_id];
                if (decl.kind != .Const || decl.init == EXPR_NONE) continue;
                const name: Atom = switch (_.hir.pats.items[decl.pat].kind) { .Ident n => n, else => continue };
                let above: SymbolId? = null;
                switch (_.hir.exprs.items[decl.init].kind) {
                    .Call cid => { if (m := _.find_parent(cid)) above = m.symbol; },
                    else => {},
                }
                if (above == null && !_.is_literal_of_methods(decl.init)) continue;
                const sym = _.bound.declared_symbol(decl.pat);
                if (_.bound.is_stable_binding(sym) && !_.bound.is_exported_by_container(decl.pat)) {
                    const proto = Prototype{
                        statement: statement, declaration: decl_id, name: name, value: decl.init, above: above,
                        mentions: std.array_list.Managed(ExprId).init(_.allocator),
                        created: std.array_list.Managed(CreatedSite).init(_.allocator),
                    };
                    map.put(sym, move proto)?;
                }
            }
        }
        let result = std.array_list.Managed(Prototype).init(_.allocator);
        errdefer { for (*p of result.items) p.~init(); result.deinit(); }
        if (map.count() == 0) return result;

        let parents = std.AutoHashMap(ExprId, void).init(_.allocator);
        defer parents.deinit();
        let ei: u32 = 0;
        while (ei < _.hir.exprs.items.len) : (ei += 1) {
            switch (_.hir.exprs.items[ei].kind) {
                .Ident => {
                    switch (_.bound.binding(ei)) {
                        .Symbol sym => { if (p := map.getPtr(sym)) p.mentions.append(ei)?; },
                        .Free => {},
                    }
                },
                .Call cid => {
                    if (m := _.find_parent(cid)) {
                        if (p := map.getPtr(m.symbol)) {
                            p.created.append(CreatedSite{ expr: ei, call: cid })?;
                            parents.put(m.parent_expr, undefined)?;
                        }
                    }
                },
                else => {},
            }
        }
        let si: u32 = 0;
        while (si < _.hir.export_spec_count) : (si += 1) {
            switch (_.bound.exported_binding(si)) {
                .Symbol sym => { if (kv := map.fetchRemove(sym)) { let v = kv.value; v.~init(); } },
                .Free => {},
            }
        }
        let to_remove = std.array_list.Managed(SymbolId).init(_.allocator);
        defer to_remove.deinit();
        let it = map.iterator();
        while (entry := it.next()) {
            const proto = entry.value_ptr;
            let write_idx: usize = 0;
            for (m of proto.mentions.items) {
                if (!parents.contains(m)) { proto.mentions.items[write_idx] = m; write_idx += 1; }
            }
            proto.mentions.items.len = write_idx;
            let valid = proto.created.items.len > 0;
            if (valid) {
                for (m of proto.mentions.items) {
                    if (!_.may_read_prototype(m)) { valid = false; break; }
                }
            }
            if (!valid) to_remove.append(entry.key_ptr.*)?;
        }
        for (sym of to_remove.items) {
            if (kv := map.fetchRemove(sym)) { let v = kv.value; v.~init(); }
        }
        while (true) {
            let orphan: SymbolId? = null;
            let oit = map.iterator();
            while (entry := oit.next()) {
                if (above := entry.value_ptr.above) {
                    if (!map.contains(above)) { orphan = entry.key_ptr.*; break; }
                }
            }
            if (sym := orphan) {
                if (kv := map.fetchRemove(sym)) { let v = kv.value; v.~init(); }
            } else break;
        }
        let fit = map.iterator();
        while (entry := fit.next()) {
            result.append(entry.value_ptr.*)?;
            entry.value_ptr.mentions = std.array_list.Managed(ExprId).init(_.allocator);
            entry.value_ptr.created = std.array_list.Managed(CreatedSite).init(_.allocator);
        }
        return result;
    }
}

pub fn is_created_below(hir: *const HirFile, expression: ExprId): bool {
    const written = hir.exprs.items[expression];
    const is_new = switch (written.kind) { .New => true, else => false };
    return is_new && written.pos <= hir.text.len && std.mem.startsWith(u8, hir.text[written.pos..], "Object");
}

pub fn written_name_of_prototype(hir: *const HirFile, expression: ExprId): ExprId? {
    const read = hir.exprs.items[expression];
    switch (read.kind) {
        .Dot d => {
            if (d.name == ATOM_PROTOTYPE) {
                const written = hir.exprs.items[d.obj];
                if (written.pos == read.pos && written.end == read.end) return d.obj;
            }
            return null;
        },
        else => return null,
    }
}

pub fn construct_objects_created_below(
    allocator: std.mem.Allocator,
    atoms: *const AtomTable,
    hir: *HirFile,
    bound: *const BoundInfo,
): TreeChange! {
    if (!hir.is_js_flag || hir.has_errors || hir.ran_out_of_stack || hir.has_with_bodies
        || hir.has_known_evaluations || !bound.runtime_computed || bound.has_eval_scopes)
    {
        return .Unchanged;
    }
    const finder = Finder{ allocator: allocator, atoms: atoms, hir: hir, bound: bound };
    let prototypes = finder.find_created()?;
    defer { for (*p of prototypes.items) p.~init(); prototypes.deinit(); }
    if (prototypes.items.len == 0) return .Unchanged;

    let statements = std.array_list.Managed(StmtId).init(allocator);
    defer statements.deinit();
    let written = std.array_list.Managed(VarDecl).init(allocator);
    defer written.deinit();

    for (statement of hir.body.items) {
        statements.append(statement)?;
        const decl_span: IdSpan = switch (hir.stmts.items[statement].kind) { .Var s => s, else => continue };
        let has_match = false;
        for (p of prototypes.items) { if (p.statement == statement) { has_match = true; break; } }
        if (!has_match) continue;
        written.clearRetainingCapacity();
        let is_first = true;
        let j: u32 = 0;
        while (j < decl_span.len) : (j += 1) {
            const decl_id: VarDeclId = decl_span.start + j;
            const held = hir.var_decls.items[decl_id];
            written.append(held)?;
            let matched: (*const Prototype)? = null;
            for (*p of prototypes.items) { if (p.declaration == decl_id) { matched = p; break; } }
            const proto = matched ?? continue;
            const at = hir.pats.items[held.pat].end;
            const val_node = hir.exprs.items[proto.value];
            const fn_id = hir.add_empty_fn();
            const fn_expr = hir.add_expr(ExprKind{ Fn: fn_id }, at, at)?;
            written.items[written.items.len - 1].init = fn_expr;
            written.items[written.items.len - 1].loc.end = at;
            const declared = StmtKind{ Var: hir.add_var_decls(written.items)? };
            written.clearRetainingCapacity();
            if (is_first) {
                hir.stmts.items[statement].kind = declared;
            } else {
                statements.append(hir.add_stmt(declared, at)?)?;
            }
            is_first = false;
            const obj = hir.add_expr(ExprKind{ Ident: proto.name }, val_node.pos, val_node.pos)?;
            const target = hir.add_expr(ExprKind{ Dot: .{ obj: obj, name: ATOM_PROTOTYPE, in_brackets: false } }, val_node.pos, val_node.pos)?;
            const assign = hir.add_expr(ExprKind{ Assign: .{ target: target, value: proto.value } }, val_node.pos, val_node.end)?;
            statements.append(hir.add_stmt(StmtKind{ Expr: assign }, val_node.pos)?)?;
        }
        if (written.items.len > 0) {
            const at = hir.pats.items[written.items[0].pat].pos;
            const declared = StmtKind{ Var: hir.add_var_decls(written.items)? };
            statements.append(hir.add_stmt(declared, at)?)?;
        }
    }
    for (proto of prototypes.items) {
        for (site of proto.created.items) {
            const call_node = hir.calls.items[site.call];
            const parent_expr: ExprId = hir.ids.items[call_node.args.start];
            const ctor = hir.add_call(CallNode{ callee: parent_expr, args: IdSpan{}, chain: call_node.chain })?;
            hir.exprs.items[site.expr].kind = ExprKind{ New: ctor };
        }
        for (mention of proto.mentions.items) {
            const orig = hir.exprs.items[mention];
            const obj = hir.add_expr(orig.kind, orig.pos, orig.end)?;
            hir.exprs.items[mention].kind = ExprKind{ Dot: .{ obj: obj, name: ATOM_PROTOTYPE, in_brackets: false } };
        }
    }
    hir.body.clearRetainingCapacity();
    hir.body.appendSlice(statements.items)?;
    return .Changed;
}
