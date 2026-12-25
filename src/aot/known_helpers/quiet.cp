// Source: bun-v1.5.0 src/aot/known_helpers/quiet.rs | Eco: decouple

import table from "../builtins/table.cp";

pub const BuiltinId = table.BuiltinId;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinKind = table.BuiltinKind;
pub const MemberLookup = table.MemberLookup;
pub const Mutability = table.Mutability;
pub const Origin = table.Origin;

// --- Decoupled bun_sema & builtins interface types ---
pub struct Atom { raw: u32 = 0, static const NONE: Atom = Atom{ raw: 0xFFFF_FFFF }; fn eql(other: Atom): bool { return _.raw == other.raw; } }
pub const KNOWN_PROTO: Atom = Atom{ raw: 1 };
pub const KNOWN_UNDEFINED: Atom = Atom{ raw: 2 };
pub const KNOWN_CALL: Atom = Atom{ raw: 3 };
pub struct Interner { entries: []const ([]const u8), fn bytes(atom: Atom): []const u8 { return if (usize(atom.raw) < _.entries.len) _.entries[usize(atom.raw)] else ""; } }

pub struct SymbolId { raw: u32 = 0, static const NONE: SymbolId = SymbolId{ raw: 0xFFFF_FFFF }; fn is_none(): bool { return _.raw == 0xFFFF_FFFF; } fn eql(other: SymbolId): bool { return _.raw == other.raw; } }
pub struct ExprId { raw: u32 = 0, static const NONE: ExprId = ExprId{ raw: 0xFFFF_FFFF }; fn is_none(): bool { return _.raw == 0xFFFF_FFFF; } fn is_some(): bool { return _.raw != 0xFFFF_FFFF; } fn idx(): usize { return usize(_.raw); } }
pub struct StmtId { raw: u32 = 0, static const NONE: StmtId = StmtId{ raw: 0xFFFF_FFFF }; fn is_none(): bool { return _.raw == 0xFFFF_FFFF; } fn is_some(): bool { return _.raw != 0xFFFF_FFFF; } fn idx(): usize { return usize(_.raw); } }
pub struct FnId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } fn eql(other: FnId): bool { return _.raw == other.raw; } }
pub struct CallId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct PropId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct PatId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct PatPropId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct PatElemId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct VarDeclId { raw: u32 = 0, static const NONE: VarDeclId = VarDeclId{ raw: 0xFFFF_FFFF }; fn is_none(): bool { return _.raw == 0xFFFF_FFFF; } fn is_some(): bool { return _.raw != 0xFFFF_FFFF; } fn idx(): usize { return usize(_.raw); } }
pub struct ParamId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct SwitchCaseId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct BranchesId { raw: u32 = 0, fn idx(): usize { return usize(_.raw); } }
pub struct SpanRange { start: u32 = 0, len: u32 = 0, fn is_empty(): bool { return _.len == 0; } }
pub struct IdList { start: u32 = 0, len: u32 = 0, fn is_empty(): bool { return _.len == 0; } }

pub enum CommonJsVariable: u8 { Exports, Module, Require, Filename, Dirname }
pub enum Parent: u8 { File, Other }
pub enum Chain: u8 { No, Optional, Continuing }
pub enum VarKind: u8 { Var, Let, Const, Using, AwaitUsing }
pub enum PropKind: u8 { Init, Shorthand, Method, Getter, Setter, Spread }
pub enum FnKind: u8 { Decl, Expr, Arrow, Method, Getter, Setter, Constructor, Other }
pub enum UnOp: u8 { Not, Void, Typeof, Minus, Plus, BitNot, Delete }
pub enum BinOp: u8 { And, Or, Nullish, Comma, EqEq, NotEq, EqEqEq, NotEqEq, Add, Sub, Mul, Div, Mod, Lt, Le, Gt, Ge, BitAnd, BitOr, BitXor, Shl, Shr, UShr, In, InstanceOf, Pow }

pub struct Flags {
    bits: u32 = 0,
    static const ASYNC: u32 = 1;
    static const GENERATOR: u32 = 2;
    static const REST: u32 = 4;
    fn contains(mask: u32): bool { return (_.bits & mask) == mask; }
    fn intersects(mask: u32): bool { return (_.bits & mask) != 0; }
}

