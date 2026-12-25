// Source: bun-v1.5.0 src/aot/modules/wrapped/bootstrap.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import builtins_table from "../../builtins/table.cp";
import ir_gen from "../../ir/generated.cp";
import load_proj from "../../load/project.cp";
import browserify_mod from "./browserify.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const ECMAMode = ir_gen.ECMAMode;
pub const FileId = load_proj.FileId;

pub const Atom = browserify_mod.Atom;
pub const ExprId = browserify_mod.ExprId;
pub const StmtId = browserify_mod.StmtId;
pub const FnId = browserify_mod.FnId;
pub const SymbolId = browserify_mod.SymbolId;
pub const PropId = browserify_mod.PropId;
pub const CallSiteId = browserify_mod.CallSiteId;
pub const VarDeclId = browserify_mod.VarDeclId;
pub const ParamId = browserify_mod.ParamId;
pub const EXPR_NONE = browserify_mod.EXPR_NONE;
pub const SYMBOL_NONE = browserify_mod.SYMBOL_NONE;
pub const STMT_NONE: u32 = 0xFFFF_FFFF;
pub const FN_NONE: u32 = 0xFFFF_FFFF;
pub const KNOWN_EXPORTS = browserify_mod.KNOWN_EXPORTS;

pub const InnerModuleKind = browserify_mod.InnerModuleKind;
pub const ThisOfBody = browserify_mod.ThisOfBody;
pub const SiteTime = browserify_mod.SiteTime;
pub const ByteKey = browserify_mod.ByteKey;
pub const NamesOfBody = browserify_mod.NamesOfBody;

pub enum MemberUse: u8 { Read = 0, Called = 1, Stored = 2, StoredUnknown = 3, }

pub struct MemberMention { key: Atom, use_of_member: MemberUse, }

pub struct StoredMember { function: FnId, stored_at: u32, }

pub struct MemberEntry { name: Atom, stored: StoredMember?, }

pub struct BodySpan { start: u32, end: u32, }

pub struct ModuleMark { name: Atom, mode: ECMAMode, }

pub struct ModuleObject { literal: ExprId, id: SymbolId, mark: ModuleMark?, }

pub struct Parts { require: SymbolId, modules: SymbolId, cache: SymbolId, this_mode: ThisOfBody, module_object: ModuleObject?, }

pub struct Evaluation { modules: SymbolId, require: SymbolId, this_mode: ThisOfBody, }

pub union(enum) FoldConstant {
    Undefined: void,
    Null: void,
    Boolean: bool,
    Number: f64,
    String: Atom,

    fn eql(other: FoldConstant): bool {
        return switch (_) {
            .Undefined => switch (other) { .Undefined => true, else => false },
            .Null => switch (other) { .Null => true, else => false },
            .Boolean a => switch (other) { .Boolean b => a == b, else => false },
            .Number a => switch (other) { .Number b => a == b, else => false },
            .String a => switch (other) { .String b => a == b, else => false },
        };
    }
}

pub enum KnownHelperKind: u8 { Other = 0, HasOwn = 1, Export = 2, }

pub union(enum) KnownReference { Holder: SymbolId, Other: void, }

pub struct KnownFunctionInfo { helper: KnownHelperKind, relies_on_facts: bool, references: []const KnownReference, }

pub struct BootstrapHelperEntry { name: Atom, info: KnownFunctionInfo, }

pub struct InnerModule {
    callback: FnId,
    kind: InnerModuleKind,
    holder: SymbolId,
    statement: StmtId,
    caches_evaluation_error: bool,
    module_parameter: SymbolId?,
    exports_parameter: SymbolId?,
    require_parameter: SymbolId?,
    reads_this: bool,
    exports_variable: SymbolId?,
    module_variable: SymbolId?,
    id: FoldConstant?,
}

pub struct BootstrapCandidate {
    module: InnerModule,
    defined_at: u32,
    sites: std.array_list.Managed(SiteTime),
    calls: std.array_list.Managed(ExprId),
    requests: std.array_list.Managed(ExprId),
    is_refused: bool,
    exposes_module_object: bool,
    runs_again_after_throw: bool,

    static fn init(allocator: std.mem.Allocator, module: InnerModule, exposes: bool): BootstrapCandidate {
        return BootstrapCandidate{
            module: module,
            defined_at: 0,
            sites: std.array_list.Managed(SiteTime).init(allocator),
            calls: std.array_list.Managed(ExprId).init(allocator),
            requests: std.array_list.Managed(ExprId).init(allocator),
            is_refused: false,
            exposes_module_object: exposes,
            runs_again_after_throw: false,
        };
    }

    ~init() {
        _.sites.deinit();
        _.calls.deinit();
        _.requests.deinit();
    }
}

pub struct Bootstrap {
    function: FnId,
    require: SymbolId,
    modules: SymbolId,
    cache: SymbolId,
    literal: ExprId,
    module_object: ModuleObject?,
    call: ExprId,
    enclosing: FnId?,
    first_candidate: u32,
    candidates: NamesOfBody,
    names_of_bodies: std.array_list.Managed(NamesOfBody),
    bodies: std.array_list.Managed(BodySpan),
    members: std.array_list.Managed(MemberEntry),
    member_mentions: std.array_list.Managed(MemberMention),

    static fn init(
        allocator: std.mem.Allocator,
        function: FnId,
        require: SymbolId,
        modules: SymbolId,
        cache: SymbolId,
        literal: ExprId,
        module_object: ModuleObject?,
        enclosing: FnId?,
        first_candidate: u32,
        move candidates: NamesOfBody,
        move bodies: std.array_list.Managed(BodySpan),
    ): Bootstrap {
        return Bootstrap{
            function: function,
            require: require,
            modules: modules,
            cache: cache,
            literal: literal,
            module_object: module_object,
            call: EXPR_NONE,
            enclosing: enclosing,
            first_candidate: first_candidate,
            candidates: move candidates,
            names_of_bodies: std.array_list.Managed(NamesOfBody).init(allocator),
            bodies: move bodies,
            members: std.array_list.Managed(MemberEntry).init(allocator),
            member_mentions: std.array_list.Managed(MemberMention).init(allocator),
        };
    }

    ~init() {
        _.candidates.~init();
        for (*nb of _.names_of_bodies.items) nb.~init();
        _.names_of_bodies.deinit();
        _.bodies.deinit();
        _.members.deinit();
        _.member_mentions.deinit();
    }

    fn isBrowserify(): bool { return _.call != EXPR_NONE; }

    fn isInBody(position: u32): bool {
        const items = _.bodies.items;
        let lo: usize = 0;
        let hi: usize = items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (items[mid].start <= position) { lo = mid + 1; } else { hi = mid; }
        }
        return lo > 0 && position < items[lo - 1].end;
    }
}

pub enum FnKind: u8 { Decl = 0, Expr = 1, Arrow = 2, Method = 3, }

pub enum BindingKind: u8 {
    Var = 0,
    Function = 1,
    FunctionName = 2,
    Parameter = 3,
    SimpleCatchParameter = 4,
    Let = 5,
    Const = 6,
    Other = 7,
}

pub union(enum) ParentNode {
    None: void,
    File: void,
    Expr: ExprId,
    Stmt: StmtId,
    VarInit: VarDeclId,
    FnBody: FnId,
}

pub union(enum) CodeUnit {
    File: void,
    Function: FnId,

    fn eql(other: CodeUnit): bool {
        return switch (_) {
            .File => switch (other) { .File => true, else => false },
            .Function a => switch (other) { .Function b => a == b, else => false },
        };
    }
}

pub union(enum) BindingTarget { Symbol: SymbolId, Arguments: void, CommonJs: void, Free: void, }

pub union(enum) FnOwner { None: void, Expr: ExprId, Stmt: StmtId, }

pub enum PropKind: u8 { Init = 0, Method = 1, Other = 2, }

pub struct PropRecord { kind: PropKind, key_name: Atom?, value: ExprId, is_proto_setter: bool, }

