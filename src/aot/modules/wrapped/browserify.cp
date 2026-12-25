// Source: bun-v1.5.0 src/aot/modules/wrapped/browserify.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import builtins_runtime from "../../builtins/runtime_uses.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const Platforms = builtins_id.Platforms;
pub const Atom = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const SymbolId = u32;
pub const PropId = u32;
pub const CallSiteId = u32;
pub const VarDeclId = u32;
pub const ParamId = u32;
pub const EXPR_NONE: ExprId = 0xFFFF_FFFF;
pub const SYMBOL_NONE: SymbolId = 0xFFFF_FFFF;
pub const KNOWN_EXPORTS: Atom = 1;
pub const KNOWN_LENGTH: Atom = 2;
pub struct Loader { load: SymbolId, modules: SymbolId, cache: SymbolId, id: SymbolId, }
pub enum InnerModuleKind: u8 { CommonJs = 0, Esm = 1, }
pub enum ThisOfBody: u8 { Unknown = 0, Exports = 1, Undefined = 2, }
pub union(enum) SiteTime { At: u32, Unknown: void, }
pub struct Candidate {
    callback: FnId,
    exposes_module_object: bool,
    sites: std.array_list.Managed(SiteTime),
    calls: std.array_list.Managed(ExprId),
    static fn init(allocator: std.mem.Allocator, callback: FnId, exposes: bool): Candidate {
        return Candidate{
            callback: callback,
            exposes_module_object: exposes,
            sites: std.array_list.Managed(SiteTime).init(allocator),
            calls: std.array_list.Managed(ExprId).init(allocator),
        };
    }
    ~init() {
        _.sites.deinit();
        _.calls.deinit();
    }
}

pub struct ByteKey {
    bytes: std.array_list.Managed(u8),
    static fn initCopy(allocator: std.mem.Allocator, src: []const u8): ByteKey! {
        let out = std.array_list.Managed(u8).init(allocator);
        errdefer out.deinit();
        out.appendSlice(src)?;
        return ByteKey{ bytes: move out };
    }
    ~init() { _.bytes.deinit(); }
}

pub struct NameMapEntry {
    key: ByteKey,
    target: u32,
    ~init() { _.key.~init(); }
}

pub struct NamesOfBody {
    entries: std.array_list.Managed(NameMapEntry),
    static fn init(allocator: std.mem.Allocator): NamesOfBody {
        return NamesOfBody{ entries: std.array_list.Managed(NameMapEntry).init(allocator) };
    }
    ~init() {
        for (*e of _.entries.items) { e.~init(); }
        _.entries.deinit();
    }
    fn get(key: []const u8): u32? {
        for (e of _.entries.items) { if (std.mem.eql(u8, e.key.bytes.items, key)) return e.target; }
        return null;
    }
    fn insertUnique(*_, allocator: std.mem.Allocator, key: []const u8, target: u32): bool! {
        if (_.get(key) != null) return false;
        let bk = ByteKey.initCopy(allocator, key)?;
        errdefer bk.~init();
        _.entries.append(NameMapEntry{ key: move bk, target: target })?;
        return true;
    }
}

pub struct RawIdEntry {
    key: ByteKey,
    target_id: ByteKey?,
    ~init() {
        _.key.~init();
        if (*t := _.target_id) { t.~init(); }
    }
}

pub struct RawNameIds {
    entries: std.array_list.Managed(RawIdEntry),
    static fn init(allocator: std.mem.Allocator): RawNameIds {
        return RawNameIds{ entries: std.array_list.Managed(RawIdEntry).init(allocator) };
    }
    ~init() {
        for (*e of _.entries.items) { e.~init(); }
        _.entries.deinit();
    }
    fn containsKey(key: []const u8): bool {
        for (e of _.entries.items) { if (std.mem.eql(u8, e.key.bytes.items, key)) return true; }
        return false;
    }
}

pub struct Bootstrap {
    function: FnId,
    require: SymbolId,
    modules: SymbolId,
    cache: SymbolId,
    literal: ExprId,
    call: ExprId,
    enclosing: FnId?,
    first_candidate: u32,
    candidates: NamesOfBody,
    names_of_bodies: std.array_list.Managed(NamesOfBody),
    bodies: std.array_list.Managed(u32),
    ~init() {
        _.candidates.~init();
        for (*nb of _.names_of_bodies.items) { nb.~init(); }
        _.names_of_bodies.deinit();
        _.bodies.deinit();
    }
}

pub enum Chain: u8 { No = 0, Optional = 1 }
pub enum FnKind: u8 { Decl = 0, Expr = 1, Arrow = 2, Method = 3 }
pub enum BinOp: u8 { And = 0, Or = 1, EqEq = 2, EqEqEq = 3, Lt = 4, Other = 5 }
pub enum UnOp: u8 { Typeof = 0, Not = 1, PostInc = 2, PreInc = 3, Other = 4 }
pub enum CommonJsVar: u8 { Require = 0, Module = 1, Exports = 2 }
pub union(enum) Binding {
    Symbol: SymbolId,
    CommonJs: CommonJsVar,
    ArgumentsFile: void,
    ArgumentsOther: void,
    Free: void,
    fn eql(other: Binding): bool { return std.meta.eql(_, other); }
}