pub union(enum) Binding { Symbol: SymbolId, CommonJs: CommonJsVariable, Arguments: u32, Free: void }
pub union(enum) BindingInitializer { None: void, Expression: ExprId, Other: void }
pub union(enum) NodeData { Expr: ExprId, Stmt: StmtId }
pub union(enum) PropKey { None: void, Name: Atom, Private: Atom, Computed: ExprId }
pub union(enum) MemberKey { Name: Atom, PrivateName: Atom, Computed: ExprId }
pub struct MemberKeyResult { object: ExprId, key: MemberKey }
pub struct PlainMemberResult { object: ExprId, name: Atom }
pub struct Branches { yes: ExprId, no: ExprId }
pub union(enum) PatKind { Missing: void, Ident: Atom, Object: SpanRange, Array: SpanRange }
pub union(enum) FnBody { None: void, Expr: ExprId, Block: IdList }
pub struct ExprDotData { obj: ExprId, name: Atom, chain: Chain }
pub struct ExprIndexData { obj: ExprId, index: ExprId, chain: Chain }
pub struct ExprUnaryData { op: UnOp, operand: ExprId }
pub struct ExprBinaryData { op: BinOp, left: ExprId, right: ExprId }
pub struct ExprAssignData { op: BinOp?, target: ExprId, value: ExprId }
pub struct ExprCondData { test: ExprId, branches: BranchesId }
pub struct ExprRegexData { pattern: Atom, flags: Atom }
pub struct ExprYieldData { value: ExprId, star: bool }

pub union(enum) ExprKind {
    Missing: void, This: void, Null: void, True: void, False: void, Number: u32, String: Atom, BigInt: Atom,
    Regex: ExprRegexData, Template: IdList, Ident: Atom, ImportMeta: void, Fn: FnId, Dot: ExprDotData,
    Index: ExprIndexData, Unary: ExprUnaryData, Binary: ExprBinaryData, Assign: ExprAssignData,
    Cond: ExprCondData, Object: SpanRange, Array: IdList, Call: CallId, New: CallId, Spread: ExprId,
    Await: ExprId, Yield: ExprYieldData, NewTarget: u32, Other: void,
}

pub struct StmtIfData { test: ExprId, yes: StmtId, no: StmtId }
pub struct StmtForData { init: StmtId, test: ExprId, update: ExprId, body: StmtId }
pub struct StmtForInData { left: StmtId, expr: ExprId, body: StmtId }
pub struct StmtForOfData { left: StmtId, expr: ExprId, body: StmtId, is_await: bool }
pub struct StmtWhileData { test: ExprId, body: StmtId }
pub struct StmtSwitchData { expr: ExprId, cases: SpanRange }
pub struct StmtTryData { block: StmtId, param: VarDeclId, handler: StmtId, finalizer: StmtId }
pub struct StmtLabeledData { label: Atom, body: StmtId }

pub union(enum) StmtKind {
    Empty: void, Debugger: void, Directive: Atom, Fn: FnId, Class: u32, Interface: void, TypeAlias: void,
    Import: void, ExportNamed: void, ExportStar: void, ExportAsNamespace: void, ExportDefault: ExprId,
    Var: SpanRange, Expr: ExprId, Return: ExprId, If: StmtIfData, For: StmtForData, ForIn: StmtForInData,
    ForOf: StmtForOfData, While: StmtWhileData, DoWhile: StmtWhileData, Block: IdList, Switch: StmtSwitchData,
    Try: StmtTryData, Throw: ExprId, Break: Atom, Continue: Atom, Labeled: StmtLabeledData, Other: void,
}

pub struct ExprNode { kind: ExprKind, skip_target: ExprId = ExprId.NONE }
pub struct StmtNode { kind: StmtKind, start: u32 = 0 }
pub struct PatNode { kind: PatKind, pos: u32 = 0 }
pub struct ParamNode { pat: PatId, default_expr: ExprId, flags: Flags }
pub struct PropNode { kind: PropKind, key: PropKey, value: ExprId, is_proto_setter_flag: bool = false }
pub struct PatPropNode { key: PropKey, value: PatId, default_expr: ExprId, is_rest: bool }
pub struct PatElemNode { pat: PatId, default_expr: ExprId, is_rest: bool }
pub struct VarDeclNode { kind: VarKind, pat: PatId, init: ExprId }
pub struct CallNode { callee: ExprId, args: IdList, chain: Chain }
pub struct SwitchCaseNode { test: ExprId, body: IdList }
pub struct FnNode { kind: FnKind, name: Atom, params: SpanRange, body: FnBody, flags: Flags }