pub struct MemberAccess { object: ExprId, name: Atom, }

pub struct AssignExpr { is_plain: bool, target: ExprId, value: ExprId, }

pub struct CallExpr { callee: ExprId, args: []const ExprId, is_chain: bool, is_tagged_template: bool, }

pub struct BinaryExpr { is_not_eq_eq: bool, is_comma: bool, left: ExprId, right: ExprId, }

pub struct IfStmt { test_expr: ExprId, yes: StmtId, has_no: bool, }

pub struct SymbolExprPair { symbol: SymbolId, expr: ExprId, }

pub struct SymbolPair { first: SymbolId, second: SymbolId, }

pub struct ExprCandidatePair { call: ExprId, candidate: usize, }

pub struct AtomFnPair { name: Atom, callback: FnId, }

pub struct BootstrapHostView {
    ctx: *!?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    every_object_has_fn: *const fn (*!?, Atom): bool,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    outermost_type_assertion_fn: *const fn (*!?, ExprId): ExprId,
    type_assertion_operand_fn: *const fn (*!?, ExprId): ExprId?,
    is_ident_expr_fn: *const fn (*!?, ExprId): bool,
    is_evaluated_ident_fn: *const fn (*!?, ExprId): bool,
    binding_of_expr_fn: *const fn (*!?, ExprId): BindingTarget,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    is_dead_stmt_fn: *const fn (*!?, StmtId): bool,
    is_decision_constant_fn: *const fn (*!?, ExprId): bool,
    constant_of_expr_fn: *const fn (*!?, ExprId): FoldConstant?,
    index_access_fn: *const fn (*!?, ExprId): SymbolPair?,
    member_key_fn: *const fn (*!?, ExprId): MemberAccess?,
    var_decls_of_stmt_fn: *const fn (*!?, StmtId): ([]const VarDeclId)?,
    read_var_decl_fn: *const fn (*!?, VarDeclId): SymbolExprPair?,
    var_decl_has_init_fn: *const fn (*!?, VarDeclId): bool,
    var_stmt_of_decl_fn: *const fn (*!?, VarDeclId): StmtId,
    binding_kind_fn: *const fn (*!?, SymbolId): BindingKind,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    is_visible_to_eval_fn: *const fn (*!?, SymbolId): bool,
    is_exported_symbol_fn: *const fn (*!?, SymbolId): bool,
    binding_init_expr_fn: *const fn (*!?, SymbolId): ExprId?,
    symbol_code_unit_fn: *const fn (*!?, SymbolId): CodeUnit,
    binary_expr_fn: *const fn (*!?, ExprId): BinaryExpr?,
    block_stmts_fn: *const fn (*!?, StmtId): ([]const StmtId)?,
    object_props_fn: *const fn (*!?, ExprId): ([]const PropId)?,
    prop_record_fn: *const fn (*!?, PropId): PropRecord,
    call_expr_fn: *const fn (*!?, ExprId): CallExpr?,
    assign_expr_fn: *const fn (*!?, ExprId): AssignExpr?,
    is_delete_unary_fn: *const fn (*!?, ExprId): bool,
    is_spread_expr_fn: *const fn (*!?, ExprId): bool,
    is_array_expr_fn: *const fn (*!?, ExprId): bool,
    fn_of_expr_fn: *const fn (*!?, ExprId): FnId?,
    is_assignment_target_fn: *const fn (*!?, ExprId): bool,
    if_stmt_fn: *const fn (*!?, StmtId): IfStmt?,
    return_stmt_expr_fn: *const fn (*!?, StmtId): ExprId?,
    is_return_stmt_fn: *const fn (*!?, StmtId): bool,
    expr_stmt_fn: *const fn (*!?, StmtId): ExprId?,
    is_directive_or_empty_or_fn_stmt_fn: *const fn (*!?, StmtId): bool,
    is_directive_stmt_fn: *const fn (*!?, StmtId): bool,
    stmt_runs_once_fn: *const fn (*!?, StmtId): bool,
    stmt_is_block_or_if_fn: *const fn (*!?, StmtId): bool,
    parent_of_expr_fn: *const fn (*!?, ExprId): ParentNode,
    parent_of_stmt_fn: *const fn (*!?, StmtId): ParentNode,
    fn_count_fn: *const fn (*!?): u32,
    expr_count_fn: *const fn (*!?): u32,
    fn_kind_fn: *const fn (*!?, FnId): FnKind,
    fn_param_count_fn: *const fn (*!?, FnId): usize,
    fn_is_async_or_gen_fn: *const fn (*!?, FnId): bool,
    fn_is_strict_fn: *const fn (*!?, FnId): bool,
    fn_block_stmts_fn: *const fn (*!?, FnId): ([]const StmtId)?,
    file_body_stmts_fn: *const fn (*!?): []const StmtId,
    fn_returns_fn: *const fn (*!?, FnId): []const StmtId,
    fn_declared_symbol_fn: *const fn (*!?, FnId): SymbolId?,
    fn_enclosing_fn: *const fn (*!?, FnId): FnId?,
    fn_owner_fn: *const fn (*!?, FnId): FnOwner,
    fn_finds_itself_fn: *const fn (*!?, FnId): bool,
    fn_called_only_where_written_fn: *const fn (*!?, FnId): bool,
    fn_reads_own_this_fn: *const fn (*!?, FnId): bool,
    fn_reads_this_of_call_fn: *const fn (*!?, FnId): bool,
    can_be_body_fn: *const fn (*!?, FnId, InnerModuleKind, ThisOfBody): bool,
    find_plain_param_fn: *const fn (*!?, FnId, usize): SymbolId?,
    find_reassigned_param_fn: *const fn (*!?, FnId, usize): SymbolId?,
    expr_pos_fn: *const fn (*!?, ExprId): u32,
    expr_end_fn: *const fn (*!?, ExprId): u32,
    stmt_span_fn: *const fn (*!?, StmtId): BodySpan,
    is_in_known_eval_fn: *const fn (*!?, u32): bool,
    find_site_time_fn: *const fn (*!?, ExprId, u32): SiteTime?,
    find_functions_around_fn: *const fn (*!?, std.mem.Allocator, ExprId): (std.array_list.Managed(FnId))!std.mem.Allocator.Error,
    helper_function_fn: *const fn (*!?, FnId): KnownFunctionInfo?,
    implicit_reads_fn: *const fn (*!?): []const BindingTarget,

    fn atomBytes(atom: Atom): []const u8 { return _.atom_bytes_fn(_.ctx, atom); }
    fn everyObjectHas(atom: Atom): bool { return _.every_object_has_fn(_.ctx, atom); }
    fn skipTypeAssertions(expr: ExprId): ExprId { return _.skip_type_assertions_fn(_.ctx, expr); }
    fn outermostTypeAssertion(expr: ExprId): ExprId { return _.outermost_type_assertion_fn(_.ctx, expr); }
    fn typeAssertionOperand(expr: ExprId): ExprId? { return _.type_assertion_operand_fn(_.ctx, expr); }
    fn isIdentExpr(expr: ExprId): bool { return _.is_ident_expr_fn(_.ctx, expr); }
    fn isEvaluatedIdent(expr: ExprId): bool { return _.is_evaluated_ident_fn(_.ctx, expr); }
    fn bindingOfExpr(expr: ExprId): BindingTarget { return _.binding_of_expr_fn(_.ctx, expr); }
    fn isDeadExpr(expr: ExprId): bool { return _.is_dead_expr_fn(_.ctx, expr); }
    fn isDeadStmt(stmt: StmtId): bool { return _.is_dead_stmt_fn(_.ctx, stmt); }
    fn isDecisionConstant(expr: ExprId): bool { return _.is_decision_constant_fn(_.ctx, expr); }
    fn constantOfExpr(expr: ExprId): FoldConstant? { return _.constant_of_expr_fn(_.ctx, expr); }
    fn memberKey(expr: ExprId): MemberAccess? { return _.member_key_fn(_.ctx, expr); }
    fn parentOfExpr(expr: ExprId): ParentNode { return _.parent_of_expr_fn(_.ctx, expr); }
    fn parentOfStmt(stmt: StmtId): ParentNode { return _.parent_of_stmt_fn(_.ctx, stmt); }
}

