// Source: bun-v1.5.0 src/aot/modules/wrapped.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import load_proj from "../load/project.cp";
import bootstrap_mod from "./wrapped/bootstrap.cp";
import browserify_mod from "./wrapped/browserify.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const ECMAMode = ir_gen.ECMAMode;
pub const FileId = load_proj.FileId;

pub const Atom = browserify_mod.Atom;
pub const ExprId = browserify_mod.ExprId;
pub const StmtId = browserify_mod.StmtId;
pub const FnId = browserify_mod.FnId;
pub const SymbolId = browserify_mod.SymbolId;
pub const PropId = browserify_mod.PropId;
pub const CallId = browserify_mod.CallSiteId;
pub const VarDeclId = browserify_mod.VarDeclId;
pub const ParamId = browserify_mod.ParamId;
pub const PatId = u32;
pub const ClassId = u32;
pub const MemberId = u32;
pub const CaseId = u32;
pub const ScopeId = u32;

pub const EXPR_NONE = browserify_mod.EXPR_NONE;
pub const SYMBOL_NONE = browserify_mod.SYMBOL_NONE;
pub const STMT_NONE = bootstrap_mod.STMT_NONE;
pub const FN_NONE = bootstrap_mod.FN_NONE;
pub const ATOM_NONE: u32 = 0;
pub const KNOWN_EXPORTS = browserify_mod.KNOWN_EXPORTS;
pub const KNOWN_CALL: u32 = 2;

pub const InnerModuleKind = browserify_mod.InnerModuleKind;
pub const ThisOfBody = browserify_mod.ThisOfBody;
pub const SiteTime = browserify_mod.SiteTime;
pub const ModuleObject = bootstrap_mod.ModuleObject;
pub const FoldConstant = bootstrap_mod.FoldConstant;

// ---------------------------------------------------------------------------
// Core wrapped module data structures (1:1 with wrapped.rs)
// ---------------------------------------------------------------------------

pub struct InnerModule {
    callback: FnId,
    kind: InnerModuleKind,
    holder: SymbolId,
    statement: StmtId,
    caches_evaluation_error: bool,
    exports_parameter: SymbolId?,
    module_parameter: SymbolId?,
    require_parameter: SymbolId?,
    reads_this: bool,
    exports_variable: SymbolId?,
    module_variable: SymbolId?,
    id: FoldConstant?,

    fn exposesFirstExports(): bool {
        return _.reads_this || _.exports_variable != null || _.module_variable != null;
    }
}

pub enum Role: u8 { Holder = 0, ExportsParameter = 1, OtherExports = 2, ModuleParameter = 3, Require = 4, BootstrapState = 5 }

pub struct RuntimeOfBundle {
    literal: ExprId,
    require: SymbolId,
    call: ExprId,
    module_object: ModuleObject?,
}

pub struct ExportKey {
    body: FnId,
    name: Atom?,

    fn pack(): u64 {
        const hi: u64 = _.body as u64;
        const lo: u64 = if (n := _.name) (n as u64) + 1 else 0;
        return (hi << 32) | (lo & 0xFFFF_FFFF);
    }
}

pub struct OnceCallback { callback: FnId, holder: SymbolId? }
pub struct BodyParamValue { role: Role, body: FnId }
pub struct ExportStores { last: ExprId, position: u32, is_last_in_body: bool, is_only: bool }

pub enum WrapperKind: u8 { CommonJs = 0, Esm = 1 }
pub enum AfterThrow: u8 { ThrowsAgain = 0, RunsBodyAgain = 1, ReturnsUndefined = 2 }
pub enum WrapperArgument: u8 { None = 0, Exports = 1, Module = 2, Other = 3 }
pub enum HelperKind: u8 { Other = 0, CommonJs = 1, Esm = 2, Export = 3, Require = 4 }

pub struct WrapperDescriptor {
    kind: WrapperKind,
    exports: Atom?,
    takes_literal: bool,
    after_throw: AfterThrow,
    arguments: [3]WrapperArgument,
}

pub struct KnownFunction {
    helper: HelperKind,
    wrapper: WrapperDescriptor?,
    tag: u32,
}

pub struct WrapperShape {
    kind: InnerModuleKind,
    takes_literal: bool,
    after_throw: AfterThrow,
    arguments: [3]WrapperArgument,
}

pub fn classify(known: KnownFunction): WrapperShape? {
    const _opt_wrapper = known.wrapper;
    if (_opt_wrapper == null) return null;
    const wrapper = _opt_wrapper.?;
    if (exp := wrapper.exports) {
        if (exp != KNOWN_EXPORTS) return null;
    }
    return WrapperShape{
        kind: switch (wrapper.kind) { .CommonJs => .CommonJs, .Esm => .Esm },
        takes_literal: wrapper.takes_literal,
        after_throw: wrapper.after_throw,
        arguments: wrapper.arguments,
    };
}

pub struct FnIndexEntry { callback: FnId, index: u32 }
pub struct ExprIndexEntry { expr: ExprId, index: u32 }
pub struct AtomHelperEntry { name: Atom, helper: KnownFunction }
pub struct SymbolFnEntry { symbol: SymbolId, callback: FnId }
pub struct SymbolRoleIndex { symbol: SymbolId, role: Role, index: u32 }

pub struct FileModules {
    modules: std.array_list.Managed(InnerModule),
    statements: std.array_list.Managed(StmtId),
    by_callback: std.array_list.Managed(FnIndexEntry),
    calls: std.array_list.Managed(ExprIndexEntry),
    requests: std.array_list.Managed(ExprIndexEntry),
    names_super: bool,
    bootstrap: RuntimeOfBundle?,
    helpers: std.array_list.Managed(AtomHelperEntry),
    names_of_require: std.array_list.Managed(SymbolId),
    once_callbacks: std.array_list.Managed(FnId),
    stored_exports: std.AutoHashMap(u64, ExprId),
    nested_bodies: std.array_list.Managed(SymbolFnEntry),

    static fn init(alloc: std.mem.Allocator): FileModules {
        return FileModules{
            modules: std.array_list.Managed(InnerModule).init(alloc),
            statements: std.array_list.Managed(StmtId).init(alloc),
            by_callback: std.array_list.Managed(FnIndexEntry).init(alloc),
            calls: std.array_list.Managed(ExprIndexEntry).init(alloc),
            requests: std.array_list.Managed(ExprIndexEntry).init(alloc),
            names_super: false,
            bootstrap: null,
            helpers: std.array_list.Managed(AtomHelperEntry).init(alloc),
            names_of_require: std.array_list.Managed(SymbolId).init(alloc),
            once_callbacks: std.array_list.Managed(FnId).init(alloc),
            stored_exports: std.AutoHashMap(u64, ExprId).init(alloc),
            nested_bodies: std.array_list.Managed(SymbolFnEntry).init(alloc),
        };
    }

    ~init() {
        _.modules.deinit();
        _.statements.deinit();
        _.by_callback.deinit();
        _.calls.deinit();
        _.requests.deinit();
        _.helpers.deinit();
        _.names_of_require.deinit();
        _.once_callbacks.deinit();
        _.stored_exports.deinit();
        _.nested_bodies.deinit();
    }
}

pub struct Candidate {
    module: InnerModule,
    defined_at: u32,
    sites: std.array_list.Managed(SiteTime),
    calls: std.array_list.Managed(ExprId),
    requests: std.array_list.Managed(ExprId),
    is_refused: bool,
    exposes_module_object: bool,
    runs_again_after_throw: bool,
    other_exports: SymbolId?,

    static fn init(
        alloc: std.mem.Allocator,
        module: InnerModule,
        defined_at: u32,
        runs_again: bool,
        other_exports: SymbolId?,
    ): Candidate {
        return Candidate{
            module: module,
            defined_at: defined_at,
            sites: std.array_list.Managed(SiteTime).init(alloc),
            calls: std.array_list.Managed(ExprId).init(alloc),
            requests: std.array_list.Managed(ExprId).init(alloc),
            is_refused: false,
            exposes_module_object: false,
            runs_again_after_throw: runs_again,
            other_exports: other_exports,
        };
    }

    ~init() {
        _.sites.deinit();
        _.calls.deinit();
        _.requests.deinit();
    }

    fn acceptedModule(): InnerModule {
        let m = _.module;
        if (_.exposes_module_object) {
            m.module_variable = m.module_parameter;
            m.module_parameter = null;
            const param = m.exports_parameter;
            m.exports_parameter = null;
            if (m.exports_variable == null) {
                m.exports_variable = param;
            }
        }
        return m;
    }
}

// ---------------------------------------------------------------------------
// CallingCode, PlaceOfCall, dropUnless fixed-point propagation
// ---------------------------------------------------------------------------

pub union(enum) CallingCode {
    TopLevel: void,
    BodyOf: usize,

    fn isAmong(bodies: []const bool): bool {
        return switch (_) {
            .TopLevel => true,
            .BodyOf b => if (b < bodies.len) bodies[b] else false,
        };
    }
}

pub struct PlaceOfCall {
    code: CallingCode,
    is_in_try: bool,
    is_in_loop: bool,
}

pub struct DropHoldsFn {
    ctx: *!?,
    call: *const fn(*!?, []const PlaceOfCall?, usize, []const bool): bool,
}

pub fn dropUnless(
    alloc: std.mem.Allocator,
    calls: []const std.array_list.Managed(PlaceOfCall?),
    is_true: []bool,
    holds: DropHoldsFn,
): void! {
    let called_in = std.array_list.Managed(std.array_list.Managed(usize)).init(alloc);
    defer {
        for (*list of called_in.items) list.deinit();
        called_in.deinit();
    }
    called_in.ensureTotalCapacity(calls.len)?;
    let i: usize = 0;
    while (i < calls.len) : (i += 1) {
        called_in.appendAssumeCapacity(std.array_list.Managed(usize).init(alloc));
    }

    i = 0;
    while (i < calls.len) : (i += 1) {
        for (opt_call of calls[i].items) {
            if (place := opt_call) {
                switch (place.code) {
                    .BodyOf body => {
                        if (body < called_in.items.len) {
                            called_in.items[body].append(i)?;
                        }
                    },
                    .TopLevel => {},
                }
            }
        }
    }

    let is_settled = std.array_list.Managed(bool).init(alloc);
    defer is_settled.deinit();
    is_settled.appendNTimes(false, calls.len)?;

    let pending = std.array_list.Managed(usize).init(alloc);
    defer pending.deinit();
    pending.ensureTotalCapacity(calls.len)?;
    i = 0;
    while (i < calls.len) : (i += 1) {
        pending.appendAssumeCapacity(i);
    }

    while (pending.items.len > 0) {
        const index = pending.pop().?;
        if (is_true[index] && holds.call(holds.ctx, calls[index].items, index, is_true)) {
            continue;
        }
        is_true[index] = false;
        if (!is_settled.items[index]) {
            is_settled.items[index] = true;
            for (dep of called_in.items[index].items) {
                pending.append(dep)?;
            }
        }
    }
}

// ---------------------------------------------------------------------------
// Decoupled HIR / Bound / Bootstrap host view
// ---------------------------------------------------------------------------