pub struct HirFile {
    exprs: []const ExprNode, stmts: []const StmtNode, pats: []const PatNode, params: []const ParamNode,
    props: []const PropNode, pat_props: []const PatPropNode, pat_elems: []const PatElemNode,
    var_decls: []const VarDeclNode, calls: []const CallNode, switch_cases: []const SwitchCaseNode,
    fns: []const FnNode, branches_list: []const Branches, numbers: []const f64,
    expr_ids: []const ExprId, stmt_ids: []const StmtId, template_atom_ids: []const Atom,
    body: IdList, has_errors: bool = false, has_parse_diagnostics: bool = false,

    fn skip_type_assertions(expression: ExprId): ExprId {
        let cur = expression;
        while (!cur.is_none() && cur.idx() < _.exprs.len) {
            const next = _.exprs[cur.idx()].skip_target;
            if (next.is_none()) break;
            cur = next;
        }
        return cur;
    }

    fn member_key(expression: ExprId): MemberKeyResult? {
        if (expression.is_none() || expression.idx() >= _.exprs.len) return null;
        return switch (_.exprs[expression.idx()].kind) {
            .Dot d => MemberKeyResult{ object: d.obj, key: MemberKey{ Name: d.name } },
            .Index ix => MemberKeyResult{ object: ix.obj, key: MemberKey{ Computed: ix.index } },
            else => null,
        };
    }

    fn expr_slice(list: IdList): []const ExprId {
        const s = usize(list.start); const e = s + usize(list.len);
        return if (e <= _.expr_ids.len) _.expr_ids[s..e] else _.expr_ids[0..0];
    }

    fn stmt_slice(list: IdList): []const StmtId {
        const s = usize(list.start); const e = s + usize(list.len);
        return if (e <= _.stmt_ids.len) _.stmt_ids[s..e] else _.stmt_ids[0..0];
    }

    fn branches(id: BranchesId): Branches { return _.branches_list[id.idx()]; }
}

pub struct Bound {
    expr_bindings: []const Binding, expr_dynamic: []const bool, expr_stmt: []const (StmtId?),
    stmt_parent: []const Parent, stable_symbols: []const bool, symbol_inits: []const BindingInitializer,
    import_meta_modified: bool = false, eval_visible_symbols: []const bool,
    declared_fn_symbols: []const SymbolId, declared_pat_symbols: []const SymbolId,
    symbol_code_unit_fn: []const (FnId?),

    fn dynamic_lookup_scope(node: NodeData): u32? {
        return switch (node) {
            .Expr e => if (e.idx() < _.expr_dynamic.len && _.expr_dynamic[e.idx()]) 1 else null,
            .Stmt => null,
        };
    }
    fn binding(name: ExprId): Binding { return if (name.idx() < _.expr_bindings.len) _.expr_bindings[name.idx()] else Binding{ Free: {} }; }
    fn statement_of_expr(expression: ExprId): StmtId? { return if (expression.idx() < _.expr_stmt.len) _.expr_stmt[expression.idx()] else null; }
    fn parent_of_stmt(statement: StmtId): Parent { return if (statement.idx() < _.stmt_parent.len) _.stmt_parent[statement.idx()] else .Other; }
    fn import_meta_may_be_modified(): bool { return _.import_meta_modified; }
    fn is_stable_binding(symbol: SymbolId): bool { return usize(symbol.raw) < _.stable_symbols.len && _.stable_symbols[usize(symbol.raw)]; }
    fn binding_initializer(symbol: SymbolId): BindingInitializer { return if (usize(symbol.raw) < _.symbol_inits.len) _.symbol_inits[usize(symbol.raw)] else BindingInitializer{ None: {} }; }
    fn is_visible_to_eval(symbol: SymbolId): bool { return usize(symbol.raw) < _.eval_visible_symbols.len && _.eval_visible_symbols[usize(symbol.raw)]; }
}

pub union(enum) FoldConstant { Undefined: void, Null: void, Boolean: bool, Number: f64, Other: void }
pub union(enum) Decision { Unknown: void, Constant: FoldConstant, Other: void }