fn lessThanBodySpan(_: void, a: BodySpan, b: BodySpan): bool {
    if (a.start != b.start) return a.start < b.start;
    return a.end < b.end;
}

fn lessThanSymbolId(_: void, a: SymbolId, b: SymbolId): bool {
    return a < b;
}

fn isAllAsciiDigits(bytes: []const u8): bool {
    for (b of bytes) { if (b < '0' || b > '9') return false; }
    return true;
}

fn formatU64Buf(buf: *[24]u8, value: u64): []const u8 {
    let n = value;
    let i: usize = 24;
    if (n == 0) {
        i -= 1;
        buf[i] = '0';
        return buf[i..24];
    }
    while (n > 0) {
        i -= 1;
        buf[i] = @intCast('0' + (n % 10));
        n /= 10;
    }
    return buf[i..24];
}

pub struct BootstrapFinder {
    allocator: std.mem.Allocator,
    host: BootstrapHostView,
    replaced_builtins: []const u32,
    candidates: std.array_list.Managed(BootstrapCandidate),
    bootstrap: Bootstrap?,

    static fn init(allocator: std.mem.Allocator, host: BootstrapHostView, replaced_builtins: []const u32): BootstrapFinder {
        return BootstrapFinder{
            allocator: allocator,
            host: host,
            replaced_builtins: replaced_builtins,
            candidates: std.array_list.Managed(BootstrapCandidate).init(allocator),
            bootstrap: null,
        };
    }

    ~init() {
        for (*c of _.candidates.items) c.~init();
        _.candidates.deinit();
        if (_.bootstrap != null) { _.bootstrap.?.~init(); }
    }

    fn keeps(builtin: BuiltinId): bool {
        for (wire of _.replaced_builtins) {
            if (b := BuiltinId.fromWire(wire)) { if (b == builtin) return false; }
        }
        return true;
    }

    fn symbolOf(name: ExprId): SymbolId? {
        const inner = _.host.skipTypeAssertions(name);
        if (!_.host.isIdentExpr(inner)) return null;
        return switch (_.host.bindingOfExpr(inner)) {
            .Symbol sym => sym,
            else => null,
        };
    }

    fn names(expression: ExprId, symbol: SymbolId): bool {
        if (sym := _.symbolOf(expression)) return sym == symbol;
        return false;
    }

    fn readElement(expression: ExprId): SymbolPair? {
        if (expression == EXPR_NONE) return null;
        return _.host.index_access_fn(_.host.ctx, expression);
    }

    fn isExportsOfSymbol(expression: ExprId, symbol: SymbolId): bool {
        const mem = _.host.memberKey(expression) ?? return false;
        return mem.name == KNOWN_EXPORTS && _.names(mem.object, symbol);
    }

    fn readOnlyDeclaration(statement: StmtId): SymbolExprPair? {
        const decls = _.host.var_decls_of_stmt_fn(_.host.ctx, statement) ?? return null;
        if (decls.len != 1) return null;
        return _.host.read_var_decl_fn(_.host.ctx, decls[0]);
    }

    fn hasNoDeadZone(symbol: SymbolId): bool {
        return switch (_.host.binding_kind_fn(_.host.ctx, symbol)) {
            .Var => true,
            .Function => true,
            .FunctionName => true,
            .Parameter => true,
            .SimpleCatchParameter => true,
            else => false,
        };
    }

    fn isUndefined(expression: ExprId): bool {
        const inner = _.host.skipTypeAssertions(expression);
        if (c := _.host.constantOfExpr(inner)) {
            return switch (c) {
                .Undefined => true,
                else => false,
            };
        }
        return false;
    }

    fn testsForValue(test_expr: ExprId, symbol: SymbolId): bool {
        const bin = _.host.binary_expr_fn(_.host.ctx, test_expr) ?? return false;
        if (!bin.is_not_eq_eq) return false;
        return (_.names(bin.left, symbol) && _.isUndefined(bin.right)) || (_.names(bin.right, symbol) && _.isUndefined(bin.left));
    }

    fn readOnlyStatement(statement: StmtId): StmtId? {
        if (stmts := _.host.block_stmts_fn(_.host.ctx, statement)) {
            if (stmts.len == 1) return stmts[0];
            return null;
        }
        return statement;
    }

    fn isNewModuleObject(value: ExprId): bool {
        const props = _.host.object_props_fn(_.host.ctx, value) ?? return false;
        let has_exports = false;
        for (pid of props) {
            const prop = _.host.prop_record_fn(_.host.ctx, pid);
            const name = prop.key_name ?? return false;
            if (prop.kind != .Init) return false;
            if (name == KNOWN_EXPORTS) {
                has_exports = true;
                const inner_props = _.host.object_props_fn(_.host.ctx, prop.value) ?? return false;
                if (inner_props.len != 0) return false;
            } else {
                if (prop.is_proto_setter) return false;
                const ok_sym = if (s := _.symbolOf(prop.value)) _.hasNoDeadZone(s) else false;
                const ok_const = _.host.constantOfExpr(prop.value) != null;
                if (!ok_sym && !ok_const) return false;
            }
        }
        return has_exports;
    }

    fn readEvaluation(call: ExprId, key: SymbolId, module: SymbolId): Evaluation? {
        const call_rec = _.host.call_expr_fn(_.host.ctx, call) ?? return null;
        if (call_rec.is_chain) return null;

        let callee = call_rec.callee;
        let this_mode = ThisOfBody.Unknown;
        let arg_start: usize = 0;

        if (mem := _.host.memberKey(call_rec.callee)) {
            if (std.mem.eql(u8, _.host.atomBytes(mem.name), "call") && _.keeps(.FunctionPrototypeCall) && call_rec.args.len == 4) {
                if (!_.isExportsOfSymbol(call_rec.args[0], module)) return null;
                callee = mem.object;
                this_mode = .Exports;
                arg_start = 1;
            }
        }
        const elem = _.readElement(callee) ?? return null;
        if (call_rec.args.len - arg_start != 3) return null;
        const mod_arg = call_rec.args[arg_start];
        const exp_arg = call_rec.args[arg_start + 1];
        const req_arg = call_rec.args[arg_start + 2];

        const is_eval = elem.second == key && _.names(mod_arg, module) && _.isExportsOfSymbol(exp_arg, module);
        const require_sym = _.symbolOf(req_arg) ?? return null;
        if (!is_eval) return null;
        return Evaluation{
            modules: elem.first,
            require: require_sym,
            this_mode: this_mode,
        };
    }

    fn readMark(expression: ExprId, module: SymbolId): Atom? {
        const assign = _.host.assign_expr_fn(_.host.ctx, expression) ?? return null;
        if (!assign.is_plain) return null;
        const mem = _.host.memberKey(assign.target) ?? return null;
        if (mem.name == KNOWN_EXPORTS || !_.names(mem.object, module)) return null;
        const val = _.host.constantOfExpr(assign.value) ?? return null;
        const is_true = switch (val) {
            .Boolean b => b,
            else => false,
        };
        return if (is_true) mem.name else null;
    }

    fn readModuleObject(function: FnId, literal: ExprId, key: SymbolId, marks: []const Atom): ModuleObject? {
        const props = _.host.object_props_fn(_.host.ctx, literal) ?? return null;
        let seen_names = std.array_list.Managed(Atom).init(_.allocator);
        defer seen_names.deinit();
        for (pid of props) {
            const prop = _.host.prop_record_fn(_.host.ctx, pid);
            const name = prop.key_name ?? return null;
            if (isAllAsciiDigits(_.host.atomBytes(name))) return null;
            if (sym := _.symbolOf(prop.value)) { if (sym != key) return null; }
            for (prev of seen_names.items) { if (prev == name) return null; }
            seen_names.append(name) catch return null;
        }
        if (marks.len > 1 || !_.host.is_stable_binding_fn(_.host.ctx, key)) return null;
        const mode: ECMAMode = if (_.host.fn_is_strict_fn(_.host.ctx, function)) .Strict else .Sloppy;
        const mark: ModuleMark? = if (marks.len == 1) ModuleMark{ name: marks[0], mode: mode } else null;
        return ModuleObject{
            literal: literal,
            id: key,
            mark: mark,
        };
    }