pub enum FnKind: u8 { Decl = 0, Expr = 1, Arrow = 2, Method = 3, Other = 4 }
pub enum PropKind: u8 { Init = 0, Method = 1, Getter = 2, Setter = 3, Other = 4 }
pub enum ChainKind: u8 { No = 0, Optional = 1 }
pub enum UnOpKind: u8 { Typeof = 0, Delete = 1, Other = 2 }
pub enum BinOpKind: u8 { Comma = 0, Other = 1 }

pub union(enum) PatParent {
    Prop: PatId,
    Elem: PatId,
    Var: VarDeclId,
    Param: ParamId,
    None: void,
}

pub union(enum) Parent {
    Expr: ExprId,
    Prop: PropId,
    PropKey: PropId,
    MethodKey: PropId,
    VarInit: VarDeclId,
    PatPropDefault: PropId,
    PatKey: PropId,
    PatElemDefault: u32,
    Case: CaseId,
    ClassExtends: ClassId,
    ClassDecorator: ClassId,
    MemberKey: MemberId,
    MemberInit: MemberId,
    MemberDecorator: MemberId,
    Stmt: StmtId,
    File: void,
    FnBody: FnId,
    ParamDefault: ParamId,
    None: void,
    EnumInit: u32,
    ParamDecorator: ParamId,
    Module: u32,
}

pub union(enum) CodeUnit {
    File: void,
    Function: FnId,
    FieldInitializer: MemberId,
}

pub struct CallInfo { callee: ExprId, chain: ChainKind, args: []const ExprId }
pub struct AssignInfo { is_plain: bool, target: ExprId, value: ExprId }
pub struct MemberKeyInfo { object: ExprId, name: Atom, is_plain_dot_or_index: bool }

pub union(enum) ExprSummary {
    Ident: Atom,
    Fn: FnId,
    Call: CallId,
    TaggedTemplate: CallId,
    Object: []const PropId,
    String: Atom,
    Assign: AssignInfo,
    Unary: UnOpKind,
    Binary: BinOpKind,
    NewTarget: void,
    Super: void,
    Other: void,
}

pub union(enum) StmtSummary {
    Var: []const VarDeclId,
    ExportNamed: u32,
    Return: ExprId?,
    Try: void,
    Loop: void,
    Other: void,
}

pub union(enum) FnBodySummary {
    Expr: ExprId,
    Block: []const StmtId,
}

pub struct FnRecord {
    kind: FnKind,
    name: Atom,
    is_async_or_generator: bool,
    has_this_param: bool,
    body: FnBodySummary,
    params: []const ParamId,
    start: u32,
}

pub struct ParamRecord {
    pat: PatId,
    is_ident: bool,
    has_default: bool,
    is_rest: bool,
}

pub struct PropRecord {
    kind: PropKind,
    key_name: Atom?,
    is_proto_setter: bool,
    value: ExprId,
}

pub struct VarDeclRecord {
    pat: PatId,
    is_ident: bool,
    is_export: bool,
    init_expr: ExprId?,
}

pub struct BootstrapState {
    literal: ExprId,
    require: SymbolId,
    modules: SymbolId,
    cache: SymbolId,
    call: ExprId,
    function: FnId,
    module_object: ModuleObject?,
    is_browserify_flag: bool,

    fn isBrowserify(): bool { return _.is_browserify_flag; }
}

pub struct StoredCallExport {
    body: FnId,
    name: Atom,
    value: ExprId?,
}

pub struct WrappedHostView {
    ctx: *!?,
    compiled_files: []const FileId,
    total_module_count: usize,
    replaced_builtins: []const u32,

    file_has_compiled_and_source_fn: *const fn(*!?, FileId): bool,
    file_may_be_reevaluated_fn: *const fn(*!?, FileId): bool,
    file_is_strict_fn: *const fn(*!?, FileId): bool,
    file_uses_arguments_fn: *const fn(*!?, FileId): bool,
    file_body_stmts_fn: *const fn(*!?, FileId): []const StmtId,
    file_exprs_len_fn: *const fn(*!?, FileId): u32,
    file_fns_len_fn: *const fn(*!?, FileId): usize,

    hir_expr_summary_fn: *const fn(*!?, FileId, ExprId): ExprSummary,
    hir_expr_pos_fn: *const fn(*!?, FileId, ExprId): u32,
    hir_expr_end_fn: *const fn(*!?, FileId, ExprId): u32,
    hir_skip_type_assertions_fn: *const fn(*!?, FileId, ExprId): ExprId,
    hir_outermost_type_assertion_fn: *const fn(*!?, FileId, ExprId): ExprId,
    hir_call_info_fn: *const fn(*!?, FileId, CallId): CallInfo,
    hir_member_key_fn: *const fn(*!?, FileId, ExprId): MemberKeyInfo?,
    hir_prop_record_fn: *const fn(*!?, FileId, PropId): PropRecord,
    hir_runtime_prop_key_fn: *const fn(*!?, FileId, PropId): Atom?,
    hir_stmt_summary_fn: *const fn(*!?, FileId, StmtId): StmtSummary,
    hir_var_decl_fn: *const fn(*!?, FileId, VarDeclId): VarDeclRecord,
    hir_fn_record_fn: *const fn(*!?, FileId, FnId): FnRecord,
    hir_param_record_fn: *const fn(*!?, FileId, ParamId): ParamRecord,
    hir_pat_prop_value_fn: *const fn(*!?, FileId, PropId): PatId,
    hir_pat_elem_pat_fn: *const fn(*!?, FileId, u32): PatId,

    bound_parent_of_expr_fn: *const fn(*!?, FileId, ExprId): Parent,
    bound_parent_of_stmt_fn: *const fn(*!?, FileId, StmtId): Parent,
    bound_pat_parent_fn: *const fn(*!?, FileId, PatId): PatParent,
    bound_prop_owner_fn: *const fn(*!?, FileId, PropId): ExprId,
    bound_var_stmt_fn: *const fn(*!?, FileId, VarDeclId): StmtId,
    bound_case_stmt_fn: *const fn(*!?, FileId, CaseId): StmtId,
    bound_class_owner_fn: *const fn(*!?, FileId, ClassId): Parent,
    bound_member_class_fn: *const fn(*!?, FileId, MemberId): ClassId?,
    bound_scope_of_stmt_fn: *const fn(*!?, FileId, StmtId): ScopeId?,
    bound_code_unit_fn: *const fn(*!?, FileId, ScopeId): CodeUnit,
    bound_param_fn_fn: *const fn(*!?, FileId, ParamId): FnId,
    bound_fn_enclosing_fn: *const fn(*!?, FileId, FnId): FnId?,
    bound_fn_owner_expr_fn: *const fn(*!?, FileId, FnId): ExprId?,
    bound_fn_contains_this_fn: *const fn(*!?, FileId, FnId): bool,
    bound_fn_evaluates_own_this_fn: *const fn(*!?, FileId, FnId): bool,
    bound_fn_sees_its_call_fn: *const fn(*!?, FileId, FnId): bool,
    bound_fn_returns_fn: *const fn(*!?, FileId, FnId): []const StmtId,
    bound_fn_finds_itself_fn: *const fn(*!?, FileId, FnId): bool,
    bound_declared_param_symbol_fn: *const fn(*!?, FileId, PatId): SymbolId?,
    bound_declared_var_symbol_fn: *const fn(*!?, FileId, PatId): SymbolId?,
    bound_is_stable_binding_fn: *const fn(*!?, FileId, SymbolId): bool,
    bound_is_visible_to_eval_fn: *const fn(*!?, FileId, SymbolId): bool,
    bound_is_evaluated_ident_fn: *const fn(*!?, FileId, ExprId): bool,
    bound_binding_symbol_fn: *const fn(*!?, FileId, ExprId): SymbolId?,
    bound_binding_init_expr_fn: *const fn(*!?, FileId, SymbolId): ExprId?,
    bound_has_dynamic_lookup_fn: *const fn(*!?, FileId, ExprId): bool,
    bound_exported_local_symbols_fn: *const fn(*!?, FileId, u32): []const SymbolId,
    bound_bindings_read_without_expr_fn: *const fn(*!?, FileId): []const SymbolId,
    bound_collect_exports_by_calls_fn: *const fn(*!?, std.mem.Allocator, FileId, *const std.AutoHashMap(SymbolId, BodyParamValue)): std.array_list.Managed(StoredCallExport)!std.mem.Allocator.Error,

    decisions_is_dead_stmt_fn: *const fn(*!?, FileId, StmtId): bool,
    decisions_is_dead_expr_fn: *const fn(*!?, FileId, ExprId): bool,

    helpers_may_call_fn: *const fn(*!?, FileId): bool,
    helpers_has_wrapper_fn: *const fn(*!?, FileId): bool,
    helpers_known_callee_any_fn: *const fn(*!?, FileId, ExprId): KnownFunction?,
    helpers_only_callee_fn: *const fn(*!?, FileId, ExprId): KnownFunction?,
    helpers_function_fn: *const fn(*!?, FileId, FnId): KnownFunction?,
    helpers_functions_may_run_early_fn: *const fn(*!?, FileId): bool,
    helpers_is_host_plain_call_fn: *const fn(*!?, FileId, CallId): bool,
    helpers_find_end_of_head_fn: *const fn(*!?, FileId, *const Finder): u32,

    // Hooks into bootstrap.rs / browserify.rs sub-passes
    on_find_bootstrap_fn: (*const fn(*!?, *Finder))?,
    on_find_bundle_fn: (*const fn(*!?, *Finder))?,
    on_refuse_bootstrap_fn: (*const fn(*!?, *Finder))?,
    on_read_mention_of_require_fn: (*const fn(*!?, *Finder, ExprId, u32, usize))?,
    on_is_in_require_fn: (*const fn(*!?, *const Finder, ExprId): bool)?,
    on_can_expose_module_object_fn: (*const fn(*!?, *const Finder, usize): bool)?,
    on_refuse_outer_scope_fn: (*const fn(*!?, *Finder))?,
    on_find_ids_of_modules_fn: (*const fn(*!?, *Finder))?,
    on_settle_bootstrap_fn: (*const fn(*!?, *Finder))?,
    on_names_of_require_fn: (*const fn(*!?, *const Finder, std.mem.Allocator): std.array_list.Managed(SymbolId)!std.mem.Allocator.Error)?,
    on_helpers_of_bootstrap_fn: (*const fn(*!?, *const Finder, std.mem.Allocator): std.array_list.Managed(AtomHelperEntry)!std.mem.Allocator.Error)?,
    on_find_mentions_of_require_fn: (*const fn(*!?, *const Finder, u32, std.mem.Allocator): std.array_list.Managed(ExprId)?!std.mem.Allocator.Error)?,
}

// ---------------------------------------------------------------------------
// AST / Parent traversal helpers (1:1 with wrapped.rs)
// ---------------------------------------------------------------------------

pub fn parentOfPattern(host: *const WrappedHostView, file: FileId, start_pattern: PatId): Parent {
    let pattern = start_pattern;
    while (true) {
        switch (host.bound_pat_parent_fn(host.ctx, file, pattern)) {
            .Prop outer => { pattern = outer; },
            .Elem outer => { pattern = outer; },
            .Var decl => return Parent{ .VarInit = decl },
            .Param param => return Parent{ .ParamDefault = param },
            .None => return Parent{ .None = undefined },
        }
    }
}