pub struct Decisions {
    dead_exprs: []const bool, dead_stmts: []const bool, expr_decisions: []const Decision,
    fn is_dead_expr(expression: ExprId): bool { return expression.idx() < _.dead_exprs.len && _.dead_exprs[expression.idx()]; }
    fn is_dead_stmt(statement: StmtId): bool { return statement.idx() < _.dead_stmts.len && _.dead_stmts[statement.idx()]; }
    fn decision(expression: ExprId): Decision { return if (expression.idx() < _.expr_decisions.len) _.expr_decisions[expression.idx()] else Decision{ Unknown: {} }; }
}

pub struct ResolvedBuiltins {
    expr_builtins: []const (BuiltinId?), unlocked: []const bool,
    fn builtin_of_expression(expression: ExprId): BuiltinId? { return if (expression.idx() < _.expr_builtins.len) _.expr_builtins[expression.idx()] else null; }
    fn is_unlocked(id: BuiltinId): bool { const ix = id.index(); return ix < _.unlocked.len && _.unlocked[ix]; }
}

pub struct BuiltinAtomPair { holder: BuiltinId, name: Atom }

pub struct Quiet {
    atoms: *const Interner, hir: *const HirFile, bound: *const Bound, decisions: *const Decisions,
    builtins: *const ResolvedBuiltins, allows_reads_of_open_globals: bool,
    /// The exports of a module in a wrapper, whose body begins with the head.
    exports_parameter: SymbolId?, runs_nothing: *const fn (CallId) bool,

    fn find_locked_builtin(expression: ExprId): BuiltinId? {
        const expr = _.hir.skip_type_assertions(expression);
        if (expr.is_none() || expr.idx() >= _.hir.exprs.len) return null;
        let found: BuiltinId = undefined;
        switch (_.hir.exprs[expr.idx()].kind) {
            .Ident name => {
                if (is_global_name(_.bound, expr)) {
                    const bn = table.find_name(_.atoms.bytes(name)) ?? return null;
                    found = table.global(bn) ?? return null;
                } else {
                    const pm = plain_member(_.hir, expr) ?? return null;
                    const holder = _.find_locked_builtin(pm.object) ?? return null;
                    return _.find_locked_member(holder, pm.name);
                }
            },
            else => {
                const pm = plain_member(_.hir, expr) ?? return null;
                const holder = _.find_locked_builtin(pm.object) ?? return null;
                return _.find_locked_member(holder, pm.name);
            },
        }
        return if (_.is_fixed_value(found)) found else null;
    }

    fn find_locked_member(holder: BuiltinId, name: Atom): BuiltinId? {
        const bn = table.find_name(_.atoms.bytes(name)) ?? return null;
        return switch (table.member(holder, bn)) {
            .Found found => if (_.is_fixed_value(found)) found else null,
            else => null,
        };
    }

    fn is_fixed_value(builtin: BuiltinId): bool {
        const ent = table.entry(builtin);
        return ent.mutability == .AlwaysLocked && ent.kind != .Accessor && !_.builtins.is_unlocked(builtin);
    }

    fn names_locked_object(expression: ExprId): bool {
        if (found := _.find_locked_builtin(expression)) {
            const k = table.entry(found).kind;
            return k != .Accessor && k != .DataProperty && k != .Constant && k != .NativeBinding;
        }
        return false;
    }

    fn is_this_of_file(expression: ExprId): bool {
        const expr = _.hir.skip_type_assertions(expression);
        if (expr.is_none() || expr.idx() >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[expr.idx()].kind) { .This => is_in_statement_of_file(_.bound, expr), else => false };
    }

    fn is_untouched_exports(expression: ExprId): bool {
        const expr = _.hir.skip_type_assertions(expression);
        if (expr.is_none() || expr.idx() >= _.hir.exprs.len) return false;
        const names_exports = switch (_.bound.binding(expr)) {
            .CommonJs variable => variable == .Exports,
            .Symbol sym => if (ep := _.exports_parameter) ep.eql(sym) else false,
            else => false,
        };
        const is_ident = switch (_.hir.exprs[expr.idx()].kind) { .Ident => true, else => false };
        return (is_ident && names_exports && has_fixed_binding(_.bound, expr)) || _.is_this_of_file(expr);
    }

    fn is_quiet_name(expression: ExprId, name: Atom): bool {
        if (!has_fixed_binding(_.bound, expression)) return false;
        return switch (_.bound.binding(expression)) {
            .Symbol, .CommonJs => true,
            .Arguments => false,
            .Free => name.eql(KNOWN_UNDEFINED) || _.allows_reads_of_open_globals || _.find_locked_builtin(expression) != null,
        };
    }