    fn canExposeModuleObject(candidate: usize): bool {
        const callback = _.candidates.items[candidate].module.callback;
        if (_.bootstrap == null) return false;
        const bs = &_.bootstrap.?;
        if (candidate < @as(usize, bs.first_candidate)) return false;
        const mod_obj = bs.module_object ?? return false;
        if (mod_obj.mark == null) return true;
        const returns = _.host.fn_returns_fn(_.host.ctx, callback);
        for (stmt of returns) { if (!_.host.isDeadStmt(stmt)) return false; }
        return true;
    }

    fn findIdsOfModules(*_) {
        let idx: usize = 0;
        while (idx < _.candidates.items.len) : (idx += 1) {
            if (!_.candidates.items[idx].exposes_module_object) continue;
            let first: FoldConstant? = null;
            let has_first = false;
            let has_one = true;
            for (call of _.candidates.items[idx].calls.items) {
                const cur = _.readArgument(call, 0);
                if (!has_first) {
                    first = cur;
                    has_first = true;
                } else if (!optConstEql(cur, first)) { has_one = false; }
            }
            for (call of _.candidates.items[idx].requests.items) {
                const cur = _.readArgument(call, 1);
                if (!has_first) {
                    first = cur;
                    has_first = true;
                } else if (!optConstEql(cur, first)) { has_one = false; }
            }
            _.candidates.items[idx].module.id = first;
            if (!has_one) _.candidates.items[idx].is_refused = true;
        }
    }

    fn readArgument(call: ExprId, at: usize): FoldConstant? {
        const call_rec = _.host.call_expr_fn(_.host.ctx, call) ?? return null;
        if (at >= call_rec.args.len) return null;
        const arg = _.host.skipTypeAssertions(call_rec.args[at]);
        return _.host.constantOfExpr(arg);
    }

    fn pushOperands(expression: ExprId, operands: *std.array_list.Managed(ExprId))! {
        if (bin := _.host.binary_expr_fn(_.host.ctx, expression)) {
            if (bin.is_comma) {
                _.pushOperands(bin.left, operands)?;
                _.pushOperands(bin.right, operands)?;
                return;
            }
        }
        operands.append(expression)?;
    }

    fn readRequireFunction(function: FnId): Parts? {
        const body = _.host.fn_block_stmts_fn(_.host.ctx, function) ?? return null;
        if (_.host.fn_is_async_or_gen_fn(_.host.ctx, function)) return null;
        if (_.host.fn_kind_fn(_.host.ctx, function) != .Decl) return null;
        if (_.host.fn_param_count_fn(_.host.ctx, function) != 1) return null;
        if (body.len < 4 || body.len > 6) return null;

        const decl0 = _.readOnlyDeclaration(body[0]) ?? return null;
        const cached = decl0.symbol;
        const elem0 = _.readElement(decl0.expr) ?? return null;
        const cache = elem0.first;
        const key = elem0.second;
        const param0 = _.host.find_plain_param_fn(_.host.ctx, function, 0) ?? return null;
        if (param0 != key) return null;

        const if_rec = _.host.if_stmt_fn(_.host.ctx, body[1]) ?? return null;
        const yes_stmt = _.readOnlyStatement(if_rec.yes) ?? return null;
        if (!_.host.is_return_stmt_fn(_.host.ctx, yes_stmt)) return null;
        const ret_expr = _.host.return_stmt_expr_fn(_.host.ctx, yes_stmt) ?? return null;
        if (if_rec.has_no || !_.testsForValue(if_rec.test_expr, cached) || !_.isExportsOfSymbol(ret_expr, cached)) { return null; }

        const decl2 = _.readOnlyDeclaration(body[2]) ?? return null;
        const module = decl2.symbol;
        const assign = _.host.assign_expr_fn(_.host.ctx, decl2.expr) ?? return null;
        if (!assign.is_plain) return null;
        const target_elem = _.readElement(assign.target) ?? return null;
        if (target_elem.first != cache || target_elem.second != key || !_.isNewModuleObject(assign.value)) { return null; }

        let operands = std.array_list.Managed(ExprId).init(_.allocator);
        defer operands.deinit();
        let si: usize = 3;
        while (si < body.len) : (si += 1) {
            if (si + 1 < body.len) {
                const expr = _.host.expr_stmt_fn(_.host.ctx, body[si]) ?? return null;
                _.pushOperands(expr, &operands) catch return null;
            } else {
                if (!_.host.is_return_stmt_fn(_.host.ctx, body[si])) return null;
                const expr = _.host.return_stmt_expr_fn(_.host.ctx, body[si]) ?? return null;
                _.pushOperands(expr, &operands) catch return null;
            }
        }
        if (operands.items.len < 2) return null;
        const answer = operands.items[operands.items.len - 1];
        const evaluation = operands.items[0];
        const eval_rec = _.readEvaluation(evaluation, key, module) ?? return null;
        if (!_.isExportsOfSymbol(answer, module)) return null;

        let marks = std.array_list.Managed(Atom).init(_.allocator);
        defer marks.deinit();
        let mi: usize = 1;
        while (mi + 1 < operands.items.len) : (mi += 1) {
            const m = _.readMark(operands.items[mi], module) ?? return null;
            marks.append(m) catch return null;
        }
        const mod_obj = _.readModuleObject(function, assign.value, key, marks.items);
        const fn_sym = _.host.fn_declared_symbol_fn(_.host.ctx, function) ?? return null;
        if (fn_sym != eval_rec.require || eval_rec.modules == cache) return null;

        const syms: [3]SymbolId = [ eval_rec.require, eval_rec.modules, cache ];
        for (s of syms) {
            if (!_.host.is_stable_binding_fn(_.host.ctx, s)) return null;
            if (_.host.is_visible_to_eval_fn(_.host.ctx, s)) return null;
            if (_.host.is_exported_symbol_fn(_.host.ctx, s)) return null;
        }
        return Parts{
            require: eval_rec.require,
            modules: eval_rec.modules,
            cache: cache,
            this_mode: eval_rec.this_mode,
            module_object: mod_obj,
        };
    }

    fn isEvaluatedOnceAtTop(function: FnId): bool {
        let cur = function;
        while (true) {
            const p = _.findBodyThatEvaluates(cur) ?? return false;
            switch (p) {
                .File => return true,
                .FnBody around => { cur = around; },
                else => return false,
            }
        }
    }

    fn findOnlyCall(function: FnId, written: ExprId): ExprId? {
        const kind = _.host.fn_kind_fn(_.host.ctx, function);
        if (kind != .Expr && kind != .Arrow) return null;
        if (_.host.fn_finds_itself_fn(_.host.ctx, function)) return null;

        let callee = _.host.outermostTypeAssertion(written);
        let user = switch (_.host.parentOfExpr(callee)) {
            .Expr u => if (u != EXPR_NONE) u else return null,
            else => return null,
        };
        if (mem := _.host.memberKey(user)) {
            if (mem.object != callee || !std.mem.eql(u8, _.host.atomBytes(mem.name), "call") || !_.keeps(.FunctionPrototypeCall)) { return null; }
            callee = _.host.outermostTypeAssertion(user);
            user = switch (_.host.parentOfExpr(callee)) {
                .Expr u => if (u != EXPR_NONE) u else return null,
                else => return null,
            };
        }
        const call_rec = _.host.call_expr_fn(_.host.ctx, user) ?? return null;
        if (call_rec.callee == callee && !call_rec.is_chain) return user;
        return null;
    }