pub union(enum) Parent { File: void, Expr: ExprId, Stmt: StmtId, FnBody: FnId, Other: void, }
pub struct IndexPair { obj: ExprId, index: ExprId }
pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId }
pub struct UnaryInfo { op: UnOp, operand: ExprId }
pub struct CondInfo { test_expr: ExprId, yes: ExprId, no: ExprId }
pub struct AssignInfo { is_plain: bool, target: ExprId, value: ExprId }
pub struct CallInfo { callee: ExprId, args: []const ExprId, chain: Chain }
pub union(enum) ExprKind {
    Ident: Atom,
    String: Atom,
    Index: IndexPair,
    Call: CallSiteId,
    Fn: FnId,
    Unary: UnaryInfo,
    Binary: BinaryInfo,
    Cond: CondInfo,
    Assign: AssignInfo,
    Object: []const PropId,
    Array: []const ExprId,
    Other: void,
}

pub struct IfStmt { test_expr: ExprId, yes: StmtId, no: StmtId? }
pub struct ForStmt { init_stmt: StmtId?, test_expr: ExprId?, update_expr: ExprId?, body: StmtId }
pub union(enum) StmtKind {
    Block: []const StmtId,
    Expr: ExprId,
    Return: ExprId,
    If: IfStmt,
    For: ForStmt,
    Var: []const VarDeclId,
    Fn: FnId,
    Other: void,
}

pub union(enum) FnBodyView { Block: []const StmtId, Expr: ExprId, None: void, }
pub struct FnInfo {
    kind: FnKind,
    is_async_or_gen: bool,
    has_this_param: bool,
    params_len: usize,
    all_params_plain: bool,
    body: FnBodyView,
}

pub union(enum) ConstantVal { String: Atom, Number: f64, Other: void, }
pub struct MemberKeyName { object: ExprId, name: Atom, }
pub struct NamedPropValue { name: Atom, value: ExprId, }
pub struct VarBindingInfo { symbol: SymbolId, value: ExprId, }
pub struct EntryRequest { request: ExprId, enclosing: FnId?, }
pub struct BodiesAndNames {
    candidates: std.array_list.Managed(Candidate),
    by_id: NamesOfBody,
    names_of_bodies: std.array_list.Managed(NamesOfBody),
    ~init() {
        for (*c of _.candidates.items) { c.~init(); }
        _.candidates.deinit();
        _.by_id.~init();
        for (*nb of _.names_of_bodies.items) { nb.~init(); }
        _.names_of_bodies.deinit();
    }
}

pub struct FinderView {
    ctx: *!?,
    expr_count: u32,
    mentioned_builtins: []const BuiltinId,
    import_site_require_calls: []const ExprId?,
    expr_kind_fn: *const fn (*!?, ExprId): ExprKind,
    expr_pos_fn: *const fn (*!?, ExprId): u32,
    stmt_kind_fn: *const fn (*!?, StmtId): StmtKind,
    call_info_fn: *const fn (*!?, CallSiteId): CallInfo,
    fn_info_fn: *const fn (*!?, FnId): FnInfo,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    member_key_name_fn: *const fn (*!?, ExprId): MemberKeyName?,
    parent_of_expr_fn: *const fn (*!?, ExprId): Parent,
    binding_fn: *const fn (*!?, ExprId): Binding,
    is_evaluated_ident_fn: *const fn (*!?, ExprId): bool,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    has_dynamic_lookup_scope_fn: *const fn (*!?, ExprId): bool,
    is_exports_of_fn: *const fn (*!?, ExprId): bool,
    is_exports_of_symbol_fn: *const fn (*!?, ExprId, SymbolId): bool,
    has_no_dead_zone_fn: *const fn (*!?, SymbolId): bool,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    fn_decl_symbol_fn: *const fn (*!?, FnId): SymbolId?,
    find_plain_param_fn: *const fn (*!?, FnId, usize): SymbolId?,
    names_fn: *const fn (*!?, ExprId, SymbolId): bool,
    symbol_of_fn: *const fn (*!?, ExprId): SymbolId?,
    read_only_decl_fn: *const fn (*!?, StmtId): VarBindingInfo?,
    read_var_decl_fn: *const fn (*!?, VarDeclId): VarBindingInfo?,
    is_new_module_object_fn: *const fn (*!?, ExprId): bool,
    constant_fn: *const fn (*!?, ExprId): ConstantVal?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    read_named_prop_fn: *const fn (*!?, PropId): NamedPropValue?,
    every_object_has_fn: *const fn (*!?, Atom): bool,
    can_be_body_fn: *const fn (*!?, FnId, InnerModuleKind, ThisOfBody): bool,
    read_candidate_exposes_fn: *const fn (*!?, FnId, [3]u8): bool?,
    find_body_around_fn: *const fn (*!?, ExprId): Parent?,
    is_evaluated_once_at_top_fn: *const fn (*!?, FnId): bool,
}