pub fn findFunctionsAround(
    alloc: std.mem.Allocator,
    host: *const WrappedHostView,
    file: FileId,
    expression: ExprId,
): std.array_list.Managed(FnId)?! {
    let parent = host.bound_parent_of_expr_fn(host.ctx, file, expression);
    let innermost: FnId? = null;

    while (true) {
        switch (parent) {
            .Expr outer => {
                parent = host.bound_parent_of_expr_fn(host.ctx, file, outer);
            },
            .Prop prop => {
                parent = Parent{ .Expr = host.bound_prop_owner_fn(host.ctx, file, prop) };
            },
            .PropKey prop => {
                parent = Parent{ .Expr = host.bound_prop_owner_fn(host.ctx, file, prop) };
            },
            .MethodKey prop => {
                parent = Parent{ .Expr = host.bound_prop_owner_fn(host.ctx, file, prop) };
            },
            .VarInit decl => {
                parent = Parent{ .Stmt = host.bound_var_stmt_fn(host.ctx, file, decl) };
            },
            .PatPropDefault prop => {
                parent = parentOfPattern(host, file, host.hir_pat_prop_value_fn(host.ctx, file, prop));
            },
            .PatKey prop => {
                parent = parentOfPattern(host, file, host.hir_pat_prop_value_fn(host.ctx, file, prop));
            },
            .PatElemDefault elem => {
                parent = parentOfPattern(host, file, host.hir_pat_elem_pat_fn(host.ctx, file, elem));
            },
            .Case c => {
                parent = Parent{ .Stmt = host.bound_case_stmt_fn(host.ctx, file, c) };
            },
            .ClassExtends cls => {
                parent = host.bound_class_owner_fn(host.ctx, file, cls);
            },
            .ClassDecorator cls => {
                parent = host.bound_class_owner_fn(host.ctx, file, cls);
            },
            .MemberKey mem => {
                const _opt_cls = host.bound_member_class_fn(host.ctx, file, mem);
                if (_opt_cls == null) return null;
                const cls = _opt_cls.?;
                parent = host.bound_class_owner_fn(host.ctx, file, cls);
            },
            .MemberInit mem => {
                const _opt_cls = host.bound_member_class_fn(host.ctx, file, mem);
                if (_opt_cls == null) return null;
                const cls = _opt_cls.?;
                parent = host.bound_class_owner_fn(host.ctx, file, cls);
            },
            .MemberDecorator mem => {
                const _opt_cls = host.bound_member_class_fn(host.ctx, file, mem);
                if (_opt_cls == null) return null;
                const cls = _opt_cls.?;
                parent = host.bound_class_owner_fn(host.ctx, file, cls);
            },
            .Stmt stmt => {
                if (stmt == STMT_NONE) return null;
                const _opt_scope = host.bound_scope_of_stmt_fn(host.ctx, file, stmt);
                if (_opt_scope == null) return null;
                const scope = _opt_scope.?;
                switch (host.bound_code_unit_fn(host.ctx, file, scope)) {
                    .File => {
                        innermost = null;
                        break;
                    },
                    .Function func => {
                        innermost = func;
                        break;
                    },
                    .FieldInitializer mem => {
                        const _opt_cls = host.bound_member_class_fn(host.ctx, file, mem);
                        if (_opt_cls == null) return null;
                        const cls = _opt_cls.?;
                        parent = host.bound_class_owner_fn(host.ctx, file, cls);
                    },
                }
            },
            .File => {
                innermost = null;
                break;
            },
            .FnBody func => {
                innermost = func;
                break;
            },
            .ParamDefault param => {
                innermost = host.bound_param_fn_fn(host.ctx, file, param);
                break;
            },
            .None, .EnumInit, .ParamDecorator, .Module => return null,
        }
    }

    let functions = std.array_list.Managed(FnId).init(alloc);
    errdefer functions.deinit();
    let next = innermost;
    while (func := next) {
        functions.append(func)?;
        next = host.bound_fn_enclosing_fn(host.ctx, file, func);
    }
    return functions;
}

pub fn isOperandOfTypeof(host: *const WrappedHostView, file: FileId, expression: ExprId): bool {
    const operand = host.hir_outermost_type_assertion_fn(host.ctx, file, expression);
    return switch (host.bound_parent_of_expr_fn(host.ctx, file, operand)) {
        .Expr user => if (user == EXPR_NONE) false else switch (host.hir_expr_summary_fn(host.ctx, file, user)) {
            .Unary op => op == .Typeof,
            else => false,
        },
        else => false,
    };
}

fn findPlainCallOf(host: *const WrappedHostView, file: FileId, name: ExprId): ExprId? {
    const callee = host.hir_outermost_type_assertion_fn(host.ctx, file, name);
    const call = switch (host.bound_parent_of_expr_fn(host.ctx, file, callee)) {
        .Expr c => c,
        else => return null,
    };
    if (call == EXPR_NONE) return null;
    const site_id = switch (host.hir_expr_summary_fn(host.ctx, file, call)) {
        .Call s => s,
        else => return null,
    };
    const site = host.hir_call_info_fn(host.ctx, file, site_id);
    if (site.callee == callee && site.chain == .No && site.args.len == 0) {
        return call;
    }
    return null;
}

// ---------------------------------------------------------------------------
// Binary search & sorting helpers
// ---------------------------------------------------------------------------