    fn findBodyThatEvaluates(function: FnId): ParentNode? {
        const written = switch (_.host.fn_owner_fn(_.host.ctx, function)) {
            .Expr e => e,
            else => return null,
        };
        if (_.host.fn_is_async_or_gen_fn(_.host.ctx, function)) return null;
        if (call := _.findOnlyCall(function, written)) { return _.findBodyAround(call); }
        return _.findBodyThatPasses(function, written);
    }

    fn findBodyAround(expression: ExprId): ParentNode? {
        let expr = expression;
        let stmt: StmtId = @as(StmtId, STMT_NONE);
        while (true) {
            switch (_.host.parentOfExpr(expr)) {
                .Expr outer => {
                    if (outer == EXPR_NONE) return null;
                    expr = outer;
                },
                .VarInit decl => {
                    stmt = _.host.var_stmt_of_decl_fn(_.host.ctx, decl);
                    break;
                },
                .Stmt s => {
                    stmt = s;
                    break;
                },
                .FnBody f => return ParentNode{ .FnBody = f },
                else => return null,
            }
        }
        if (!_.host.stmt_runs_once_fn(_.host.ctx, stmt)) return null;
        while (true) {
            switch (_.host.parentOfStmt(stmt)) {
                .File => return ParentNode{ .File = {} },
                .FnBody f => return ParentNode{ .FnBody = f },
                .Stmt outer => {
                    if (!_.host.stmt_is_block_or_if_fn(_.host.ctx, outer)) return null;
                    stmt = outer;
                },
                else => return null,
            }
        }
    }

    fn findBodyThatPasses(function: FnId, written: ExprId): ParentNode? {
        const arg = _.host.outermostTypeAssertion(written);
        const call = switch (_.host.parentOfExpr(arg)) {
            .Expr c => if (c != EXPR_NONE) c else return null,
            else => return null,
        };
        const call_rec = _.host.call_expr_fn(_.host.ctx, call) ?? return null;
        let place_opt: usize? = null;
        let ai: usize = 0;
        while (ai < call_rec.args.len) : (ai += 1) {
            if (_.host.is_spread_expr_fn(_.host.ctx, call_rec.args[ai])) return null;
            if (call_rec.args[ai] == arg && place_opt == null) place_opt = ai;
        }
        let place = place_opt ?? return null;
        const kind = _.host.fn_kind_fn(_.host.ctx, function);
        if ((kind != .Expr && kind != .Arrow) || _.host.fn_finds_itself_fn(_.host.ctx, function)) { return null; }
        let callee = _.host.skipTypeAssertions(call_rec.callee);
        if (mem := _.host.memberKey(callee)) {
            callee = _.host.skipTypeAssertions(mem.object);
            if (place == 0) return null;
            place -= 1;
        }
        const taker = _.host.fn_of_expr_fn(_.host.ctx, callee) ?? return null;
        const only_call = _.findOnlyCall(taker, callee) ?? return null;
        if (only_call != call) return null;
        const param = _.host.find_plain_param_fn(_.host.ctx, taker, place) ?? return null;
        if (_.host.is_visible_to_eval_fn(_.host.ctx, param)) return null;

        let entry: ExprId? = null;
        const expr_count = _.host.expr_count_fn(_.host.ctx);
        let eid: u32 = 0;
        while (eid < expr_count) : (eid += 1) {
            if (!_.host.isEvaluatedIdent(eid) || _.host.isDeadExpr(eid)) continue;
            const bound_sym = switch (_.host.bindingOfExpr(eid)) {
                .Symbol s => s,
                else => continue,
            };
            if (bound_sym != param) continue;
            const named = _.host.outermostTypeAssertion(eid);
            const user = switch (_.host.parentOfExpr(named)) {
                .Expr u => if (u != EXPR_NONE) u else return null,
                else => return null,
            };
            const ucall = _.host.call_expr_fn(_.host.ctx, user) ?? return null;
            if (ucall.callee != named || ucall.is_chain || entry != null) return null;
            entry = user;
        }
        const ent = entry ?? return null;
        const body_around = _.findBodyAround(ent) ?? return null;
        return switch (body_around) {
            .FnBody around => if (around == taker) _.findBodyThatEvaluates(taker) else null,
            else => null,
        };
    }

    fn isFilledFirst(enclosing: FnId?, parts: Parts): bool {
        const stmts = if (f := enclosing) (_.host.fn_block_stmts_fn(_.host.ctx, f) ?? return false) else _.host.file_body_stmts_fn(_.host.ctx);
        const limit = if (stmts.len < 64) stmts.len else 64;
        let missing_modules = true;
        let missing_cache = true;
        let i: usize = 0;
        while (i < limit) : (i += 1) {
            if (_.host.is_directive_or_empty_or_fn_stmt_fn(_.host.ctx, stmts[i])) {
            } else if (decls := _.host.var_decls_of_stmt_fn(_.host.ctx, stmts[i])) {
                for (d of decls) {
                    if (!_.host.var_decl_has_init_fn(_.host.ctx, d)) continue;
                    const pair = _.host.read_var_decl_fn(_.host.ctx, d) ?? return false;
                    if (pair.symbol == parts.modules) { missing_modules = false; } else if (pair.symbol == parts.cache) { missing_cache = false; } else { return false; }
                }
            } else { return false; }
            if (!missing_modules && !missing_cache) return true;
        }
        return false;
    }

    fn readBody(property: PropId, this_mode: ThisOfBody): AtomFnPair? {
        const prop = _.host.prop_record_fn(_.host.ctx, property);
        const name = prop.key_name ?? return null;
        if ((prop.kind != .Init && prop.kind != .Method) || prop.is_proto_setter) return null;
        const callback = _.host.fn_of_expr_fn(_.host.ctx, _.host.skipTypeAssertions(prop.value)) ?? return null;
        if (!_.host.can_be_body_fn(_.host.ctx, callback, .CommonJs, this_mode)) return null;
        return AtomFnPair{ name: name, callback: callback };
    }

    fn readCandidate(callback: FnId, positions: [3]usize): BootstrapCandidate? {
        const count = _.host.fn_param_count_fn(_.host.ctx, callback);
        if (count > 3) return null;
        const mod_pos = positions[0];
        const exp_pos = positions[1];
        const req_pos = positions[2];

        const exports_var = _.host.find_reassigned_param_fn(_.host.ctx, callback, exp_pos);
        const module_var = _.host.find_reassigned_param_fn(_.host.ctx, callback, mod_pos);

        let mod_param: SymbolId? = null;
        if (module_var != null) { mod_param = module_var; } else if (mod_pos < count) { mod_param = _.host.find_plain_param_fn(_.host.ctx, callback, mod_pos) ?? return null; }

        let exp_param: SymbolId? = null;
        if (exports_var == null && exp_pos < count) { exp_param = _.host.find_plain_param_fn(_.host.ctx, callback, exp_pos) ?? return null; }

        let req_param: SymbolId? = null;
        if (req_pos < count) { req_param = _.host.find_plain_param_fn(_.host.ctx, callback, req_pos) ?? return null; }

        return BootstrapCandidate.init(_.allocator, InnerModule{
            callback: callback,
            kind: .CommonJs,
            holder: SYMBOL_NONE,
            statement: STMT_NONE,
            caches_evaluation_error: false,
            module_parameter: mod_param,
            exports_parameter: exp_param,
            require_parameter: req_param,
            reads_this: _.host.fn_reads_this_of_call_fn(_.host.ctx, callback),
            exports_variable: exports_var,
            module_variable: null,
            id: null,
        }, module_var != null);
    }