    fn is_path_from_global(expression: ExprId): bool {
        const expr = _.hir.skip_type_assertions(expression);
        if (expr.is_none() || expr.idx() >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[expr.idx()].kind) {
            .ImportMeta => true,
            .Ident => is_global_name(_.bound, expr),
            else => if (pm := plain_member(_.hir, expr)) _.is_path_from_global(pm.object) else false,
        };
    }

    fn is_quiet_member(expression: ExprId): bool {
        if (pm := plain_member(_.hir, expression)) {
            return _.find_locked_builtin(expression) != null
                || _.is_untouched_exports(pm.object)
                || (_.allows_reads_of_open_globals && _.is_path_from_global(pm.object));
        }
        return false;
    }

    fn is_quiet_literal(properties: SpanRange): bool {
        let i: u32 = 0;
        while (i < properties.len) : (i += 1) {
            const prop = _.hir.props[usize(properties.start + i)];
            const has_plain_key = switch (prop.key) { .Name => true, else => false };
            const ok = switch (prop.kind) {
                .Init, .Shorthand => has_plain_key && _.is_quiet_expression(prop.value),
                .Method, .Getter, .Setter => has_plain_key,
                .Spread => false,
            };
            if (!ok) return false;
        }
        return true;
    }

    fn is_quiet_when_called(function: FnId): bool {
        const record = _.hir.fns[function.idx()];
        if (record.flags.intersects(Flags.ASYNC | Flags.GENERATOR)) return false;
        let i: u32 = 0;
        while (i < record.params.len) : (i += 1) {
            const param = _.hir.params[usize(record.params.start + i)];
            const is_ident = switch (_.hir.pats[param.pat.idx()].kind) { .Ident => true, else => false };
            if (!is_ident || !param.default_expr.is_none() || param.flags.contains(Flags.REST)) return false;
        }
        return switch (record.body) {
            .None => false,
            .Expr body => _.is_quiet_expression(body),
            .Block statements => {
                for (stmt of _.hir.stmt_slice(statements)) { if (!_.is_quiet_statement(stmt)) return false; }
                return true;
            },
        };
    }

    fn is_quiet_call(call: CallId): bool {
        const site = _.hir.calls[call.idx()];
        if (site.chain != .No) return false;
        if (_.runs_nothing(call)) return _.are_quiet_arguments(call);
        const callee = _.hir.skip_type_assertions(site.callee);
        if (callee.is_none() || callee.idx() >= _.hir.exprs.len) return false;
        return switch (_.hir.exprs[callee.idx()].kind) {
            .Fn function => _.is_quiet_when_called(function) && _.are_quiet_arguments(call),
            else => false,
        };
    }

    fn are_quiet_arguments(call: CallId): bool {
        for (arg of _.hir.expr_slice(_.hir.calls[call.idx()].args)) { if (!_.is_quiet_expression(arg)) return false; }
        return true;
    }

    fn is_quiet_construction(call: CallId): bool {
        return _.find_locked_builtin(_.hir.calls[call.idx()].callee) == .Proxy && _.are_quiet_arguments(call);
    }

    fn is_quiet_expression(expression: ExprId): bool {
        let cur = expression;
        while (true) {
            if (cur.is_none() || _.decisions.is_dead_expr(cur)) return true;
            cur = _.hir.skip_type_assertions(cur);
            if (cur.is_none() || cur.idx() >= _.hir.exprs.len) return true;
            switch (_.hir.exprs[cur.idx()].kind) {
                .Binary b => {
                    const is_quiet_op = b.op == .And || b.op == .Or || b.op == .Nullish || b.op == .Comma || b.op == .EqEqEq || b.op == .NotEqEq;
                    if (is_quiet_op && _.is_quiet_expression(b.right)) { cur = b.left; continue; }
                    return _.is_quiet_operand(cur);
                },
                else => return _.is_quiet_operand(cur),
            }
        }
    }