fn findFnIndex(entries: []const FnIndexEntry, key: FnId): u32? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = entries[mid].callback;
        if (cur == key) return entries[mid].index;
        if (cur < key) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn findExprIndex(entries: []const ExprIndexEntry, key: ExprId): u32? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = entries[mid].expr;
        if (cur == key) return entries[mid].index;
        if (cur < key) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn findSymbolRole(entries: []const SymbolRoleIndex, key: SymbolId): SymbolRoleIndex? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = entries[mid].symbol;
        if (cur == key) return entries[mid];
        if (cur < key) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn findNestedBody(entries: []const SymbolFnEntry, key: SymbolId): FnId? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = entries[mid].symbol;
        if (cur == key) return entries[mid].callback;
        if (cur < key) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn binarySearchU32(haystack: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = haystack.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cur = haystack[mid];
        if (cur == needle) return true;
        if (cur < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn lessThanFnIndex(_: void, a: FnIndexEntry, b: FnIndexEntry): bool { return a.callback < b.callback; }
fn lessThanExprIndex(_: void, a: ExprIndexEntry, b: ExprIndexEntry): bool { return a.expr < b.expr; }
fn lessThanSymbolRole(_: void, a: SymbolRoleIndex, b: SymbolRoleIndex): bool { return a.symbol < b.symbol; }
fn lessThanOnceCallback(_: void, a: OnceCallback, b: OnceCallback): bool { return a.callback < b.callback; }
fn lessThanU32(_: void, a: u32, b: u32): bool { return a < b; }
fn lessThanSymbolFn(_: void, a: SymbolFnEntry, b: SymbolFnEntry): bool {
    if (a.symbol != b.symbol) return a.symbol < b.symbol;
    return a.callback < b.callback;
}

// ---------------------------------------------------------------------------
// Min-heap for findFirstCalls (Dijkstra earliest-call-time propagation)
// ---------------------------------------------------------------------------

struct TimeIndexPair {
    time: u32,
    index: u32,

    fn isLessThan(other: TimeIndexPair): bool {
        if (_.time != other.time) return _.time < other.time;
        return _.index < other.index;
    }
}

struct MinTimeHeap {
    items: std.array_list.Managed(TimeIndexPair),

    static fn init(alloc: std.mem.Allocator): MinTimeHeap {
        return MinTimeHeap{ items: std.array_list.Managed(TimeIndexPair).init(alloc) };
    }

    ~init() {
        _.items.deinit();
    }

    fn push(*_, val: TimeIndexPair): void! {
        _.items.append(val)?;
        let idx = _.items.items.len - 1;
        while (idx > 0) {
            const parent = (idx - 1) / 2;
            if (_.items.items[idx].isLessThan(_.items.items[parent])) {
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[parent];
                _.items.items[parent] = tmp;
                idx = parent;
            } else {
                break;
            }
        }
    }

    fn pop(*_): TimeIndexPair? {
        if (_.items.items.len == 0) return null;
        const top = _.items.items[0];
        const last = _.items.pop().?;
        if (_.items.items.len > 0) {
            _.items.items[0] = last;
            let idx: usize = 0;
            const len = _.items.items.len;
            while (true) {
                const left = idx * 2 + 1;
                const right = left + 1;
                let smallest = idx;
                if (left < len && _.items.items[left].isLessThan(_.items.items[smallest])) {
                    smallest = left;
                }
                if (right < len && _.items.items[right].isLessThan(_.items.items[smallest])) {
                    smallest = right;
                }
                if (smallest == idx) break;
                const tmp = _.items.items[idx];
                _.items.items[idx] = _.items.items[smallest];
                _.items.items[smallest] = tmp;
                idx = smallest;
            }
        }
        return top;
    }
}

// ---------------------------------------------------------------------------
// Finder (1:1 with wrapped.rs)
// ---------------------------------------------------------------------------

struct UncaughtCtx {
    unused: u8,
}

fn holdsUncaught(_: *!?, calls: []const PlaceOfCall?, _: usize, is_uncaught: []const bool): bool {
    for (opt_call of calls) {
        const _opt_call = opt_call;
        if (_opt_call == null) return false;
        const call = _opt_call.?;
        if (call.is_in_try || !call.code.isAmong(is_uncaught)) return false;
    }
    return true;
}

struct RunsOnceCtx {
    runs_again: []const bool,
    is_uncaught: []const bool,
}

fn holdsRunsOnce(raw_ctx: *!?, calls: []const PlaceOfCall?, index: usize, runs_once: []const bool): bool {
    const ctx: *const RunsOnceCtx = unsafe { @ptrCast(@alignCast(raw_ctx.?)) };
    if (!ctx.runs_again[index] || ctx.is_uncaught[index]) return true;
    if (calls.len == 1) {
        if (call := calls[0]) {
            return !call.is_in_loop && call.code.isAmong(runs_once);
        }
    }
    return false;
}

pub struct Finder {
    alloc: std.mem.Allocator,
    host: *const WrappedHostView,
    file: FileId,
    exported_symbols: std.AutoHashMap(SymbolId, void),
    candidates: std.array_list.Managed(Candidate),
    by_callback: std.array_list.Managed(FnIndexEntry),
    by_symbol: std.array_list.Managed(SymbolRoleIndex),
    names_super: bool,
    bootstrap: BootstrapState?,

    static fn init(alloc: std.mem.Allocator, host: *const WrappedHostView, file: FileId): Finder? {
        if (!host.file_has_compiled_and_source_fn(host.ctx, file)) return null;
        return Finder{
            alloc: alloc,
            host: host,
            file: file,
            exported_symbols: std.AutoHashMap(SymbolId, void).init(alloc),
            candidates: std.array_list.Managed(Candidate).init(alloc),
            by_callback: std.array_list.Managed(FnIndexEntry).init(alloc),
            by_symbol: std.array_list.Managed(SymbolRoleIndex).init(alloc),
            names_super: false,
            bootstrap: null,
        };
    }

    ~init() {
        _.exported_symbols.deinit();
        for (*c of _.candidates.items) c.~init();
        _.candidates.deinit();
        _.by_callback.deinit();
        _.by_symbol.deinit();
    }

    fn findPlainParameter(function: FnId, index: usize): SymbolId? {
        const rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, function);
        if (index >= rec.params.len) return null;
        const param = _.host.hir_param_record_fn(_.host.ctx, _.file, rec.params[index]);
        if (!param.is_ident || param.has_default || param.is_rest) return null;
        const _opt_symbol = _.host.bound_declared_param_symbol_fn(_.host.ctx, _.file, param.pat);
        if (_opt_symbol == null) return null;
        const symbol = _opt_symbol.?;
        if (!_.host.bound_is_stable_binding_fn(_.host.ctx, _.file, symbol)) return null;
        return symbol;
    }

    fn findReassignedParameter(function: FnId, index: usize): SymbolId? {
        const rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, function);
        if (index >= rec.params.len) return null;
        const param = _.host.hir_param_record_fn(_.host.ctx, _.file, rec.params[index]);
        if (!param.is_ident || param.has_default || param.is_rest) return null;
        const _opt_symbol = _.host.bound_declared_param_symbol_fn(_.host.ctx, _.file, param.pat);
        if (_opt_symbol == null) return null;
        const symbol = _opt_symbol.?;
        const is_reassigned = !_.host.bound_is_stable_binding_fn(_.host.ctx, _.file, symbol)
            && !_.host.bound_is_visible_to_eval_fn(_.host.ctx, _.file, symbol);
        if (!is_reassigned) return null;
        return symbol;
    }

    fn findCallback(argument: ExprId, takes_literal: bool): FnId? {
        const arg = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, argument);
        let written = EXPR_NONE;
        switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, arg)) {
            .Fn => {
                if (!takes_literal) written = arg else return null;
            },
            .Object props => {
                if (!takes_literal || props.len != 1) return null;
                const prop = _.host.hir_prop_record_fn(_.host.ctx, _.file, props[0]);
                const is_plain = (prop.kind == .Init || prop.kind == .Method)
                    && prop.key_name != null
                    && !prop.is_proto_setter;
                if (!is_plain) return null;
                written = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, prop.value);
            },
            else => return null,
        }
        return switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, written)) {
            .Fn cb => cb,
            else => null,
        };
    }

    fn readsOwnThis(function: FnId): bool {
        if (_.host.bound_fn_contains_this_fn(_.host.ctx, _.file, function)) return true;
        return _.host.bound_fn_evaluates_own_this_fn(_.host.ctx, _.file, function);
    }

    fn readsThisOfCall(callback: FnId): bool {
        const rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, callback);
        return rec.kind != .Arrow && _.readsOwnThis(callback);
    }

    fn canBeBody(callback: FnId, kind: InnerModuleKind, this_mode: ThisOfBody): bool {
        const rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, callback);
        const has_own_name = rec.kind == .Expr && rec.name != ATOM_NONE;
        const sees_call = _.host.bound_fn_sees_its_call_fn(_.host.ctx, _.file, callback);
        const is_block = switch (rec.body) { .Block => true, .Expr => false };
        const is_plain = (rec.kind == .Expr || rec.kind == .Arrow || rec.kind == .Method)
            && !rec.is_async_or_generator
            && !rec.has_this_param
            && is_block;
        const may_read_this = this_mode == .Exports && rec.kind != .Arrow;
        if (!is_plain || has_own_name || sees_call || (!may_read_this && _.readsOwnThis(callback))) {
            return false;
        }
        if ((rec.kind == .Arrow || !_.host.file_is_strict_fn(_.host.ctx, _.file))
            && _.host.file_uses_arguments_fn(_.host.ctx, _.file))
        {
            return false;
        }
        if (kind == .CommonJs) return true;
        const returns = _.host.bound_fn_returns_fn(_.host.ctx, _.file, callback);
        for (stmt of returns) {
            switch (_.host.hir_stmt_summary_fn(_.host.ctx, _.file, stmt)) {
                .Return val => {
                    if (val != null) return false;
                },
                else => return false,
            }
        }
        return true;
    }

    fn collectExportedSymbols(*_): void! {
        const body = _.host.file_body_stmts_fn(_.host.ctx, _.file);
        for (stmt of body) {
            switch (_.host.hir_stmt_summary_fn(_.host.ctx, _.file, stmt)) {
                .ExportNamed exp_id => {
                    const syms = _.host.bound_exported_local_symbols_fn(_.host.ctx, _.file, exp_id);
                    for (s of syms) {
                        _.exported_symbols.put(s, undefined)?;
                    }
                },
                else => {},
            }
        }
    }

    fn readDeclaration(statement: StmtId, declaration: VarDeclId): Candidate? {
        const rec = _.host.hir_var_decl_fn(_.host.ctx, _.file, declaration);
        if (!rec.is_ident || rec.is_export) return null;
        const _opt_init_expr = rec.init_expr;
        if (_opt_init_expr == null) return null;
        const init_expr = _opt_init_expr.?;
        const call = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, init_expr);
        const call_id = switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, call)) {
            .Call cid => cid,
            else => return null,
        };
        const site = _.host.hir_call_info_fn(_.host.ctx, _.file, call_id);
        if (site.chain != .No || site.args.len != 1) return null;
        const _opt_known = _.host.helpers_known_callee_any_fn(_.host.ctx, _.file, site.callee);
        if (_opt_known == null) return null;
        const known = _opt_known.?;
        const _opt_shape = classify(known);
        if (_opt_shape == null) return null;
        const shape = _opt_shape.?;
        const _opt_callback = _.findCallback(site.args[0], shape.takes_literal);
        if (_opt_callback == null) return null;
        const callback = _opt_callback.?;
        if (!_.canBeBody(callback, shape.kind, .Unknown)) return null;

        let exports_parameter: SymbolId? = null;
        let module_parameter: SymbolId? = null;
        let other_exports: SymbolId? = null;

        const cb_rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, callback);
        let p_idx: usize = 0;
        while (p_idx < cb_rec.params.len) : (p_idx += 1) {
            if (p_idx >= 3) return null;
            const _opt_param = _.findPlainParameter(callback, p_idx);
            if (_opt_param == null) return null;
            const param = _opt_param.?;
            switch (shape.arguments[p_idx]) {
                .Exports => {
                    if (exports_parameter == null) {
                        exports_parameter = param;
                    } else if (other_exports == null) {
                        other_exports = param;
                    } else {
                        return null;
                    }
                },
                .Module => {
                    if (module_parameter == null) {
                        module_parameter = param;
                    } else {
                        return null;
                    }
                },
                .None, .Other => return null,
            }
        }

        const _opt_holder = _.host.bound_declared_var_symbol_fn(_.host.ctx, _.file, rec.pat);
        if (_opt_holder == null) return null;
        const holder = _opt_holder.?;
        const is_only_seen_here = _.host.bound_is_stable_binding_fn(_.host.ctx, _.file, holder)
            && !_.host.bound_is_visible_to_eval_fn(_.host.ctx, _.file, holder)
            && !_.exported_symbols.contains(holder);
        if (!is_only_seen_here) return null;

        return Candidate.init(
            _.alloc,
            InnerModule{
                callback: callback,
                kind: shape.kind,
                holder: holder,
                statement: statement,
                caches_evaluation_error: shape.after_throw == .ThrowsAgain,
                exports_parameter: exports_parameter,
                module_parameter: module_parameter,
                require_parameter: null,
                reads_this: false,
                exports_variable: null,
                module_variable: null,
                id: null,
            },
            _.host.hir_expr_end_fn(_.host.ctx, _.file, call),
            shape.after_throw == .RunsBodyAgain,
            other_exports,
        );
    }

    fn collectCandidates(*_, has_helpers: bool): void! {
        if (has_helpers) {
            const body = _.host.file_body_stmts_fn(_.host.ctx, _.file);
            for (stmt of body) {
                if (_.host.decisions_is_dead_stmt_fn(_.host.ctx, _.file, stmt)) continue;
                switch (_.host.hir_stmt_summary_fn(_.host.ctx, _.file, stmt)) {
                    .Var decls => {
                        for (decl of decls) {
                            if (cand := _.readDeclaration(stmt, decl)) {
                                _.candidates.append(move cand)?;
                            }
                        }
                    },
                    else => {},
                }
            }
        }

        if (hook := _.host.on_find_bootstrap_fn) hook(_.host.ctx, _);
        if (_.bootstrap == null) {
            if (hook := _.host.on_find_bundle_fn) hook(_.host.ctx, _);
        }

        if (bs := _.bootstrap) {
            if (!bs.isBrowserify()) {
                _.by_symbol.append(SymbolRoleIndex{ symbol: bs.require, role: .Require, index: 0xFFFF_FFFF })?;
                _.by_symbol.append(SymbolRoleIndex{ symbol: bs.modules, role: .BootstrapState, index: 0xFFFF_FFFF })?;
                _.by_symbol.append(SymbolRoleIndex{ symbol: bs.cache, role: .BootstrapState, index: 0xFFFF_FFFF })?;
            }
        }

        let idx: u32 = 0;
        for (cand of _.candidates.items) {
            const m = cand.module;
            _.by_callback.append(FnIndexEntry{ callback: m.callback, index: idx })?;
            if (m.holder != SYMBOL_NONE) {
                _.by_symbol.append(SymbolRoleIndex{ symbol: m.holder, role: .Holder, index: idx })?;
            }
            if (p := m.require_parameter) {
                _.by_symbol.append(SymbolRoleIndex{ symbol: p, role: .Require, index: idx })?;
            }
            if (p := m.exports_parameter) {
                _.by_symbol.append(SymbolRoleIndex{ symbol: p, role: .ExportsParameter, index: idx })?;
            }
            if (p := cand.other_exports) {
                _.by_symbol.append(SymbolRoleIndex{ symbol: p, role: .OtherExports, index: idx })?;
            }
            if (p := m.module_parameter) {
                _.by_symbol.append(SymbolRoleIndex{ symbol: p, role: .ModuleParameter, index: idx })?;
            }
            idx += 1;
        }

        const empty_ctx: void = undefined;
        std.mem.sort(FnIndexEntry, _.by_callback.items, empty_ctx, lessThanFnIndex);
        std.mem.sort(SymbolRoleIndex, _.by_symbol.items, empty_ctx, lessThanSymbolRole);
    }

    fn findOnceCallbacks(): std.array_list.Managed(OnceCallback)! {
        let callbacks = std.array_list.Managed(OnceCallback).init(_.alloc);
        errdefer callbacks.deinit();
        if (!_.host.helpers_has_wrapper_fn(_.host.ctx, _.file)) return callbacks;

        const exprs_len = _.host.file_exprs_len_fn(_.host.ctx, _.file);
        let expr: u32 = 0;
        while (expr < exprs_len) : (expr += 1) {
            const call_id = switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, expr)) {
                .Call c => c,
                else => continue,
            };
            const site = _.host.hir_call_info_fn(_.host.ctx, _.file, call_id);
            if (site.chain != .No || site.args.len != 1) continue;
            const _opt_known = _.host.helpers_only_callee_fn(_.host.ctx, _.file, site.callee);
            if (_opt_known == null) continue;
            const known = _opt_known.?;
            const _opt_shape = classify(known);
            if (_opt_shape == null) continue;
            const shape = _opt_shape.?;
            if (shape.after_throw == .RunsBodyAgain
                || shape.arguments[0] == .Module
                || shape.arguments[1] == .Exports)
            {
                continue;
            }
            const _opt_cb = _.findCallback(site.args[0], shape.takes_literal);
            if (_opt_cb == null) continue;
            const cb = _opt_cb.?;
            if (_.canBeBody(cb, .CommonJs, .Unknown)) {
                callbacks.append(OnceCallback{
                    callback: cb,
                    holder: _.findHolderOfWrapper(expr),
                })?;
            }
        }

        const empty_ctx: void = undefined;
        std.mem.sort(OnceCallback, callbacks.items, empty_ctx, lessThanOnceCallback);
        return callbacks;
    }

    fn findHolderOfWrapper(call: ExprId): SymbolId? {
        const decl = switch (_.host.bound_parent_of_expr_fn(_.host.ctx, _.file, call)) {
            .VarInit d => d,
            else => return null,
        };
        const rec = _.host.hir_var_decl_fn(_.host.ctx, _.file, decl);
        if (!rec.is_ident) return null;
        const _opt_holder = _.host.bound_declared_var_symbol_fn(_.host.ctx, _.file, rec.pat);
        if (_opt_holder == null) return null;
        const holder = _opt_holder.?;
        if (!_.host.bound_is_stable_binding_fn(_.host.ctx, _.file, holder)) return null;
        if (_.host.bound_is_visible_to_eval_fn(_.host.ctx, _.file, holder)) return null;
        return holder;
    }

    fn collectBodyParameters(nested: []const OnceCallback): std.AutoHashMap(SymbolId, BodyParamValue)! {
        let params = std.AutoHashMap(SymbolId, BodyParamValue).init(_.alloc);
        errdefer params.deinit();

        for (cand of _.candidates.items) {
            if (cand.is_refused) continue;
            const m = cand.module;
            if (s := m.exports_parameter) params.put(s, BodyParamValue{ role: .ExportsParameter, body: m.callback })?;
            if (s := m.module_parameter) params.put(s, BodyParamValue{ role: .ModuleParameter, body: m.callback })?;
            if (s := m.require_parameter) params.put(s, BodyParamValue{ role: .Require, body: m.callback })?;
        }
        for (oc of nested) {
            if (s := _.findPlainParameter(oc.callback, 0)) {
                params.put(s, BodyParamValue{ role: .ExportsParameter, body: oc.callback })?;
            }
            if (s := _.findPlainParameter(oc.callback, 1)) {
                params.put(s, BodyParamValue{ role: .ModuleParameter, body: oc.callback })?;
            }
        }
        if (bs := _.bootstrap) {
            params.put(bs.require, BodyParamValue{ role: .Require, body: FN_NONE })?;
        }
        return params;
    }

    fn candidateOfCallback(function: FnId): usize? {
        if (idx := findFnIndex(_.by_callback.items, function)) return idx as usize;
        return null;
    }

    fn holdsNewEmptyObject(expression: ExprId): bool {
        const expr = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, expression);
        switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, expr)) {
            .Ident => {},
            else => return false,
        }
        const _opt_symbol = _.host.bound_binding_symbol_fn(_.host.ctx, _.file, expr);
        if (_opt_symbol == null) return false;
        const symbol = _opt_symbol.?;
        if (!_.host.bound_is_stable_binding_fn(_.host.ctx, _.file, symbol)) return false;
        const _opt_init_val = _.host.bound_binding_init_expr_fn(_.host.ctx, _.file, symbol);
        if (_opt_init_val == null) return false;
        const init_val = _opt_init_val.?;
        const val = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, init_val);
        return switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, val)) {
            .Object props => props.len == 0,
            else => false,
        };
    }

    fn runsNothing(call: CallId): bool {
        if (_.host.helpers_is_host_plain_call_fn(_.host.ctx, _.file, call)) return true;
        const site = _.host.hir_call_info_fn(_.host.ctx, _.file, call);
        const callee = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, site.callee);
        switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, callee)) {
            .Fn factory => {
                if (known := _.host.helpers_function_fn(_.host.ctx, _.file, factory)) {
                    return known.helper == .Require;
                }
                return false;
            },
            else => {},
        }
        const _opt_known = _.host.helpers_known_callee_any_fn(_.host.ctx, _.file, site.callee);
        if (_opt_known == null) return false;
        const known = _opt_known.?;
        return switch (known.helper) {
            .CommonJs, .Esm => true,
            .Export => site.args.len > 0 && _.holdsNewEmptyObject(site.args[0]),
            .Require, .Other => false,
        };
    }

    fn findEndOfHead(): u32 {
        return _.host.helpers_find_end_of_head_fn(_.host.ctx, _.file, _);
    }

    fn findSiteTime(call: ExprId, end_of_head: u32): SiteTime?! {
        const opt_funcs = findFunctionsAround(_.alloc, _.host, _.file, call)?;
        if (funcs_val := opt_funcs) {
            let funcs = funcs_val;
            defer funcs.deinit();
            if (funcs.items.len == 0) {
                return SiteTime{ .At = _.host.hir_expr_pos_fn(_.host.ctx, _.file, call) };
            }
            const outermost = funcs.items[funcs.items.len - 1];
            let i: usize = funcs.items.len;
            while (i > 0) {
                i -= 1;
                if (around := _.candidateOfCallback(funcs.items[i])) {
                    return SiteTime{ .WithBodyOf = around };
                }
            }
            const may_run_early = _.host.helpers_functions_may_run_early_fn(_.host.ctx, _.file);
            const outer_rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, outermost);
            const at: u32 = if (outer_rec.kind == .Decl)
                (if (may_run_early) 0 else end_of_head)
            else if (end_of_head > outer_rec.start)
                end_of_head
            else
                outer_rec.start;
            return SiteTime{ .At = at };
        }
        return null;
    }

    fn isExportsOf(module_expr: ExprId): bool {
        const object = _.host.hir_outermost_type_assertion_fn(_.host.ctx, _.file, module_expr);
        const member = switch (_.host.bound_parent_of_expr_fn(_.host.ctx, _.file, object)) {
            .Expr m => m,
            else => return false,
        };
        if (member == EXPR_NONE) return false;
        const _opt_mk = _.host.hir_member_key_fn(_.host.ctx, _.file, member);
        if (_opt_mk == null) return false;
        const mk = _opt_mk.?;
        if (mk.object != object || mk.name != KNOWN_EXPORTS || !mk.is_plain_dot_or_index) return false;

        const outermost = _.host.hir_outermost_type_assertion_fn(_.host.ctx, _.file, member);
        const is_deleted_or_called = switch (_.host.bound_parent_of_expr_fn(_.host.ctx, _.file, outermost)) {
            .Expr user => if (user == EXPR_NONE) false else switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, user)) {
                .Unary op => op == .Delete,
                .Call c => _.host.hir_call_info_fn(_.host.ctx, _.file, c).callee == outermost,
                .TaggedTemplate c => _.host.hir_call_info_fn(_.host.ctx, _.file, c).callee == outermost,
                else => false,
            },
            else => false,
        };
        return !is_deleted_or_called;
    }

    fn refuseOwnerOf(*_, expression: ExprId): void! {
        const opt_funcs = findFunctionsAround(_.alloc, _.host, _.file, expression)?;
        if (funcs_val := opt_funcs) {
            let funcs = funcs_val;
            defer funcs.deinit();
            for (func of funcs.items) {
                if (owner := _.candidateOfCallback(func)) {
                    _.candidates.items[owner].is_refused = true;
                    return;
                }
                if (_.host.hir_fn_record_fn(_.host.ctx, _.file, func).kind != .Arrow) {
                    return;
                }
            }
            return;
        }
        for (*cand of _.candidates.items) {
            cand.is_refused = true;
        }
    }

    fn refuseBootstrap(*_) {
        if (hook := _.host.on_refuse_bootstrap_fn) {
            hook(_.host.ctx, _);
        } else {
            _.bootstrap = null;
        }
    }

    fn readMentions(*_, end_of_head: u32): void! {
        const exprs_len = _.host.file_exprs_len_fn(_.host.ctx, _.file);
        let expr: u32 = 0;
        while (expr < exprs_len) : (expr += 1) {
            const summary = _.host.hir_expr_summary_fn(_.host.ctx, _.file, expr);
            switch (summary) {
                .Ident => {},
                .NewTarget => {
                    if (!_.host.decisions_is_dead_expr_fn(_.host.ctx, _.file, expr)) {
                        _.refuseOwnerOf(expr)?;
                    }
                    continue;
                },
                .Super => {
                    if (!_.host.decisions_is_dead_expr_fn(_.host.ctx, _.file, expr)) {
                        _.names_super = true;
                        _.refuseOwnerOf(expr)?;
                    }
                    continue;
                },
                else => continue,
            }

            if (!_.host.bound_is_evaluated_ident_fn(_.host.ctx, _.file, expr)
                || _.host.decisions_is_dead_expr_fn(_.host.ctx, _.file, expr))
            {
                continue;
            }
            const _opt_symbol = _.host.bound_binding_symbol_fn(_.host.ctx, _.file, expr);
            if (_opt_symbol == null) continue;
            const symbol = _opt_symbol.?;
            const _opt_role_entry = findSymbolRole(_.by_symbol.items, symbol);
            if (_opt_role_entry == null) continue;
            const role_entry = _opt_role_entry.?;
            const idx = role_entry.index as usize;

            if (_.host.bound_has_dynamic_lookup_fn(_.host.ctx, _.file, expr)) {
                if (idx < _.candidates.items.len) {
                    _.candidates.items[idx].is_refused = true;
                } else {
                    _.refuseBootstrap();
                }
                continue;
            }

            switch (role_entry.role) {
                .Require => {
                    if (hook := _.host.on_read_mention_of_require_fn) {
                        hook(_.host.ctx, _, expr, end_of_head, idx);
                    }
                },
                .BootstrapState => {
                    const _opt_in_req = _.host.on_is_in_require_fn;
                    const in_req = if (_opt_in_req != null) _opt_in_req.?(_.host.ctx, _, expr) else false;
                    if (!in_req) _.refuseBootstrap();
                },
                .Holder => {
                    if (call := findPlainCallOf(_.host, _.file, expr)) {
                        const time_opt = _.findSiteTime(call, end_of_head)?;
                        if (time := time_opt) {
                            _.candidates.items[idx].sites.append(time)?;
                            _.candidates.items[idx].calls.append(call)?;
                        } else {
                            _.candidates.items[idx].is_refused = true;
                        }
                    } else {
                        _.candidates.items[idx].is_refused = true;
                    }
                },
                .ExportsParameter => {},
                .OtherExports => {
                    _.candidates.items[idx].module.exports_variable = _.candidates.items[idx].other_exports;
                },
                .ModuleParameter => {
                    if (!_.isExportsOf(expr) && !isOperandOfTypeof(_.host, _.file, expr)) {
                        const _opt_can_escape = _.host.on_can_expose_module_object_fn;
                        const can_escape = if (_opt_can_escape != null) _opt_can_escape.?(_.host.ctx, _, idx) else false;
                        if (can_escape) {
                            _.candidates.items[idx].exposes_module_object = true;
                        } else {
                            _.candidates.items[idx].is_refused = true;
                        }
                    }
                },
            }
        }

        const unread_syms = _.host.bound_bindings_read_without_expr_fn(_.host.ctx, _.file);
        for (sym of unread_syms) {
            if (role_entry := findSymbolRole(_.by_symbol.items, sym)) {
                const idx = role_entry.index as usize;
                if (idx < _.candidates.items.len) {
                    _.candidates.items[idx].is_refused = true;
                } else {
                    _.refuseBootstrap();
                }
            }
        }
    }

    fn findFirstCalls(): std.array_list.Managed(u32)! {
        const count = _.candidates.items.len;
        let called_in_body = std.array_list.Managed(std.array_list.Managed(u32)).init(_.alloc);
        defer {
            for (*list of called_in_body.items) list.deinit();
            called_in_body.deinit();
        }
        called_in_body.ensureTotalCapacity(count)?;
        let i: usize = 0;
        while (i < count) : (i += 1) {
            called_in_body.appendAssumeCapacity(std.array_list.Managed(u32).init(_.alloc));
        }

        let pending = MinTimeHeap.init(_.alloc);
        defer pending.~init();

        i = 0;
        while (i < count) : (i += 1) {
            for (site of _.candidates.items[i].sites.items) {
                switch (site) {
                    .At pos => pending.push(TimeIndexPair{ time: pos, index: i as u32 })?,
                    .WithBodyOf around => {
                        if (around < count) {
                            called_in_body.items[around].append(i as u32)?;
                        }
                    },
                }
            }
        }

        i = 0;
        while (i < count) : (i += 1) {
            if (_.candidates.items[i].is_refused) {
                const def_at = _.candidates.items[i].defined_at;
                for (target of called_in_body.items[i].items) {
                    pending.push(TimeIndexPair{ time: def_at, index: target })?;
                }
            }
        }

        let first_calls = std.array_list.Managed(u32).init(_.alloc);
        errdefer first_calls.deinit();
        first_calls.appendNTimes(0xFFFF_FFFF, count)?;

        let is_known = std.array_list.Managed(bool).init(_.alloc);
        defer is_known.deinit();
        is_known.appendNTimes(false, count)?;

        while (entry := pending.pop()) {
            const idx = entry.index as usize;
            if (is_known.items[idx]) continue;
            is_known.items[idx] = true;
            first_calls.items[idx] = entry.time;
            if (_.candidates.items[idx].is_refused) continue;
            const def_at = _.candidates.items[idx].defined_at;
            const start = if (entry.time > def_at) entry.time else def_at;
            for (target of called_in_body.items[idx].items) {
                pending.push(TimeIndexPair{ time: start, index: target })?;
            }
        }
        return first_calls;
    }

    fn findBodyOfParameter(params: *const std.AutoHashMap(SymbolId, BodyParamValue), expression: ExprId, sought: Role): FnId? {
        const expr = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, expression);
        switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, expr)) {
            .Ident => {},
            else => return null,
        }
        const _opt_symbol = _.host.bound_binding_symbol_fn(_.host.ctx, _.file, expr);
        if (_opt_symbol == null) return null;
        const symbol = _opt_symbol.?;
        const _opt_entry = params.get(symbol);
        if (_opt_entry == null) return null;
        const entry = _opt_entry.?;
        if (entry.role == sought) return entry.body;
        return null;
    }

    fn findOwnerOfExports(params: *const std.AutoHashMap(SymbolId, BodyParamValue), expression: ExprId): FnId? {
        const expr = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, expression);
        if (mk := _.host.hir_member_key_fn(_.host.ctx, _.file, expr)) {
            if (mk.name == KNOWN_EXPORTS) {
                return _.findBodyOfParameter(params, mk.object, .ModuleParameter);
            }
            return null;
        }
        return _.findBodyOfParameter(params, expr, .ExportsParameter);
    }

    fn isEvaluatedByBody(body: FnId, start_expr: ExprId): bool {
        let expr = start_expr;
        while (true) {
            let stmt = STMT_NONE;
            switch (_.host.bound_parent_of_expr_fn(_.host.ctx, _.file, expr)) {
                .Expr outer => {
                    switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, outer)) {
                        .Assign a => {
                            if (a.is_plain && a.value == expr) {
                                expr = outer;
                                continue;
                            }
                            return false;
                        },
                        .Binary op => {
                            if (op == .Comma) {
                                expr = outer;
                                continue;
                            }
                            return false;
                        },
                        else => return false,
                    }
                },
                .Stmt s => { stmt = s; },
                .VarInit decl => { stmt = _.host.bound_var_stmt_fn(_.host.ctx, _.file, decl); },
                else => return false,
            }
            if (stmt == STMT_NONE) return false;
            return switch (_.host.bound_parent_of_stmt_fn(_.host.ctx, _.file, stmt)) {
                .FnBody b => b == body,
                else => false,
            };
        }
    }

    fn findValueOfGetter(getter: ExprId): ExprId? {
        const expr = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, getter);
        const func = switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, expr)) {
            .Fn f => f,
            else => return null,
        };
        const rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, func);
        return switch (rec.body) {
            .Expr val => val,
            .Block stmts => {
                if (stmts.len != 1) return null;
                return switch (_.host.hir_stmt_summary_fn(_.host.ctx, _.file, stmts[0])) {
                    .Return val => val,
                    else => null,
                };
            },
        };
    }

    fn collectDefinedExports(
        params: *const std.AutoHashMap(SymbolId, BodyParamValue),
        call: CallId,
        found: *std.AutoHashMap(u64, ExprId),
    ): void! {
        const site = _.host.hir_call_info_fn(_.host.ctx, _.file, call);
        if (site.chain != .No || site.args.len < 2 || site.args.len > 3) return;
        const callee = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, site.callee);
        const _opt_mk = _.host.hir_member_key_fn(_.host.ctx, _.file, callee);
        if (_opt_mk == null) return;
        const mk = _opt_mk.?;
        const _opt_body = _.findOwnerOfExports(params, site.args[0]);
        if (_opt_body == null) return;
        const body = _opt_body.?;
        if (_.findBodyOfParameter(params, mk.object, .Require) == null) return;

        const second = _.host.hir_skip_type_assertions_fn(_.host.ctx, _.file, site.args[1]);
        switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, second)) {
            .Object props => {
                if (site.args.len != 2) return;
                for (prop_id of props) {
                    const prop = _.host.hir_prop_record_fn(_.host.ctx, _.file, prop_id);
                    if (prop.kind != .Init && prop.kind != .Method) continue;
                    const _opt_name = _.host.hir_runtime_prop_key_fn(_.host.ctx, _.file, prop_id);
                    if (_opt_name == null) continue;
                    const name = _opt_name.?;
                    if (val := _.findValueOfGetter(prop.value)) {
                        found.put(ExportKey{ body: body, name: name }.pack(), val)?;
                    }
                }
            },
            .String name => {
                if (site.args.len != 3) return;
                if (val := _.findValueOfGetter(site.args[2])) {
                    found.put(ExportKey{ body: body, name: name }.pack(), val)?;
                }
            },
            else => {},
        }
    }

    fn collectStoredExports(nested: []const OnceCallback): std.AutoHashMap(u64, ExprId)! {
        let found = std.AutoHashMap(u64, ExprId).init(_.alloc);
        errdefer found.deinit();

        let params = _.collectBodyParameters(nested)?;
        defer params.deinit();
        if (params.count() == 0) return found;

        let stores = std.AutoHashMap(u64, ExportStores).init(_.alloc);
        defer stores.deinit();

        const exprs_len = _.host.file_exprs_len_fn(_.host.ctx, _.file);
        let node: u32 = 0;
        while (node < exprs_len) : (node += 1) {
            switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, node)) {
                .Call call => _.collectDefinedExports(&params, call, &found)?,
                .Assign a => {
                    if (!a.is_plain) continue;
                    const _opt_mk = _.host.hir_member_key_fn(_.host.ctx, _.file, a.target);
                    if (_opt_mk == null) continue;
                    const mk = _opt_mk.?;
                    let body: FnId = FN_NONE;
                    let exp_name: Atom? = null;
                    if (mk.name == KNOWN_EXPORTS) {
                        if (whole := _.findBodyOfParameter(&params, mk.object, .ModuleParameter)) {
                            body = whole;
                            exp_name = null;
                        }
                    }
                    if (body == FN_NONE) {
                        if (owner := _.findOwnerOfExports(&params, mk.object)) {
                            body = owner;
                            exp_name = mk.name;
                        } else {
                            continue;
                        }
                    }
                    if (_.host.decisions_is_dead_expr_fn(_.host.ctx, _.file, a.target)) continue;

                    const key = ExportKey{ body: body, name: exp_name }.pack();
                    const pos = _.host.hir_expr_pos_fn(_.host.ctx, _.file, node);
                    let store = ExportStores{
                        last: a.value,
                        position: pos,
                        is_last_in_body: _.isEvaluatedByBody(body, node),
                        is_only: true,
                    };
                    if (existing := stores.getPtr(key)) {
                        store.is_only = false;
                        existing.is_only = false;
                        if (existing.position < store.position) {
                            existing.* = store;
                        }
                    } else {
                        stores.put(key, store)?;
                    }
                },
                else => {},
            }
        }

        let by_calls = _.host.bound_collect_exports_by_calls_fn(_.host.ctx, _.alloc, _.file, &params)?;
        defer by_calls.deinit();
        for (entry of by_calls.items) {
            if (val := entry.value) {
                const key = ExportKey{ body: entry.body, name: entry.name }.pack();
                if (!stores.contains(key) && !found.contains(key)) {
                    found.put(key, val)?;
                }
            }
        }

        let it = stores.iterator();
        while (kv := it.next()) {
            const st = kv.value_ptr.*;
            if (st.is_last_in_body || st.is_only) {
                found.put(kv.key_ptr.*, st.last)?;
            }
        }
        return found;
    }

    fn countHoldersByStatement(): std.AutoHashMap(StmtId, usize)! {
        let counts = std.AutoHashMap(StmtId, usize).init(_.alloc);
        errdefer counts.deinit();
        for (cand of _.candidates.items) {
            if (cand.is_refused) continue;
            const gop = counts.getOrPut(cand.module.statement)?;
            if (!gop.found_existing) {
                gop.value_ptr.* = 0;
            }
            gop.value_ptr.* += 1;
        }
        return counts;
    }

    fn countDeclarations(statement: StmtId): usize {
        return switch (_.host.hir_stmt_summary_fn(_.host.ctx, _.file, statement)) {
            .Var decls => decls.len,
            else => 0,
        };
    }

    fn isCalledWhereWritten(function: FnId): bool {
        const rec = _.host.hir_fn_record_fn(_.host.ctx, _.file, function);
        if (rec.is_async_or_generator) return false;
        const _opt_written = _.host.bound_fn_owner_expr_fn(_.host.ctx, _.file, function);
        if (_opt_written == null) return false;
        const written = _opt_written.?;
        const user = switch (_.host.bound_parent_of_expr_fn(_.host.ctx, _.file, written)) {
            .Expr u => u,
            else => return false,
        };
        if (user == EXPR_NONE) return false;
        let callee = written;
        if (mk := _.host.hir_member_key_fn(_.host.ctx, _.file, user)) {
            if (mk.object == written && mk.name == KNOWN_CALL) {
                callee = user;
            }
        }
        const call = switch (_.host.bound_parent_of_expr_fn(_.host.ctx, _.file, callee)) {
            .Expr c => c,
            else => return false,
        };
        if (call == EXPR_NONE) return false;
        if (_.host.bound_fn_finds_itself_fn(_.host.ctx, _.file, function)) return false;
        return switch (_.host.hir_expr_summary_fn(_.host.ctx, _.file, call)) {
            .Call cid => _.host.hir_call_info_fn(_.host.ctx, _.file, cid).callee == callee,
            else => false,
        };
    }

    fn findPlaceOfCall(call: ExprId): PlaceOfCall? {
        let is_in_try = false;
        let is_in_loop = false;
        let parent = _.host.bound_parent_of_expr_fn(_.host.ctx, _.file, call);
        let code = CallingCode{ .TopLevel = undefined };

        while (true) {
            switch (parent) {
                .Expr outer => {
                    if (outer == EXPR_NONE) return null;
                    parent = _.host.bound_parent_of_expr_fn(_.host.ctx, _.file, outer);
                },
                .Prop prop => {
                    parent = Parent{ .Expr = _.host.bound_prop_owner_fn(_.host.ctx, _.file, prop) };
                },
                .PropKey prop => {
                    parent = Parent{ .Expr = _.host.bound_prop_owner_fn(_.host.ctx, _.file, prop) };
                },
                .VarInit decl => {
                    parent = Parent{ .Stmt = _.host.bound_var_stmt_fn(_.host.ctx, _.file, decl) };
                },
                .Case c => {
                    parent = Parent{ .Stmt = _.host.bound_case_stmt_fn(_.host.ctx, _.file, c) };
                },
                .Stmt stmt => {
                    if (stmt == STMT_NONE) return null;
                    switch (_.host.hir_stmt_summary_fn(_.host.ctx, _.file, stmt)) {
                        .Try => { is_in_try = true; },
                        .Loop => { is_in_loop = true; },
                        else => {},
                    }
                    parent = _.host.bound_parent_of_stmt_fn(_.host.ctx, _.file, stmt);
                },
                .File => {
                    code = CallingCode{ .TopLevel = undefined };
                    break;
                },
                .FnBody func => {
                    if (body := _.candidateOfCallback(func)) {
                        code = CallingCode{ .BodyOf = body };
                        break;
                    }
                    const _opt_written = _.host.bound_fn_owner_expr_fn(_.host.ctx, _.file, func);
                    if (_opt_written == null) return null;
                    const written = _opt_written.?;
                    if (!_.isCalledWhereWritten(func)) return null;
                    parent = _.host.bound_parent_of_expr_fn(_.host.ctx, _.file, written);
                },
                else => return null,
            }
        }
        return PlaceOfCall{ code: code, is_in_try: is_in_try, is_in_loop: is_in_loop };
    }

    fn refuseBodiesThatMayRunAgain(*_): void! {
        let any_runs_again = false;
        for (cand of _.candidates.items) {
            if (cand.runs_again_after_throw) {
                any_runs_again = true;
                break;
            }
        }
        if (!any_runs_again) return;

        const count = _.candidates.items.len;
        let places = std.array_list.Managed(std.array_list.Managed(PlaceOfCall?)).init(_.alloc);
        defer {
            for (*p of places.items) p.deinit();
            places.deinit();
        }
        places.ensureTotalCapacity(count)?;

        let runs_again = std.array_list.Managed(bool).init(_.alloc);
        defer runs_again.deinit();
        runs_again.ensureTotalCapacity(count)?;

        let is_uncaught = std.array_list.Managed(bool).init(_.alloc);
        defer is_uncaught.deinit();
        is_uncaught.ensureTotalCapacity(count)?;

        let runs_once = std.array_list.Managed(bool).init(_.alloc);
        defer runs_once.deinit();
        runs_once.ensureTotalCapacity(count)?;

        for (cand of _.candidates.items) {
            let cand_places = std.array_list.Managed(PlaceOfCall?).init(_.alloc);
            errdefer cand_places.deinit();
            cand_places.ensureTotalCapacity(cand.calls.items.len)?;
            for (c of cand.calls.items) {
                cand_places.appendAssumeCapacity(_.findPlaceOfCall(c));
            }
            places.appendAssumeCapacity(cand_places);

            const known = !cand.is_refused && cand.module.holder != SYMBOL_NONE;
            runs_again.appendAssumeCapacity(cand.runs_again_after_throw);
            is_uncaught.appendAssumeCapacity(known);
            runs_once.appendAssumeCapacity(!cand.runs_again_after_throw || known);
        }

        dropUnless(_.alloc, places.items, is_uncaught.items, DropHoldsFn{ ctx: null, call: holdsUncaught })?;

        let ctx_val = RunsOnceCtx{
            runs_again: runs_again.items,
            is_uncaught: is_uncaught.items,
        };
        dropUnless(_.alloc, places.items, runs_once.items, DropHoldsFn{
            ctx: unsafe { @ptrCast(&ctx_val) },
            call: holdsRunsOnce,
        })?;

        let idx: usize = 0;
        while (idx < count) : (idx += 1) {
            if (_.candidates.items[idx].runs_again_after_throw && !runs_once.items[idx]) {
                _.candidates.items[idx].is_refused = true;
            }
        }
    }

    fn refuseMisfits(*_): void! {
        let first_calls = _.findFirstCalls()?;
        defer first_calls.deinit();

        let idx: usize = 0;
        while (idx < _.candidates.items.len) : (idx += 1) {
            const cand = &_.candidates.items[idx];
            const names_exports_twice = cand.other_exports != null
                && cand.module.exports_variable != null
                && cand.module.exports_variable.? == cand.other_exports.?;
            if (names_exports_twice && cand.exposes_module_object) {
                cand.is_refused = true;
            }
            if (first_calls.items[idx] < cand.defined_at) {
                cand.is_refused = true;
            }
        }

        if (hook := _.host.on_refuse_outer_scope_fn) hook(_.host.ctx, _);
        if (hook := _.host.on_find_ids_of_modules_fn) hook(_.host.ctx, _);

        let holders = _.countHoldersByStatement()?;
        defer holders.deinit();

        idx = 0;
        while (idx < _.candidates.items.len) : (idx += 1) {
            const stmt = _.candidates.items[idx].module.statement;
            if (stmt == STMT_NONE) continue;
            const _opt_holder_count = holders.get(stmt);
            const holder_count = if (_opt_holder_count != null) _opt_holder_count.? else 0;
            if (holder_count != _.countDeclarations(stmt)) {
                _.candidates.items[idx].is_refused = true;
            }
        }

        if (hook := _.host.on_settle_bootstrap_fn) hook(_.host.ctx, _);
    }

    fn finish(once_callbacks: []const OnceCallback): FileModules! {
        let result = FileModules.init(_.alloc);
        errdefer result.~init();

        let out_idx: u32 = 0;
        for (cand of _.candidates.items) {
            if (cand.is_refused) continue;
            const accepted = cand.acceptedModule();
            result.modules.append(accepted)?;
            result.statements.append(accepted.statement)?;
            result.by_callback.append(FnIndexEntry{ callback: cand.module.callback, index: out_idx })?;
            for (c of cand.calls.items) {
                result.calls.append(ExprIndexEntry{ expr: c, index: out_idx })?;
            }
            for (r of cand.requests.items) {
                result.requests.append(ExprIndexEntry{ expr: r, index: out_idx })?;
            }
            out_idx += 1;
        }

        const empty_ctx: void = undefined;
        std.mem.sort(FnIndexEntry, result.by_callback.items, empty_ctx, lessThanFnIndex);
        std.mem.sort(ExprIndexEntry, result.calls.items, empty_ctx, lessThanExprIndex);
        std.mem.sort(ExprIndexEntry, result.requests.items, empty_ctx, lessThanExprIndex);
        std.mem.sort(StmtId, result.statements.items, empty_ctx, lessThanU32);

        let nested = std.array_list.Managed(OnceCallback).init(_.alloc);
        defer nested.deinit();
        for (oc of once_callbacks) {
            if (findFnIndex(result.by_callback.items, oc.callback) == null) {
                nested.append(oc)?;
                result.once_callbacks.append(oc.callback)?;
            }
        }

        result.stored_exports.deinit();
        result.stored_exports = _.collectStoredExports(nested.items)?;

        result.nested_bodies.deinit();
        result.nested_bodies = listNestedBodies(_.alloc, nested.items)?;

        result.names_super = _.names_super;
        if (hook := _.host.on_names_of_require_fn) {
            result.names_of_require.deinit();
            result.names_of_require = hook(_.host.ctx, _, _.alloc)?;
        }
        if (hook := _.host.on_helpers_of_bootstrap_fn) {
            result.helpers.deinit();
            result.helpers = hook(_.host.ctx, _, _.alloc)?;
        }
        if (bs := _.bootstrap) {
            result.bootstrap = RuntimeOfBundle{
                literal: bs.literal,
                require: bs.require,
                call: bs.call,
                module_object: bs.module_object,
            };
        }
        return result;
    }
}