    fn listPositionsOf(cands: []const BootstrapCandidate): (std.array_list.Managed(BodySpan))! {
        let bodies = std.array_list.Managed(BodySpan).init(_.allocator);
        errdefer bodies.deinit();
        for (c of cands) {
            const span = switch (_.host.fn_owner_fn(_.host.ctx, c.module.callback)) {
                .Expr written => BodySpan{
                    start: _.host.expr_pos_fn(_.host.ctx, written),
                    end: _.host.expr_end_fn(_.host.ctx, written),
                },
                else => BodySpan{ start: 0, end: std.math.maxInt(u32) },
            };
            bodies.append(span)?;
        }
        const empty_ctx: void = undefined;
        std.mem.sort(BodySpan, bodies.items, empty_ctx, lessThanBodySpan);
        return move bodies;
    }

    fn findBootstrap(*_)! {
        const fn_count = _.host.fn_count_fn(_.host.ctx);
        let fid: u32 = 0;
        while (fid < fn_count) : (fid += 1) {
            const parts = _.readRequireFunction(fid) ?? continue;
            const enclosing = _.host.fn_enclosing_fn(_.host.ctx, fid);
            const lit_raw = _.host.binding_init_expr_fn(_.host.ctx, parts.modules) ?? continue;
            const cache_raw = _.host.binding_init_expr_fn(_.host.ctx, parts.cache) ?? continue;
            const literal = _.host.skipTypeAssertions(lit_raw);
            const cache = _.host.skipTypeAssertions(cache_raw);

            const expected_cu: CodeUnit = if (enc := enclosing) CodeUnit{ .Function = enc } else CodeUnit{ .File = {} };
            const syms: [3]SymbolId = [ parts.require, parts.modules, parts.cache ];
            let own_scope = true;
            for (s of syms) {
                if (!_.host.symbol_code_unit_fn(_.host.ctx, s).eql(expected_cu)) {
                    own_scope = false;
                    break;
                }
            }
            if (!own_scope) continue;
            const cache_props = _.host.object_props_fn(_.host.ctx, cache) ?? continue;
            if (cache_props.len != 0) continue;
            if (enc := enclosing) { if (!_.isEvaluatedOnceAtTop(enc)) continue; }
            if (!_.isFilledFirst(enclosing, parts)) continue;

            const props = _.host.object_props_fn(_.host.ctx, literal) ?? continue;
            const first: u32 = @intCast(_.candidates.items.len);
            let local_cands = std.array_list.Managed(BootstrapCandidate).init(_.allocator);
            defer {
                for (*c of local_cands.items) c.~init();
                local_cands.deinit();
            }
            let by_name = NamesOfBody.init(_.allocator);
            errdefer by_name.~init();

            let ok = true;
            let cur_idx: u32 = first;
            for (pid of props) {
                const pair_opt = _.readBody(pid, parts.this_mode);
                if (pair_opt == null) {
                    ok = false;
                    break;
                }
                const pair = pair_opt.?;
                if (_.host.everyObjectHas(pair.name)) {
                    ok = false;
                    break;
                }
                const inserted = by_name.insertUnique(_.allocator, _.host.atomBytes(pair.name), cur_idx)?;
                if (!inserted) {
                    ok = false;
                    break;
                }
                let cand_opt = _.readCandidate(pair.callback, [ @as(usize, 0), 1, 2 ]);
                if (cand_opt == null) {
                    ok = false;
                    break;
                }
                local_cands.append(move cand_opt.?)?;
                cur_idx += 1;
            }
            if (!ok) {
                by_name.~init();
                continue;
            }

            if (parts.module_object == null) {
                let exposes_unknown = false;
                for (c of local_cands.items) {
                    if (c.exposes_module_object) {
                        exposes_unknown = true;
                        break;
                    }
                }
                if (exposes_unknown) {
                    by_name.~init();
                    continue;
                }
            }

            let bodies = _.listPositionsOf(local_cands.items)?;
            errdefer bodies.deinit();

            let ci: usize = 0;
            while (ci < local_cands.items.len) : (ci += 1) {
                _.candidates.append(move local_cands.items[ci])?;
                local_cands.items[ci] = BootstrapCandidate.init(_.allocator, InnerModule{
                    callback: 0,
                    kind: .CommonJs,
                    holder: SYMBOL_NONE,
                    statement: STMT_NONE,
                    caches_evaluation_error: false,
                    module_parameter: null,
                    exports_parameter: null,
                    require_parameter: null,
                    reads_this: false,
                    exports_variable: null,
                    module_variable: null,
                    id: null,
                }, false);
            }

            _.bootstrap = Bootstrap.init(
                _.allocator,
                fid,
                parts.require,
                parts.modules,
                parts.cache,
                literal,
                parts.module_object,
                enclosing,
                first,
                move by_name,
                move bodies,
            );
            return;
        }
    }

    fn findCandidateNamed(argument: ExprId): usize? {
        const c = _.host.constantOfExpr(_.host.skipTypeAssertions(argument)) ?? return null;
        if (_.bootstrap == null) return null;
        const bs = &_.bootstrap.?;
        return switch (c) {
            .String name => if (idx := bs.candidates.get(_.host.atomBytes(name))) @as(usize, idx) else null,
            .Number num => {
                if (num >= 0.0 && num < 4294967295.0 && @floor(num) == num) {
                    let buf: [24]u8 = undefined;
                    const text = formatU64Buf(&buf, @as(u64, @intFromFloat(num)));
                    if (idx := bs.candidates.get(text)) return @as(usize, idx);
                }
                return null;
            },
            else => null,
        };
    }

    fn findCandidateOfBody(argument: ExprId, body: usize): usize? {
        if (_.bootstrap == null) return null;
        const bs = &_.bootstrap.?;
        if (body >= bs.names_of_bodies.items.len) return null;
        const c = _.host.constantOfExpr(_.host.skipTypeAssertions(argument)) ?? return null;
        return switch (c) {
            .String name => if (idx := bs.names_of_bodies.items[body].get(_.host.atomBytes(name))) @as(usize, idx) else null,
            else => null,
        };
    }

    fn findRequiredCandidate(name: ExprId, body: usize): ExprCandidatePair? {
        const callee = _.host.outermostTypeAssertion(name);
        const call = switch (_.host.parentOfExpr(callee)) {
            .Expr c => if (c != EXPR_NONE) c else return null,
            else => return null,
        };
        const site = _.host.call_expr_fn(_.host.ctx, call) ?? return null;
        if (site.callee != callee || site.is_chain || site.args.len != 1) return null;
        const arg = site.args[0];
        if (_.bootstrap == null) return null;
        const cand = if (_.bootstrap.?.isBrowserify()) (_.findCandidateOfBody(arg, body) ?? return null) else (_.findCandidateNamed(arg) ?? return null);
        return ExprCandidatePair{ call: call, candidate: cand };
    }

    fn findRequestedCandidate(name: ExprId): ExprCandidatePair? {
        const argument = _.host.outermostTypeAssertion(name);
        const call = switch (_.host.parentOfExpr(argument)) {
            .Expr c => if (c != EXPR_NONE) c else return null,
            else => return null,
        };
        const site = _.host.call_expr_fn(_.host.ctx, call) ?? return null;
        if (site.is_chain || site.args.len != 2 || site.args[0] != argument) return null;
        const mem = _.host.memberKey(site.callee) ?? return null;
        const sym = _.symbolOf(name) ?? return null;
        if (!std.mem.eql(u8, _.host.atomBytes(mem.name), "bind") || !_.keeps(.FunctionPrototypeBind) || !_.names(mem.object, sym)) { return null; }
        const candidate = _.findCandidateNamed(site.args[1]) ?? return null;
        const user = switch (_.host.parentOfExpr(call)) {
            .Expr u => if (u != EXPR_NONE) u else return null,
            else => return null,
        };
        const ucall = _.host.call_expr_fn(_.host.ctx, user) ?? return null;
        const umem = _.host.memberKey(ucall.callee) ?? return null;
        if (ucall.args.len == 1 && ucall.args[0] == call && std.mem.eql(u8, _.host.atomBytes(umem.name), "then")) {
            return ExprCandidatePair{ call: call, candidate: candidate };
        }
        return null;
    }