    fn is_quiet_operand(expression: ExprId): bool {
        return switch (_.hir.exprs[expression.idx()].kind) {
            .Missing, .This, .Null, .True, .False, .Number, .String, .BigInt, .Regex, .ImportMeta, .Fn => true,
            .Template exprs => exprs.is_empty(),
            .Ident name => _.is_quiet_name(expression, name),
            .Dot, .Index => _.is_quiet_member(expression),
            .Unary u => (u.op == .Not || u.op == .Void || u.op == .Typeof) && _.is_quiet_expression(u.operand),
            .Cond c => {
                const br = _.hir.branches(c.branches);
                return _.is_quiet_expression(c.test) && _.is_quiet_expression(br.yes) && _.is_quiet_expression(br.no);
            },
            .Object props => _.is_quiet_literal(props),
            .Array elements => {
                for (el of _.hir.expr_slice(elements)) { if (!_.is_quiet_expression(el)) return false; }
                return true;
            },
            .Call call => _.is_quiet_call(call),
            .New call => _.is_quiet_construction(call),
            else => false,
        };
    }

    fn is_quiet_declaration(declaration: VarDeclId): bool {
        const decl = _.hir.var_decls[declaration.idx()];
        if (decl.kind != .Var && decl.kind != .Let && decl.kind != .Const) return false;
        return switch (_.hir.pats[decl.pat.idx()].kind) {
            .Ident => _.is_quiet_expression(decl.init),
            .Object props => if (!decl.init.is_none()) (if (holder := _.find_locked_builtin(decl.init)) _.reads_locked_members(holder, props) else false) else false,
            .Array, .Missing => false,
        };
    }

    fn reads_locked_members(holder: BuiltinId, properties: SpanRange): bool {
        let i: u32 = 0;
        while (i < properties.len) : (i += 1) {
            const prop = _.hir.pat_props[usize(properties.start + i)];
            switch (prop.key) {
                .Name name => {
                    const is_ident = switch (_.hir.pats[prop.value.idx()].kind) { .Ident => true, else => false };
                    if (prop.is_rest || !prop.default_expr.is_none() || !is_ident || _.find_locked_member(holder, name) == null) return false;
                },
                else => return false,
            }
        }
        return true;
    }

    fn is_quiet_statement(statement: StmtId): bool {
        if (_.decisions.is_dead_stmt(statement)) return true;
        return switch (_.hir.stmts[statement.idx()].kind) {
            .Empty, .Directive, .Fn, .Interface, .TypeAlias, .Import, .ExportNamed, .ExportStar, .ExportAsNamespace => true,
            .Var decls => {
                let i: u32 = 0;
                while (i < decls.len) : (i += 1) { if (!_.is_quiet_declaration(VarDeclId{ raw: decls.start + i })) return false; }
                return true;
            },
            .Expr value => _.is_quiet_expression(value),
            .Return value => _.is_quiet_expression(value),
            .ExportDefault value => _.is_quiet_expression(value),
            else => false,
        };
    }

    fn find_end_of_head(): u32 { return _.find_end_of_head_in(_.hir.body); }

    fn find_end_of_head_in(statements: IdList): u32 {
        for (stmt of _.hir.stmt_slice(statements)) {
            if (!_.is_quiet_statement(stmt)) {
                switch (_.hir.stmts[stmt.idx()].kind) {
                    .Var decls => {
                        let i: u32 = 0;
                        while (i < decls.len) : (i += 1) {
                            const did = VarDeclId{ raw: decls.start + i };
                            if (!_.is_quiet_declaration(did)) return _.hir.pats[_.hir.var_decls[did.idx()].pat.idx()].pos;
                        }
                        return _.hir.stmts[stmt.idx()].start;
                    },
                    else => return _.hir.stmts[stmt.idx()].start,
                }
            }
        }
        return 0xFFFF_FFFF;
    }
}

pub fn is_absent_from_object_prototype(atoms: *const Interner, added: []const BuiltinAtomPair, name: Atom): bool {
    let is_inherited = false;
    if (known_name := table.find_name(atoms.bytes(name))) is_inherited = table.own_member(.ObjectPrototype, known_name) != null;
    const target_bytes = atoms.bytes(name);
    let lo: usize = 0;
    let hi: usize = added.len;
    let is_added = false;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const item = added[mid];
        const ord = if (item.holder.index() < BuiltinId.ObjectPrototype.index()) std.math.Order.lt
            else if (item.holder.index() > BuiltinId.ObjectPrototype.index()) std.math.Order.gt
            else std.mem.order(u8, atoms.bytes(item.name), target_bytes);
        if (ord == .eq) { is_added = true; break; }
        if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
    }
    return !is_inherited && !is_added && !name.eql(KNOWN_PROTO);
}