fn listNestedBodies(alloc: std.mem.Allocator, nested: []const OnceCallback): std.array_list.Managed(SymbolFnEntry)! {
    let bodies = std.array_list.Managed(SymbolFnEntry).init(alloc);
    errdefer bodies.deinit();
    for (oc of nested) {
        if (holder := oc.holder) {
            bodies.append(SymbolFnEntry{ symbol: holder, callback: oc.callback })?;
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(SymbolFnEntry, bodies.items, empty_ctx, lessThanSymbolFn);
    return bodies;
}

// ---------------------------------------------------------------------------
// Top-level entry points: isClosedBundle, findInFile, WrappedModules
// ---------------------------------------------------------------------------

pub fn isClosedBundle(
    alloc: std.mem.Allocator,
    host: *const WrappedHostView,
    file: FileId,
    platform_bits: u32,
): bool! {
    const finder_opt = Finder.init(alloc, host, file);
    if (finder_opt == null) return false;
    let finder = finder_opt.?;
    defer finder.~init();

    const _opt_mentions_hook = host.on_find_mentions_of_require_fn;
    if (_opt_mentions_hook == null) return false;
    const mentions_hook = _opt_mentions_hook.?;
    const mentions_opt = mentions_hook(host.ctx, &finder, platform_bits, alloc)?;
    if (mentions_opt == null) return false;
    let mentions = mentions_opt.?;
    defer mentions.deinit();

    finder.collectExportedSymbols()?;
    finder.collectCandidates(host.helpers_may_call_fn(host.ctx, file))?;
    const end_of_head = finder.findEndOfHead();
    finder.readMentions(end_of_head)?;
    finder.refuseMisfits()?;

    const _opt_bs = finder.bootstrap;
    if (_opt_bs == null) return false;
    const bs = _opt_bs.?;
    const is_browserify = bs.require == SYMBOL_NONE && bs.call != EXPR_NONE;
    if (!is_browserify) return false;

    for (mention of mentions.items) {
        const around_opt = findFunctionsAround(alloc, host, file, mention)?;
        if (around_opt == null) return false;
        let around = around_opt.?;
        defer around.deinit();
        let contains_bs = false;
        for (f of around.items) {
            if (f == bs.function) {
                contains_bs = true;
                break;
            }
        }
        if (!contains_bs) return false;
    }
    return true;
}

pub fn findInFile(alloc: std.mem.Allocator, host: *const WrappedHostView, file: FileId): FileModules! {
    const finder_opt = Finder.init(alloc, host, file);
    if (finder_opt == null) return FileModules.init(alloc);
    let finder = finder_opt.?;
    defer finder.~init();

    finder.collectExportedSymbols()?;
    finder.collectCandidates(host.helpers_may_call_fn(host.ctx, file))?;
    let once_callbacks = finder.findOnceCallbacks()?;
    defer once_callbacks.deinit();

    if (finder.candidates.items.len == 0) {
        let out = FileModules.init(alloc);
        errdefer out.~init();
        out.stored_exports.deinit();
        out.stored_exports = finder.collectStoredExports(once_callbacks.items)?;
        out.nested_bodies.deinit();
        out.nested_bodies = listNestedBodies(alloc, once_callbacks.items)?;
        for (oc of once_callbacks.items) {
            out.once_callbacks.append(oc.callback)?;
        }
        return out;
    }

    const end_of_head = finder.findEndOfHead();
    finder.readMentions(end_of_head)?;
    finder.refuseBodiesThatMayRunAgain()?;
    finder.refuseMisfits()?;
    return finder.finish(once_callbacks.items);
}

pub struct CallModulePair {
    call: ExprId,
    module: *const InnerModule,
}

pub struct WrappedModules {
    alloc: std.mem.Allocator,
    files: std.array_list.Managed(FileModules),

    static fn init(alloc: std.mem.Allocator): WrappedModules {
        return WrappedModules{
            alloc: alloc,
            files: std.array_list.Managed(FileModules).init(alloc),
        };
    }

    ~init() {
        for (*f of _.files.items) f.~init();
        _.files.deinit();
    }

    static fn compute(alloc: std.mem.Allocator, host: *const WrappedHostView): WrappedModules! {
        let wrapped = WrappedModules.init(alloc);
        errdefer wrapped.~init();

        wrapped.files.ensureTotalCapacity(host.total_module_count)?;
        let i: usize = 0;
        while (i < host.total_module_count) : (i += 1) {
            wrapped.files.appendAssumeCapacity(FileModules.init(alloc));
        }

        for (file of host.compiled_files) {
            if (host.file_may_be_reevaluated_fn(host.ctx, file)) continue;
            const idx = file.raw as usize;
            if (idx >= wrapped.files.items.len) continue;
            const found = findInFile(alloc, host, file)?;
            wrapped.files.items[idx].~init();
            wrapped.files.items[idx] = move found;
        }
        return wrapped;
    }

    fn fileSlotIdx(file: FileId): usize? {
        const idx = file.raw as usize;
        if (idx >= _.files.items.len) return null;
        return idx;
    }

    fn ofFile(file: FileId): []const InnerModule {
        if (idx := _.fileSlotIdx(file)) return _.files.items[idx].modules.items;
        let empty: [0]InnerModule = undefined;
        return empty[0..0];
    }

    fn holdsModules(file: FileId, statement: StmtId): bool {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return false;
        const slot = &_.files.items[idx_opt.?];
        return binarySearchU32(slot.statements.items, statement);
    }

    fn ofCallback(file: FileId, callback: FnId): (*const InnerModule)? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        const _opt_idx = findFnIndex(slot.by_callback.items, callback);
        if (_opt_idx == null) return null;
        const idx = _opt_idx.?;
        return &slot.modules.items[idx];
    }

    fn exportedValue(file: FileId, body: FnId, name: Atom?): ExprId? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        return slot.stored_exports.get(ExportKey{ body: body, name: name }.pack());
    }

    fn runsOncePerClosure(file: FileId, function: FnId): bool {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return false;
        const slot = &_.files.items[idx_opt.?];
        return binarySearchU32(slot.once_callbacks.items, function);
    }

    fn namesSuper(file: FileId): bool {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return false;
        const slot = &_.files.items[idx_opt.?];
        return slot.names_super;
    }

    fn callsIn(alloc: std.mem.Allocator, file: FileId): std.array_list.Managed(CallModulePair)! {
        let out = std.array_list.Managed(CallModulePair).init(alloc);
        errdefer out.deinit();
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return out;
        const slot = &_.files.items[idx_opt.?];
        out.ensureTotalCapacity(slot.calls.items.len)?;
        for (entry of slot.calls.items) {
            out.appendAssumeCapacity(CallModulePair{
                call: entry.expr,
                module: &slot.modules.items[entry.index],
            });
        }
        return out;
    }

    fn requestsIn(alloc: std.mem.Allocator, file: FileId): std.array_list.Managed(CallModulePair)! {
        let out = std.array_list.Managed(CallModulePair).init(alloc);
        errdefer out.deinit();
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return out;
        const slot = &_.files.items[idx_opt.?];
        out.ensureTotalCapacity(slot.requests.items.len)?;
        for (entry of slot.requests.items) {
            out.appendAssumeCapacity(CallModulePair{
                call: entry.expr,
                module: &slot.modules.items[entry.index],
            });
        }
        return out;
    }

    fn ofCall(host: *const WrappedHostView, file: FileId, call: ExprId): (*const InnerModule)? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        if (slot.calls.items.len == 0) return null;
        const skipped = host.hir_skip_type_assertions_fn(host.ctx, file, call);
        const _opt_idx = findExprIndex(slot.calls.items, skipped);
        if (_opt_idx == null) return null;
        const idx = _opt_idx.?;
        return &slot.modules.items[idx];
    }

    fn bodyOfCall(host: *const WrappedHostView, file: FileId, call: ExprId): FnId? {
        if (inner := _.ofCall(host, file, call)) {
            if (inner.kind == .CommonJs) return inner.callback;
            return null;
        }
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        if (slot.nested_bodies.items.len == 0) return null;
        const skipped = host.hir_skip_type_assertions_fn(host.ctx, file, call);
        const cid = switch (host.hir_expr_summary_fn(host.ctx, file, skipped)) {
            .Call c => c,
            else => return null,
        };
        const site = host.hir_call_info_fn(host.ctx, file, cid);
        const callee = host.hir_skip_type_assertions_fn(host.ctx, file, site.callee);
        switch (host.hir_expr_summary_fn(host.ctx, file, callee)) {
            .Ident => {},
            else => return null,
        }
        const _opt_symbol = host.bound_binding_symbol_fn(host.ctx, file, callee);
        if (_opt_symbol == null) return null;
        const symbol = _opt_symbol.?;
        return findNestedBody(slot.nested_bodies.items, symbol);
    }

    fn enclosing(
        alloc: std.mem.Allocator,
        host: *const WrappedHostView,
        file: FileId,
        expression: ExprId,
    ): (*const InnerModule)?! {
        if (_.ofFile(file).len == 0) return null;
        const opt_funcs = findFunctionsAround(alloc, host, file, expression)?;
        if (funcs_val := opt_funcs) {
            let funcs = funcs_val;
            defer funcs.deinit();
            let i = funcs.items.len;
            while (i > 0) {
                i -= 1;
                if (m := _.ofCallback(file, funcs.items[i])) return m;
            }
        }
        return null;
    }

    fn literalOfBodies(file: FileId): ExprId? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        if (bs := slot.bootstrap) return bs.literal;
        return null;
    }

    fn isLiteralOfBodies(file: FileId, expression: ExprId): bool {
        if (lit := _.literalOfBodies(file)) return lit == expression;
        return false;
    }

    fn isStartOfBundle(file: FileId, expression: ExprId): bool {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return false;
        const slot = &_.files.items[idx_opt.?];
        if (bs := slot.bootstrap) return bs.call == expression;
        return false;
    }

    fn helperOfMember(host: *const WrappedHostView, file: FileId, callee: ExprId): (*const KnownFunction)? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        if (slot.helpers.items.len == 0) return null;
        const skipped = host.hir_skip_type_assertions_fn(host.ctx, file, callee);
        const _opt_mk = host.hir_member_key_fn(host.ctx, file, skipped);
        if (_opt_mk == null) return null;
        const mk = _opt_mk.?;
        const obj = host.hir_skip_type_assertions_fn(host.ctx, file, mk.object);
        switch (host.hir_expr_summary_fn(host.ctx, file, obj)) {
            .Ident => {},
            else => return null,
        }
        const _opt_symbol = host.bound_binding_symbol_fn(host.ctx, file, obj);
        if (_opt_symbol == null) return null;
        const symbol = _opt_symbol.?;
        if (!binarySearchU32(slot.names_of_require.items, symbol)) return null;
        let idx: usize = 0;
        for (entry of slot.helpers.items) {
            if (entry.name == mk.name) return &slot.helpers.items[idx].helper;
            idx += 1;
        }
        return null;
    }

    fn moduleObject(file: FileId): ModuleObject? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        const _opt_bs = slot.bootstrap;
        if (_opt_bs == null) return null;
        const bs = _opt_bs.?;
        return bs.module_object;
    }

    fn requireFunction(file: FileId): SymbolId? {
        const idx_opt = _.fileSlotIdx(file);
        if (idx_opt == null) return null;
        const slot = &_.files.items[idx_opt.?];
        const _opt_bs = slot.bootstrap;
        if (_opt_bs == null) return null;
        const bs = _opt_bs.?;
        if (bs.require == SYMBOL_NONE) return null;
        return bs.require;
    }

    fn isExportsObject(host: *const WrappedHostView, file: FileId, expression: ExprId): FnId? {
        const modules = _.ofFile(file);
        const skipped = host.hir_skip_type_assertions_fn(host.ctx, file, expression);
        switch (host.hir_expr_summary_fn(host.ctx, file, skipped)) {
            .Ident => {
                if (sym := host.bound_binding_symbol_fn(host.ctx, file, skipped)) {
                    for (m of modules) {
                        if (ep := m.exports_parameter) {
                            if (ep == sym) return m.callback;
                        }
                    }
                    return null;
                }
            },
            else => {},
        }
        const _opt_mk = host.hir_member_key_fn(host.ctx, file, skipped);
        if (_opt_mk == null) return null;
        const mk = _opt_mk.?;
        if (mk.name != KNOWN_EXPORTS) return null;
        const obj = host.hir_skip_type_assertions_fn(host.ctx, file, mk.object);
        switch (host.hir_expr_summary_fn(host.ctx, file, obj)) {
            .Ident => {},
            else => return null,
        }
        const _opt_sym = host.bound_binding_symbol_fn(host.ctx, file, obj);
        if (_opt_sym == null) return null;
        const sym = _opt_sym.?;
        for (m of modules) {
            if (mp := m.module_parameter) {
                if (mp == sym) return m.callback;
            }
        }
        return null;
    }
}