    fn readMemberMention(name: ExprId): MemberMention? {
        const object = _.host.outermostTypeAssertion(name);
        const member = switch (_.host.parentOfExpr(object)) {
            .Expr m => if (m != EXPR_NONE) m else return null,
            else => return null,
        };
        const mem = _.host.memberKey(member) ?? return null;
        if (mem.object != object) return null;

        if (_.host.is_assignment_target_fn(_.host.ctx, member)) {
            const user = switch (_.host.parentOfExpr(member)) {
                .Expr u => if (u != EXPR_NONE) u else return null,
                else => return null,
            };
            const assign = _.host.assign_expr_fn(_.host.ctx, user) ?? return null;
            if (!assign.is_plain || assign.target != member) return null;
            const use_kind = _.classifyStoredMember(assign.value) ?? return null;
            return MemberMention{ key: mem.name, use_of_member: use_kind };
        }

        const outer = _.host.outermostTypeAssertion(member);
        const user = switch (_.host.parentOfExpr(outer)) {
            .Expr u => u,
            else => return MemberMention{ key: mem.name, use_of_member: .Read },
        };
        if (user == EXPR_NONE) return MemberMention{ key: mem.name, use_of_member: .Read };
        if (ucall := _.host.call_expr_fn(_.host.ctx, user)) {
            if (ucall.callee == outer) return MemberMention{ key: mem.name, use_of_member: .Called };
        }
        if (_.host.is_delete_unary_fn(_.host.ctx, user)) return null;
        return MemberMention{ key: mem.name, use_of_member: .Read };
    }

    fn isReceiverOfRequest(name: ExprId): bool {
        const object = _.host.outermostTypeAssertion(name);
        const member = switch (_.host.parentOfExpr(object)) {
            .Expr m => if (m != EXPR_NONE) m else return false,
            else => return false,
        };
        const call = switch (_.host.parentOfExpr(member)) {
            .Expr c => if (c != EXPR_NONE) c else return false,
            else => return false,
        };
        const site = _.host.call_expr_fn(_.host.ctx, call) ?? return false;
        if (site.callee != member || site.args.len != 2) return false;
        const mem = _.host.memberKey(member) ?? return false;
        if (mem.object != object) return false;
        const req = _.findRequestedCandidate(_.host.skipTypeAssertions(site.args[0])) ?? return false;
        return req.call == call;
    }

    fn everyFunctionHas(name: Atom): bool {
        const bytes = _.host.atomBytes(name);
        if (std.mem.eql(u8, bytes, "name") || std.mem.eql(u8, bytes, "length") || std.mem.eql(u8, bytes, "prototype") || std.mem.eql(u8, bytes, "arguments") || std.mem.eql(u8, bytes, "caller")) { return true; }
        if (_.host.everyObjectHas(name)) return true;
        if (bn := builtins_table.findName(bytes)) { return builtins_table.ownMember(.FunctionPrototype, bn) != null; }
        return false;
    }

    fn readsOnlyStoredMembers(mentions: []const MemberMention): bool {
        for (m of mentions) {
            let is_stored = false;
            let is_called = false;
            for (other of mentions) {
                if (other.key != m.key) continue;
                if (other.use_of_member == .Stored || other.use_of_member == .StoredUnknown) is_stored = true;
                if (other.use_of_member == .Called) is_called = true;
            }
            const is_safe = m.use_of_member != .StoredUnknown || !is_called;
            if (!is_stored || !is_safe || _.everyFunctionHas(m.key)) return false;
        }
        return true;
    }

    fn findStatementOf(expression: ExprId): StmtId? {
        let expr = expression;
        while (true) {
            switch (_.host.parentOfExpr(expr)) {
                .Expr outer => {
                    if (outer == EXPR_NONE) return null;
                    let is_comma = false;
                    if (bin := _.host.binary_expr_fn(_.host.ctx, outer)) is_comma = bin.is_comma;
                    let is_assert = false;
                    if (op := _.host.typeAssertionOperand(outer)) is_assert = op == expr;
                    if (!is_comma && !is_assert) return null;
                    expr = outer;
                },
                .Stmt stmt => return stmt,
                else => return null,
            }
        }
    }

    fn isEvaluatedInScopeOfBootstrap(expression: ExprId): bool {
        if (_.bootstrap == null) return false;
        const enc = _.bootstrap.?.enclosing;
        const stmt = _.findStatementOf(expression) ?? return false;
        if (isStmtInBootstrapScope(_.host, enc, stmt)) return true;

        const func = switch (_.host.parentOfStmt(stmt)) {
            .FnBody f => f,
            else => return false,
        };
        const stmts = _.host.fn_block_stmts_fn(_.host.ctx, func) ?? return false;
        let first_stmt: StmtId? = null;
        for (s of stmts) {
            if (!_.host.is_directive_stmt_fn(_.host.ctx, s)) {
                first_stmt = s;
                break;
            }
        }
        if (first_stmt == null || first_stmt.? != stmt) return false;
        const written = switch (_.host.fn_owner_fn(_.host.ctx, func)) {
            .Expr e => e,
            else => return false,
        };
        const call = switch (_.host.parentOfExpr(_.host.outermostTypeAssertion(written))) {
            .Expr c => if (c != EXPR_NONE) c else return false,
            else => return false,
        };
        const call_rec = _.host.call_expr_fn(_.host.ctx, call) ?? return false;
        if (call_rec.is_chain) return false;
        if (!_.host.fn_called_only_where_written_fn(_.host.ctx, func)) return false;
        if (_.host.fn_is_async_or_gen_fn(_.host.ctx, func)) return false;
        const call_stmt = _.findStatementOf(call) ?? return false;
        return isStmtInBootstrapScope(_.host, enc, call_stmt);
    }

    fn findEarliestTime(call: ExprId): u32! {
        const enc = if (_.bootstrap != null) _.bootstrap.?.enclosing else null;
        let funcs = _.host.find_functions_around_fn(_.host.ctx, _.allocator, call)?;
        defer funcs.deinit();
        for (f of funcs.items) {
            let is_enc = false;
            if (e := enc) is_enc = e == f;
            if (!is_enc && _.host.fn_kind_fn(_.host.ctx, f) == .Decl) return 0;
        }
        return _.host.expr_pos_fn(_.host.ctx, call);
    }

    fn readStoredMember(name: ExprId): MemberEntry? {
        const object = _.host.outermostTypeAssertion(name);
        const member = switch (_.host.parentOfExpr(object)) {
            .Expr m => if (m != EXPR_NONE) m else return null,
            else => return null,
        };
        const mem = _.host.memberKey(member) ?? return null;
        if (!_.host.is_assignment_target_fn(_.host.ctx, member)) return null;

        let stored: StoredMember? = null;
        switch (_.host.parentOfExpr(member)) {
            .Expr user => {
                if (user != EXPR_NONE) {
                    if (assign := _.host.assign_expr_fn(_.host.ctx, user)) {
                        if (func := _.host.fn_of_expr_fn(_.host.ctx, _.host.skipTypeAssertions(assign.value))) {
                            if (_.isEvaluatedInScopeOfBootstrap(user)) {
                                stored = StoredMember{
                                    function: func,
                                    stored_at: _.host.expr_end_fn(_.host.ctx, user),
                                };
                            }
                        }
                    }
                }
            },
            else => {},
        }
        return MemberEntry{ name: mem.name, stored: stored };
    }

    fn namesOfRequire(allocator: std.mem.Allocator): (std.array_list.Managed(SymbolId))! {
        let req_names = std.array_list.Managed(SymbolId).init(allocator);
        errdefer req_names.deinit();
        if (_.bootstrap != null) {
            const bs = &_.bootstrap.?;
            let i = @as(usize, bs.first_candidate);
            while (i < _.candidates.items.len) : (i += 1) {
                if (rp := _.candidates.items[i].module.require_parameter) { req_names.append(rp)?; }
            }
            req_names.append(bs.require)?;
            const empty_ctx: void = undefined;
            std.mem.sort(SymbolId, req_names.items, empty_ctx, lessThanSymbolId);
        }
        return move req_names;
    }