pub fn is_in_statement_of_file(bound: *const Bound, expression: ExprId): bool { return if (stmt := bound.statement_of_expr(expression)) bound.parent_of_stmt(stmt) == .File else false; }
pub fn has_fixed_binding(bound: *const Bound, name: ExprId): bool { return bound.dynamic_lookup_scope(NodeData{ Expr: name }) == null; }
pub fn is_global_name(bound: *const Bound, name: ExprId): bool { return switch (bound.binding(name)) { .Free => has_fixed_binding(bound, name), else => false }; }
pub fn is_global_undefined(hir: *const HirFile, bound: *const Bound, name: ExprId): bool {
    if (name.is_none() || name.idx() >= hir.exprs.len) return false;
    return switch (hir.exprs[name.idx()].kind) { .Ident ident => ident.eql(KNOWN_UNDEFINED) && is_global_name(bound, name), else => false };
}

pub fn plain_member(hir: *const HirFile, expression: ExprId): PlainMemberResult? {
    if (expression.is_none() || expression.idx() >= hir.exprs.len) return null;
    const is_no_chain = switch (hir.exprs[expression.idx()].kind) { .Dot d => d.chain == .No, .Index ix => ix.chain == .No, else => false };
    if (!is_no_chain) return null;
    const mk = hir.member_key(expression) ?? return null;
    return switch (mk.key) { .Name name => PlainMemberResult{ object: mk.object, name: name }, .PrivateName, .Computed => null };
}

/// The host calls no function of the file where the file hands it none.
pub fn is_host_call_with_plain_arguments(hir: *const HirFile, bound: *const Bound, builtins: *const ResolvedBuiltins, call: CallId): bool {
    return has_plain_arguments_for_host(hir, bound, builtins, call, 4);
}

fn has_plain_arguments_for_host(hir: *const HirFile, bound: *const Bound, builtins: *const ResolvedBuiltins, call: CallId, steps_left: u32): bool {
    const site = hir.calls[call.idx()];
    let is_function_of_host = false;
    if (callee := builtins.builtin_of_expression(hir.skip_type_assertions(site.callee))) {
        const ent = table.entry(table.canonical_id(callee));
        const runs_code_by_name = BuiltinFlags.LOADS_MODULE_BY_NAME | BuiltinFlags.EVALUATES_TEXT | BuiltinFlags.RUNS_UNSEEN_CODE;
        is_function_of_host = ent.origin == .Host && (ent.kind == .Function || ent.kind == .Method)
            && (ent.flags.bits & runs_code_by_name) == 0 && ent.mutability != .ChangesOnItsOwn && !builtins.is_unlocked(callee);
    }
    if (!is_function_of_host || site.chain != .No || steps_left == 0) return false;
    for (arg of hir.expr_slice(site.args)) { if (!is_plain_argument(hir, bound, builtins, arg, steps_left - 1)) return false; }
    return true;
}

fn is_plain_argument(hir: *const HirFile, bound: *const Bound, builtins: *const ResolvedBuiltins, expression: ExprId, steps_left: u32): bool {
    const expr = hir.skip_type_assertions(expression);
    if (expr.is_none() || expr.idx() >= hir.exprs.len) return false;
    return switch (hir.exprs[expr.idx()].kind) {
        .Null, .True, .False, .Number, .String => true,
        .Template exprs => exprs.is_empty(),
        .Dot => {
            if (bound.import_meta_may_be_modified()) return false;
            if (pm := plain_member(hir, expr)) {
                if (pm.object.is_none() || pm.object.idx() >= hir.exprs.len) return false;
                return switch (hir.exprs[pm.object.idx()].kind) { .ImportMeta => true, else => false };
            }
            return false;
        },
        .Ident => {
            if (steps_left == 0 || !has_fixed_binding(bound, expr)) return false;
            switch (bound.binding(expr)) {
                .Symbol sym => {
                    if (!bound.is_stable_binding(sym)) return false;
                    return switch (bound.binding_initializer(sym)) {
                        .Expression val => is_plain_argument(hir, bound, builtins, val, steps_left - 1),
                        else => false,
                    };
                },
                else => return false,
            }
        },
        .Call call => has_plain_arguments_for_host(hir, bound, builtins, call, steps_left),
        else => false,
    };
}