pub struct BrowserifyFinder {
    allocator: std.mem.Allocator,
    view: *const FinderView,
    candidates: std.array_list.Managed(Candidate),
    bootstrap: Bootstrap?,
    static fn init(allocator: std.mem.Allocator, view: *const FinderView): BrowserifyFinder {
        return BrowserifyFinder{
            allocator: allocator,
            view: view,
            candidates: std.array_list.Managed(Candidate).init(allocator),
            bootstrap: null,
        };
    }
    ~init() {
        for (*c of _.candidates.items) { c.~init(); }
        _.candidates.deinit();
        if (*b := _.bootstrap) { b.~init(); }
    }
    fn findMentionsOfRequire(platform: Platforms): ((std.array_list.Managed(ExprId))?)! {
        const own0 = builtins_table.canonicalId(.ModuleRequire);
        const own1 = builtins_table.canonicalId(.ModuleObject);
        let others = std.array_list.Managed(BuiltinId).init(_.allocator);
        defer others.deinit();
        for (id of _.view.mentioned_builtins) {
            const canon = builtins_table.canonicalId(id);
            if (canon != own0 && canon != own1) { others.append(id)?; }
        }
        if (builtins_runtime.reachesUnknownModuleLoader(others.items, others.items, others.items, platform)) { return null; }
        let mentions = std.array_list.Managed(ExprId).init(_.allocator);
        errdefer mentions.deinit();
        for (site_call of _.view.import_site_require_calls) {
            if (c := site_call) {
                mentions.append(c)?;
            } else {
                mentions.deinit();
                return null;
            }
        }
        let expr: u32 = 0;
        while (expr < _.view.expr_count) : (expr += 1) {
            const is_ident = switch (_.view.expr_kind_fn(_.view.ctx, expr)) {
                .Ident => true,
                .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
            };
            if (!is_ident || !_.view.is_evaluated_ident_fn(_.view.ctx, expr) || _.view.is_dead_expr_fn(_.view.ctx, expr)) { continue; }
            if (_.view.has_dynamic_lookup_scope_fn(_.view.ctx, expr)) {
                mentions.deinit();
                return null;
            }
            switch (_.view.binding_fn(_.view.ctx, expr)) {
                .CommonJs v => {
                    if (v == .Require) {
                        mentions.append(expr)?;
                    } else if (v == .Module) {
                        if (!_.view.is_exports_of_fn(_.view.ctx, expr) && !_.isOperandOfTypeof(expr)) {
                            mentions.deinit();
                            return null;
                        }
                    }
                },
                .ArgumentsFile => { mentions.deinit(); return null; },
                .Symbol, .ArgumentsOther, .Free => {},
            }
        }
        return move mentions;
    }
    fn isOperandOfTypeof(expression: ExprId): bool {
        const parent_expr: ExprId = switch (_.view.parent_of_expr_fn(_.view.ctx, expression)) {
            .Expr p => p,
            .File, .Stmt, .FnBody, .Other => return false,
        };
        return switch (_.view.expr_kind_fn(_.view.ctx, parent_expr)) {
            .Unary u => u.op == .Typeof,
            .Ident, .String, .Index, .Call, .Fn, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
    }
    fn isPlainFunction(function: FnId): bool {
        const info = _.view.fn_info_fn(_.view.ctx, function);
        return !info.is_async_or_gen && !info.has_this_param;
    }
    fn isNumber(expression: ExprId, expected: f64): bool {
        const c = (_.view.constant_fn(_.view.ctx, expression)) ?? return false;
        return switch (c) { .Number n => n == expected, .String, .Other => false, };
    }
    fn readIndex(expression: ExprId): IndexPair? {
        if (expression == EXPR_NONE) return null;
        return switch (_.view.expr_kind_fn(_.view.ctx, expression)) {
            .Index p => p,
            .Ident, .String, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => null,
        };
    }
    fn isElement(expression: ExprId, object: SymbolId, key: SymbolId): bool {
        const p = (_.readIndex(expression)) ?? return false;
        return _.view.names_fn(_.view.ctx, p.obj, object) && _.view.names_fn(_.view.ctx, p.index, key);
    }
    fn isPartOfElement(expression: ExprId, object: SymbolId, key: SymbolId, position: f64): bool {
        const p = (_.readIndex(expression)) ?? return false;
        return _.isElement(p.obj, object, key) && _.isNumber(p.index, position);
    }
    fn readNot(test_expr: ExprId): ExprId? {
        return switch (_.view.expr_kind_fn(_.view.ctx, test_expr)) {
            .Unary u => if (u.op == .Not) u.operand else null,
            .Ident, .String, .Index, .Call, .Fn, .Binary, .Cond, .Assign, .Object, .Array, .Other => null,
        };
    }
    fn readCall(expression: ExprId): CallInfo? {
        if (expression == EXPR_NONE) return null;
        const site: CallSiteId = switch (_.view.expr_kind_fn(_.view.ctx, expression)) {
            .Call c => c,
            .Ident, .String, .Index, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => return null,
        };
        const call = _.view.call_info_fn(_.view.ctx, site);
        if (call.chain != .No) return null;
        return call;
    }
    fn functionOf(expression: ExprId): FnId? {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, expression);
        return switch (_.view.expr_kind_fn(_.view.ctx, skipped)) {
            .Fn f => f,
            .Ident, .String, .Index, .Call, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => null,
        };
    }
    fn isSameName(looked_at: ExprId, read_expr: ExprId): bool {
        const n1: Atom = switch (_.view.expr_kind_fn(_.view.ctx, looked_at)) {
            .Ident a => a,
            .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => return false,
        };
        const n2: Atom = switch (_.view.expr_kind_fn(_.view.ctx, read_expr)) {
            .Ident a => a,
            .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => return false,
        };
        if (n1 != n2) return false;
        const b_read = _.view.binding_fn(_.view.ctx, read_expr);
        const never_throws = switch (b_read) {
            .Symbol sym => _.view.has_no_dead_zone_fn(_.view.ctx, sym),
            .CommonJs, .ArgumentsFile, .ArgumentsOther, .Free => true,
        };
        return _.view.binding_fn(_.view.ctx, looked_at).eql(b_read) && never_throws;
    }
    fn isLookAtRequire(value: ExprId): bool {
        const bin: BinaryInfo = switch (_.view.expr_kind_fn(_.view.ctx, value)) {
            .Binary b => b,
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Cond, .Assign, .Object, .Array, .Other => return false,
        };
        if (bin.op != .And) return false;
        const cmp: BinaryInfo = switch (_.view.expr_kind_fn(_.view.ctx, bin.left)) {
            .Binary b => b,
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Cond, .Assign, .Object, .Array, .Other => return false,
        };
        if (cmp.op != .EqEq && cmp.op != .EqEqEq) return false;
        const one_typeof = switch (_.view.expr_kind_fn(_.view.ctx, cmp.left)) {
            .Unary u => u.op == .Typeof && _.isSameName(u.operand, bin.right),
            .Ident, .String, .Index, .Call, .Fn, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
        const other_text = switch (_.view.expr_kind_fn(_.view.ctx, cmp.right)) {
            .String => true,
            .Ident, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
        if (one_typeof && other_text) return true;
        const other_typeof = switch (_.view.expr_kind_fn(_.view.ctx, cmp.right)) {
            .Unary u => u.op == .Typeof && _.isSameName(u.operand, bin.right),
            .Ident, .String, .Index, .Call, .Fn, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
        const one_text = switch (_.view.expr_kind_fn(_.view.ctx, cmp.left)) {
            .String => true,
            .Ident, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
        return other_typeof && one_text;
    }
    fn readReturned(statement: StmtId): ExprId {
        return switch (_.view.stmt_kind_fn(_.view.ctx, statement)) {
            .Return v => v,
            .Block, .Expr, .If, .For, .Var, .Fn, .Other => EXPR_NONE,
        };
    }
    fn isFoundInNames(expression: ExprId, name: SymbolId, loader: Loader): bool {
        const pair = (_.readIndex(expression)) ?? return false;
        return _.view.names_fn(_.view.ctx, pair.index, name)
            && _.isPartOfElement(pair.obj, loader.modules, loader.id, 1.0);
    }
    fn requiresByNamesOfBody(function: FnId, loader: Loader): bool {
        const name = (_.view.find_plain_param_fn(_.view.ctx, function, 0)) ?? return false;
        const info = _.view.fn_info_fn(_.view.ctx, function);
        if (info.params_len != 1 || !_.isPlainFunction(function)) return false;
        let answer: ExprId = EXPR_NONE;
        let variable: SymbolId? = null;
        switch (info.body) {
            .Expr e => { answer = e; },
            .None => return false,
            .Block stmts => {
                if (stmts.len == 1) {
                    answer = _.readReturned(stmts[0]);
                } else if (stmts.len == 2) {
                    const decl = (_.view.read_only_decl_fn(_.view.ctx, stmts[0])) ?? return false;
                    if (!_.isFoundInNames(decl.value, name, loader)) return false;
                    variable = decl.symbol;
                    answer = _.readReturned(stmts[1]);
                } else { return false; }
            },
        }
        const call = (_.readCall(answer)) ?? return false;
        if (call.args.len != 1) return false;
        const asked = call.args[0];
        let asks_for_found = false;
        switch (_.view.expr_kind_fn(_.view.ctx, asked)) {
            .Binary b => {
                if (b.op == .Or) {
                    const left_ok = if (v := variable) _.view.names_fn(_.view.ctx, b.left, v) else _.isFoundInNames(b.left, name, loader);
                    asks_for_found = left_ok && _.view.names_fn(_.view.ctx, b.right, name);
                }
            },
            .Cond c => {
                if (v := variable) {
                    asks_for_found = _.view.names_fn(_.view.ctx, c.test_expr, v)
                        && _.view.names_fn(_.view.ctx, c.yes, v)
                        && _.view.names_fn(_.view.ctx, c.no, name);
                }
            },
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Assign, .Object, .Array, .Other => {},
        }
        return _.view.names_fn(_.view.ctx, call.callee, loader.load) && asks_for_found;
    }
    fn isEvaluationOfBody(call_expr: ExprId, module: SymbolId, loader: Loader): bool {
        const call = (_.readCall(call_expr)) ?? return false;
        const mk = (_.view.member_key_name_fn(_.view.ctx, call.callee)) ?? return false;
        if (call.args.len < 4) return false;
        if (!std.mem.eql(u8, _.view.atom_bytes_fn(_.view.ctx, mk.name), "call")) return false;
        if (!_.isPartOfElement(mk.object, loader.modules, loader.id, 0.0)) return false;
        if (!_.view.is_exports_of_symbol_fn(_.view.ctx, call.args[0], module)) return false;
        const req_fn = (_.functionOf(call.args[1])) ?? return false;
        if (!_.requiresByNamesOfBody(req_fn, loader)) return false;
        if (!_.view.names_fn(_.view.ctx, call.args[2], module)) return false;
        if (!_.view.is_exports_of_symbol_fn(_.view.ctx, call.args[3], module)) return false;
        let i: usize = 4;
        while (i < call.args.len) : (i += 1) { if (_.view.symbol_of_fn(_.view.ctx, call.args[i]) == null) return false; }
        return true;
    }
    fn isAbsentIn(test_expr: ExprId, object: SymbolId, loader: Loader): bool {
        const elem = (_.readNot(test_expr)) ?? return false;
        return _.isElement(elem, object, loader.id);
    }
    fn loadsEachBodyOnce(function: FnId, loader: Loader): bool {
        const stmts: []const StmtId = switch (_.view.fn_info_fn(_.view.ctx, function).body) {
            .Block s => s,
            .Expr, .None => return false,
        };
        if (stmts.len != 2) return false;
        const look: IfStmt = switch (_.view.stmt_kind_fn(_.view.ctx, stmts[0])) {
            .If i => i,
            .Block, .Expr, .Return, .For, .Var, .Fn, .Other => return false,
        };
        if (look.no != null) return false;
        const ret_mk = (_.view.member_key_name_fn(_.view.ctx, _.readReturned(stmts[1]))) ?? return false;
        if (ret_mk.name != KNOWN_EXPORTS) return false;
        const yes_stmts: []const StmtId = switch (_.view.stmt_kind_fn(_.view.ctx, look.yes)) {
            .Block s => s,
            .Expr, .Return, .If, .For, .Var, .Fn, .Other => return false,
        };
        if (yes_stmts.len != 3) return false;
        const refusal: IfStmt = switch (_.view.stmt_kind_fn(_.view.ctx, yes_stmts[0])) {
            .If i => i,
            .Block, .Expr, .Return, .For, .Var, .Fn, .Other => return false,
        };
        if (refusal.no != null) return false;
        const decl = (_.view.read_only_decl_fn(_.view.ctx, yes_stmts[1])) ?? return false;
        const assign: AssignInfo = switch (_.view.expr_kind_fn(_.view.ctx, decl.value)) {
            .Assign a => a,
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Object, .Array, .Other => return false,
        };
        if (!assign.is_plain) return false;
        const eval_expr: ExprId = switch (_.view.stmt_kind_fn(_.view.ctx, yes_stmts[2])) {
            .Expr e => e,
            .Block, .Return, .If, .For, .Var, .Fn, .Other => return false,
        };
        return _.isAbsentIn(look.test_expr, loader.cache, loader)
            && _.isAbsentIn(refusal.test_expr, loader.modules, loader)
            && _.isElement(assign.target, loader.cache, loader.id)
            && _.view.is_new_module_object_fn(_.view.ctx, assign.value)
            && _.isEvaluationOfBody(eval_expr, decl.symbol, loader)
            && _.isElement(ret_mk.object, loader.cache, loader.id);
    }
    fn loadsEveryEntry(statement: StmtId, entries: SymbolId, load: SymbolId): bool {
        const fs: ForStmt = switch (_.view.stmt_kind_fn(_.view.ctx, statement)) {
            .For f => f,
            .Block, .Expr, .Return, .If, .Var, .Fn, .Other => return false,
        };
        const init_s = fs.init_stmt ?? return false;
        const test_e = fs.test_expr ?? return false;
        const upd_e = fs.update_expr ?? return false;
        const decls: []const VarDeclId = switch (_.view.stmt_kind_fn(_.view.ctx, init_s)) {
            .Var v => v,
            .Block, .Expr, .Return, .If, .For, .Fn, .Other => return false,
        };
        let counter_opt: SymbolId? = null;
        for (decl of decls) {
            const vb = (_.view.read_var_decl_fn(_.view.ctx, decl)) ?? return false;
            if (counter_opt == null && _.isNumber(vb.value, 0.0)) {
                counter_opt = vb.symbol;
            } else if (!_.isLookAtRequire(vb.value)) { return false; }
        }
        const counter = counter_opt ?? return false;
        const is_below_len = switch (_.view.expr_kind_fn(_.view.ctx, test_e)) {
            .Binary b => b.op == .Lt && _.view.names_fn(_.view.ctx, b.left, counter) && (if (mk := _.view.member_key_name_fn(_.view.ctx, b.right)) mk.name == KNOWN_LENGTH && _.view.names_fn(_.view.ctx, mk.object, entries) else false),
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
        const counts = switch (_.view.expr_kind_fn(_.view.ctx, upd_e)) {
            .Unary u => (u.op == .PostInc || u.op == .PreInc) && _.view.names_fn(_.view.ctx, u.operand, counter),
            .Ident, .String, .Index, .Call, .Fn, .Binary, .Cond, .Assign, .Object, .Array, .Other => false,
        };
        const only_stmt: StmtId = switch (_.view.stmt_kind_fn(_.view.ctx, fs.body)) {
            .Block s => if (s.len == 1) s[0] else return false,
            .Expr, .Return, .If, .For, .Var, .Fn, .Other => fs.body,
        };
        const call_expr: ExprId = switch (_.view.stmt_kind_fn(_.view.ctx, only_stmt)) {
            .Expr e => e,
            .Block, .Return, .If, .For, .Var, .Fn, .Other => return false,
        };
        const call = (_.readCall(call_expr)) ?? return false;
        return is_below_len && counts && _.view.names_fn(_.view.ctx, call.callee, load)
            && call.args.len == 1 && _.isElement(call.args[0], entries, counter);
    }
    fn findStartFunction(callee: ExprId): FnId? {
        if (func := _.functionOf(callee)) return func;
        const call = (_.readCall(_.view.skip_type_assertions_fn(_.view.ctx, callee))) ?? return null;
        if (call.args.len != 0) return null;
        const maker = (_.functionOf(call.callee)) ?? return null;
        const maker_info = _.view.fn_info_fn(_.view.ctx, maker);
        if (!_.isPlainFunction(maker) || maker_info.params_len != 0) return null;
        const stmts: []const StmtId = switch (maker_info.body) { .Block s => s, .Expr, .None => return null, };
        if (stmts.len != 2) return null;
        const start: FnId = switch (_.view.stmt_kind_fn(_.view.ctx, stmts[0])) {
            .Fn f => f,
            .Block, .Expr, .Return, .If, .For, .Var, .Other => return null,
        };
        const sym = (_.view.fn_decl_symbol_fn(_.view.ctx, start)) ?? return null;
        const ret = _.readReturned(stmts[1]);
        if (ret != EXPR_NONE && _.view.is_stable_binding_fn(_.view.ctx, sym) && _.view.names_fn(_.view.ctx, ret, sym)) { return start; }
        return null;
    }
    fn isStartFunction(start: FnId): bool {
        const info = _.view.fn_info_fn(_.view.ctx, start);
        if (info.params_len != 3 || !_.isPlainFunction(start)) return false;
        const modules = (_.view.find_plain_param_fn(_.view.ctx, start, 0)) ?? return false;
        const cache = (_.view.find_plain_param_fn(_.view.ctx, start, 1)) ?? return false;
        const entries = (_.view.find_plain_param_fn(_.view.ctx, start, 2)) ?? return false;
        const stmts: []const StmtId = switch (info.body) { .Block s => s, .Expr, .None => return false, };
        if (stmts.len < 3) return false;
        const func: FnId = switch (_.view.stmt_kind_fn(_.view.ctx, stmts[0])) {
            .Fn f => f,
            .Block, .Expr, .Return, .If, .For, .Var, .Other => return false,
        };
        const load = (_.view.fn_decl_symbol_fn(_.view.ctx, func)) ?? return false;
        const id = (_.view.find_plain_param_fn(_.view.ctx, func, 0)) ?? return false;
        const loader = Loader{ load: load, modules: modules, cache: cache, id: id };
        if (!_.view.is_stable_binding_fn(_.view.ctx, load) || !_.view.is_stable_binding_fn(_.view.ctx, modules) ||
            !_.view.is_stable_binding_fn(_.view.ctx, cache) || !_.view.is_stable_binding_fn(_.view.ctx, entries)) { return false; }
        const func_info = _.view.fn_info_fn(_.view.ctx, func);
        if (!func_info.all_params_plain || func_info.kind != .Decl || !_.isPlainFunction(func)) return false;
        let oi: usize = 1;
        while (oi + 2 < stmts.len) : (oi += 1) {
            const decl = (_.view.read_only_decl_fn(_.view.ctx, stmts[oi])) ?? return false;
            if (!_.isLookAtRequire(decl.value)) return false;
        }
        const turns = stmts[stmts.len - 2];
        const answer = stmts[stmts.len - 1];
        const ret = _.readReturned(answer);
        return _.loadsEveryEntry(turns, entries, load)
            && ret != EXPR_NONE && _.view.names_fn(_.view.ctx, ret, load)
            && _.loadsEachBodyOnce(func, loader);
    }
    fn readId(value: ExprId): (ByteKey?)! {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, value);
        const c = (_.view.constant_fn(_.view.ctx, skipped)) ?? return null;
        return switch (c) {
            .String name => {
                const bytes = _.view.atom_bytes_fn(_.view.ctx, name);
                if (bytes.len == 0) return null;
                return ByteKey.initCopy(_.allocator, bytes)?;
            },
            .Number num => {
                if (num >= 1.0 && num < 4294967295.0 && @trunc(num) == num) {
                    const int_val = @as(u64, @intFromFloat(num));
                    let buf: [32]u8 = undefined;
                    const formatted = std.fmt.bufPrint(&buf, "{d}", .{ int_val }) catch return null;
                    return ByteKey.initCopy(_.allocator, formatted)?;
                }
                return null;
            },
            .Other => null,
        };
    }
    fn elementsOf(list: ExprId): ([]const ExprId)? {
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, list);
        return switch (_.view.expr_kind_fn(_.view.ctx, skipped)) {
            .Array elems => elems,
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Object, .Other => null,
        };
    }
    fn readBodiesAndNames(literal: ExprId, first: u32): (BodiesAndNames?)! {
        const props: []const PropId = switch (_.view.expr_kind_fn(_.view.ctx, literal)) {
            .Object p => p,
            .Ident, .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Array, .Other => return null,
        };
        let candidates = std.array_list.Managed(Candidate).init(_.allocator);
        errdefer {
            for (*c of candidates.items) { c.~init(); }
            candidates.deinit();
        }
        let by_id = NamesOfBody.init(_.allocator);
        errdefer by_id.~init();
        let raw_list = std.array_list.Managed(RawNameIds).init(_.allocator);
        defer {
            for (*r of raw_list.items) { r.~init(); }
            raw_list.deinit();
        }
        let index: u32 = first;
        for (prop of props) {
            const nv = (_.view.read_named_prop_fn(_.view.ctx, prop)) ?? return null;
            const elems = (_.elementsOf(nv.value)) ?? return null;
            if (elems.len != 2) return null;
            const callback = (_.functionOf(elems[0])) ?? return null;
            const name_props: []const PropId = switch (_.view.expr_kind_fn(_.view.ctx, _.view.skip_type_assertions_fn(_.view.ctx, elems[1]))) {
                .Object np => np,
                .Ident, .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Array, .Other => return null,
            };
            const id_bytes = _.view.atom_bytes_fn(_.view.ctx, nv.name);
            if (_.view.every_object_has_fn(_.view.ctx, nv.name) ||
                !_.view.can_be_body_fn(_.view.ctx, callback, .CommonJs, .Unknown)) { return null; }
            if (!by_id.insertUnique(_.allocator, id_bytes, index)?) return null;
            const perm: [3]u8 = [ 1, 2, 0 ];
            const exposes = (_.view.read_candidate_exposes_fn(_.view.ctx, callback, perm)) ?? return null;
            if (exposes) return null;
            candidates.append(Candidate.init(_.allocator, callback, false))?;
            let raw_ids = RawNameIds.init(_.allocator);
            errdefer raw_ids.~init();
            for (nprop of name_props) {
                const nnv = (_.view.read_named_prop_fn(_.view.ctx, nprop)) ?? return null;
                const nbytes = _.view.atom_bytes_fn(_.view.ctx, nnv.name);
                if (raw_ids.containsKey(nbytes)) return null;
                let kcopy = ByteKey.initCopy(_.allocator, nbytes)?;
                errdefer kcopy.~init();
                let tid = _.readId(nnv.value)?;
                raw_ids.entries.append(RawIdEntry{ key: move kcopy, target_id: move tid })?;
            }
            raw_list.append(move raw_ids)?;
            index += 1;
        }
        let names_of_bodies = std.array_list.Managed(NamesOfBody).init(_.allocator);
        errdefer {
            for (*nb of names_of_bodies.items) { nb.~init(); }
            names_of_bodies.deinit();
        }
        for (raw of raw_list.items) {
            let mapped = NamesOfBody.init(_.allocator);
            errdefer mapped.~init();
            for (e of raw.entries.items) {
                if (e.target_id != null) {
                    if (target_idx := by_id.get(e.target_id.?.bytes.items)) {
                        * = mapped.insertUnique(_.allocator, e.key.bytes.items, target_idx)?;
                    }
                }
            }
            names_of_bodies.append(move mapped)?;
        }
        return BodiesAndNames{ candidates: move candidates, by_id: move by_id, names_of_bodies: move names_of_bodies, };
    }
    fn findRequestOfEntry(call: ExprId, entry: ExprId): (EntryRequest?)! {
        let request: ExprId = EXPR_NONE;
        switch (_.view.parent_of_expr_fn(_.view.ctx, call)) {
            .Stmt stmt => {
                switch (_.view.stmt_kind_fn(_.view.ctx, stmt)) {
                    .Expr => { request = call; },
                    .Block, .Return, .If, .For, .Var, .Fn, .Other => return null,
                }
            },
            .Expr user => {
                const uc = (_.readCall(user)) ?? return null;
                if (uc.args.len != 1 || uc.callee != call) return null;
                let id_a = (_.readId(uc.args[0])?) ?? return null;
                defer id_a.~init();
                let id_b = (_.readId(entry)?) ?? return null;
                defer id_b.~init();
                if (!std.mem.eql(u8, id_a.bytes.items, id_b.bytes.items)) return null;
                request = user;
            },
            .File, .FnBody, .Other => return null,
        }
        if (_.view.is_dead_expr_fn(_.view.ctx, request)) return null;
        const around = (_.view.find_body_around_fn(_.view.ctx, request)) ?? return null;
        return switch (around) {
            .File => EntryRequest{ request: request, enclosing: null },
            .FnBody fn_id => if (_.view.is_evaluated_once_at_top_fn(_.view.ctx, fn_id))
                EntryRequest{ request: request, enclosing: fn_id }
            else
                null,
            .Expr, .Stmt, .Other => null,
        };
    }
    fn findBundle(*_)! {
        let call: u32 = 0;
        while (call < _.view.expr_count) : (call += 1) {
            const c = (_.readCall(call)) ?? continue;
            if (c.args.len != 3) continue;
            const literal = c.args[0];
            const cache = c.args[1];
            const entries = c.args[2];
            const is_empty_cache = switch (_.view.expr_kind_fn(_.view.ctx, cache)) {
                .Object p => p.len == 0,
                .Ident, .String, .Index, .Call, .Fn, .Unary, .Binary, .Cond, .Assign, .Array, .Other => false,
            };
            if (!is_empty_cache) continue;
            const start = (_.findStartFunction(c.callee)) ?? continue;
            const entry_elems = (_.elementsOf(entries)) ?? continue;
            if (entry_elems.len != 1) continue;
            const entry_expr = entry_elems[0];
            if (!_.isStartFunction(start)) continue;
            const req = (_.findRequestOfEntry(call, entry_expr)?) ?? continue;
            const first: u32 = _.candidates.items.len as u32;
            let parsed = (_.readBodiesAndNames(literal, first)?) ?? continue;
            errdefer parsed.~init();
            let entry_id_opt = _.readId(entry_expr)?;
            if (entry_id_opt == null) {
                parsed.~init();
                continue;
            }
            let entry_id = entry_id_opt.?;
            const entry_idx_opt = parsed.by_id.get(entry_id.bytes.items);
            entry_id.~init();
            if (entry_idx_opt == null) {
                parsed.~init();
                continue;
            }
            const entry_idx = entry_idx_opt.?;
            const rel = (entry_idx - first) as usize;
            parsed.candidates.items[rel].sites.append(SiteTime{ At: _.view.expr_pos_fn(_.view.ctx, req.request) })?;
            parsed.candidates.items[rel].calls.append(req.request)?;
            let bodies = std.array_list.Managed(u32).init(_.allocator);
            errdefer bodies.deinit();
            if (req.enclosing != null) {
                for (cand of parsed.candidates.items) { bodies.append(cand.callback)?; }
            }
            for (*cand of parsed.candidates.items) { _.candidates.append(move cand.*)?; }
            parsed.candidates.items.len = 0;
            parsed.candidates.deinit();
            if (*old := _.bootstrap) { old.~init(); }
            _.bootstrap = Bootstrap{
                function: start,
                require: SYMBOL_NONE,
                modules: SYMBOL_NONE,
                cache: SYMBOL_NONE,
                literal: literal,
                call: req.request,
                enclosing: req.enclosing,
                first_candidate: first,
                candidates: move parsed.by_id,
                names_of_bodies: move parsed.names_of_bodies,
                bodies: move bodies,
            };
            return;
        }
    }
    fn findCandidateOfBody(argument: ExprId, body: usize): usize? {
        const bundle = _.bootstrap ?? return null;
        if (body < (bundle.first_candidate as usize)) return null;
        const idx = body - (bundle.first_candidate as usize);
        if (idx >= bundle.names_of_bodies.items.len) return null;
        const skipped = _.view.skip_type_assertions_fn(_.view.ctx, argument);
        const c = (_.view.constant_fn(_.view.ctx, skipped)) ?? return null;
        const name: Atom = switch (c) { .String a => a, .Number, .Other => return null, };
        const bytes = _.view.atom_bytes_fn(_.view.ctx, name);
        if (found := bundle.names_of_bodies.items[idx].get(bytes)) { return found as usize; }
        return null;
    }
}