    fn helpersOfBootstrap(allocator: std.mem.Allocator): (std.array_list.Managed(BootstrapHelperEntry))! {
        let found = std.array_list.Managed(BootstrapHelperEntry).init(allocator);
        errdefer found.deinit();
        if (_.bootstrap != null) {
            const bs = &_.bootstrap.?;

            let first_call: u32? = null;
            for (cand of _.candidates.items) {
                for (c of cand.calls.items) {
                    if (!bs.isInBody(_.host.expr_pos_fn(_.host.ctx, c))) {
                        const t = _.findEarliestTime(c)?;
                        if (first_call == null || t < first_call.?) first_call = t;
                    }
                }
                for (c of cand.requests.items) {
                    if (!bs.isInBody(_.host.expr_pos_fn(_.host.ctx, c))) {
                        const t = _.findEarliestTime(c)?;
                        if (first_call == null || t < first_call.?) first_call = t;
                    }
                }
            }

            for (entry of bs.members.items) {
                const st = entry.stored ?? continue;
                let count: usize = 0;
                for (other of bs.members.items) { if (other.name == entry.name) count += 1; }
                if (count > 1) continue;
                if (fc := first_call) { if (fc < st.stored_at) continue; }
                const known_fn = _.host.helper_function_fn(_.host.ctx, st.function) ?? continue;
                let is_own = true;
                for (rf of known_fn.references) {
                    switch (rf) {
                        .Holder sym => {
                            if (sym != bs.require) {
                                is_own = false;
                                break;
                            }
                        },
                        .Other => {
                            is_own = false;
                            break;
                        },
                    }
                }
                if (is_own && known_fn.relies_on_facts) {
                    found.append(BootstrapHelperEntry{ name: entry.name, info: known_fn })?;
                }
            }

            let reads_own_names = false;
            for (item of found.items) {
                if (std.mem.eql(u8, _.host.atomBytes(item.name), "o") && item.info.helper == .HasOwn) {
                    reads_own_names = true;
                    break;
                }
            }
            let w: usize = 0;
            for (item of found.items) {
                if (item.info.helper != .Export || reads_own_names) {
                    found.items[w] = item;
                    w += 1;
                }
            }
            found.items.len = w;
        }
        return move found;
    }

    fn classifyStoredMember(value: ExprId): MemberUse? {
        const inner = _.host.skipTypeAssertions(value);
        if (func := _.host.fn_of_expr_fn(_.host.ctx, inner)) {
            const ignores_rx = _.host.fn_kind_fn(_.host.ctx, func) == .Arrow || !_.host.fn_reads_own_this_fn(_.host.ctx, func);
            return if (ignores_rx) MemberUse.Stored else null;
        }
        if (_.host.object_props_fn(_.host.ctx, inner) != null || _.host.is_array_expr_fn(_.host.ctx, inner)) { return .Stored; }
        if (_.host.call_expr_fn(_.host.ctx, inner) != null) { return .StoredUnknown; }
        return if (_.host.constantOfExpr(inner) != null) MemberUse.Stored else null;
    }

    fn isInRequireFunction(name: ExprId): bool {
        if (_.bootstrap == null) return false;
        const decl = switch (_.host.fn_owner_fn(_.host.ctx, _.bootstrap.?.function)) {
            .Stmt s => s,
            else => return false,
        };
        const span = _.host.stmt_span_fn(_.host.ctx, decl);
        const pos = _.host.expr_pos_fn(_.host.ctx, name);
        return span.start <= pos && pos < span.end;
    }

    fn refuseBootstrap(*_) {
        if (_.bootstrap == null) return;
        let i = @as(usize, _.bootstrap.?.first_candidate);
        while (i < _.candidates.items.len) : (i += 1) { _.candidates.items[i].is_refused = true; }
    }

    fn readMentionOfRequire(*_, name: ExprId, end_of_head: u32, body: usize)! {
        if (req := _.findRequiredCandidate(name, body)) {
            if (t := _.host.find_site_time_fn(_.host.ctx, req.call, end_of_head)) {
                _.candidates.items[req.candidate].sites.append(t)?;
                _.candidates.items[req.candidate].calls.append(req.call)?;
                return;
            }
        }
        if (req := _.findRequestedCandidate(name)) {
            if (t := _.host.find_site_time_fn(_.host.ctx, req.call, end_of_head)) {
                _.candidates.items[req.candidate].sites.append(t)?;
                _.candidates.items[req.candidate].requests.append(req.call)?;
                return;
            }
        }
        if (_.bootstrap != null && _.bootstrap.?.isBrowserify()) {
            _.refuseBootstrap();
            return;
        }
        if (mention := _.readMemberMention(name)) {
            if (!_.isReceiverOfRequest(name)) {
                const stored = _.readStoredMember(name);
                if (_.bootstrap != null) {
                    _.bootstrap.?.member_mentions.append(mention)?;
                    if (st := stored) _.bootstrap.?.members.append(st)?;
                }
                return;
            }
        }
        if (!_.isInRequireFunction(name) && !_.isReceiverOfRequest(name)) { _.refuseBootstrap(); }
    }

    fn refuseBodiesNamingOuterScope(*_)! {
        if (_.bootstrap == null) return;
        const enc = _.bootstrap.?.enclosing ?? return;
        let scopes = std.array_list.Managed(CodeUnit).init(_.allocator);
        defer scopes.deinit();
        let next: FnId? = enc;
        while (f := next) {
            scopes.append(CodeUnit{ .Function = f })?;
            next = _.host.fn_enclosing_fn(_.host.ctx, f);
        }

        const expr_count = _.host.expr_count_fn(_.host.ctx);
        let eid: u32 = 0;
        while (eid < expr_count) : (eid += 1) {
            const pos = _.host.expr_pos_fn(_.host.ctx, eid);
            if (!_.host.isIdentExpr(eid) || !_.host.isEvaluatedIdent(eid)) continue;
            if (!_.bootstrap.?.isInBody(pos) && !_.host.is_in_known_eval_fn(_.host.ctx, pos)) continue;
            if (_.host.isDecisionConstant(eid)) continue;
            if (isBindingDeclaredInScopes(_.host, _.host.bindingOfExpr(eid), scopes.items)) {
                _.refuseBootstrap();
                return;
            }
        }

        for (imp_read of _.host.implicit_reads_fn(_.host.ctx)) {
            if (isBindingDeclaredInScopes(_.host, imp_read, scopes.items)) {
                _.refuseBootstrap();
                return;
            }
        }
    }

    fn settleBootstrap(*_) {
        if (_.bootstrap == null) return;
        if (!_.readsOnlyStoredMembers(_.bootstrap.?.member_mentions.items)) { _.refuseBootstrap(); }
        if (_.bootstrap == null) return;
        let i = @as(usize, _.bootstrap.?.first_candidate);
        let any_refused = false;
        while (i < _.candidates.items.len) : (i += 1) {
            if (_.candidates.items[i].is_refused) {
                any_refused = true;
                break;
            }
        }
        if (any_refused) {
            _.refuseBootstrap();
            _.bootstrap.?.~init();
            _.bootstrap = null;
        }
    }
}

fn optConstEql(a: FoldConstant?, b: FoldConstant?): bool {
    if (va := a) {
        if (vb := b) return va.eql(vb);
        return false;
    }
    return b == null;
}

fn isStmtInBootstrapScope(host: BootstrapHostView, enclosing: FnId?, stmt: StmtId): bool {
    return switch (host.parentOfStmt(stmt)) {
        .File => enclosing == null,
        .FnBody f => enclosing != null && enclosing.? == f,
        else => false,
    };
}

fn isBindingDeclaredInScopes(host: BootstrapHostView, target: BindingTarget, scopes: []const CodeUnit): bool {
    const sym = switch (target) {
        .Symbol s => s,
        else => return false,
    };
    const cu = host.symbol_code_unit_fn(host.ctx, sym);
    for (s of scopes) { if (s.eql(cu)) return true; }
    return false;
}
