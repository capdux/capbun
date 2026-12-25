// Source: bun-v1.5.0 src/aot/modules/commonjs_exports/summary.rs | Eco: decouple

import builtins_id from "../../builtins/id.cp";
import load_proj from "../../load/project.cp";
import failures_mod from "../failures.cp";
import inline_star_mod from "./inline_star.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const FileId = load_proj.FileId;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const InnerModuleRef = failures_mod.InnerModuleRef;
pub const InlineStar = inline_star_mod.InlineStar;

pub const Atom = u32;
pub const SymbolId = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const CallId = u32;
pub const PropId = u32;
pub const VarDeclId = u32;
pub const ParamId = u32;
pub const CaseId = u32;
pub const ScopeId = u32;
pub const PatId = u32;

pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const KNOWN_ES_MODULE: Atom = 1;

const empty_ctx: void = undefined;

pub enum KnownMarker: u8 { Present = 0, Absent = 1, }

pub struct StoredValueData { name: Atom, statement: StmtId, value: ExprId, }

pub struct StoredGetterData { name: Atom, statement: StmtId, getter: ExprId, is_enumerable: bool, }

pub struct StoredAllOfData {
    statement: StmtId,
    /// Not of a module in a wrapper.
    site: u32?,
}

pub union(enum) StoredName {
    Value: StoredValueData,
    Getter: StoredGetterData,
    AllOf: StoredAllOfData,
    fn name(): Atom? {
        return switch (_) { .Value v => v.name, .Getter g => g.name, .AllOf => null, };
    }
    fn statement(): StmtId {
        return switch (_) { .Value v => v.statement, .Getter g => g.statement, .AllOf a => a.statement, };
    }
}

pub struct ExportsSummary {
    names: std.array_list.Managed(StoredName),
    marker: KnownMarker?,
    object_escapes: bool,
    module_object_escapes: bool,
    replaced_by: ExprId?,
    /// `module.exports = value` takes the place of the object that `exports` names, which nothing reads.
    first_exports_are_unread: bool,
    names_read_by_own_text: std.array_list.Managed(Atom),
    names_exports_of_file: bool,
    static fn withRoomFor(allocator: std.mem.Allocator, mentions: usize): ExportsSummary! {
        let names = std.array_list.Managed(StoredName).init(allocator);
        errdefer names.deinit();
        if (mentions > 0) { names.ensureTotalCapacity(mentions)?; }
        return ExportsSummary{
            names: names,
            marker: .Absent,
            object_escapes: false,
            module_object_escapes: false,
            replaced_by: null,
            first_exports_are_unread: false,
            names_read_by_own_text: std.array_list.Managed(Atom).init(allocator),
            names_exports_of_file: false,
        };
    }
    static fn ofUnknownText(allocator: std.mem.Allocator): ExportsSummary {
        return ExportsSummary{
            names: std.array_list.Managed(StoredName).init(allocator),
            marker: null,
            object_escapes: true,
            module_object_escapes: true,
            replaced_by: null,
            first_exports_are_unread: false,
            names_read_by_own_text: std.array_list.Managed(Atom).init(allocator),
            names_exports_of_file: false,
        };
    }
    ~init() {
        _.names.deinit();
        _.names_read_by_own_text.deinit();
    }
}

enum Mention: u8 { ExportsName = 0, ModuleExports = 1, AnotherSpelling = 2, }

union(enum) TextNode { Expression: ExprId, Statement: StmtId, }

union(enum) OwnerOfThis { Body: void, Function: FnId, Other: void, }

enum OriginKind: u8 { Store = 0, Literal = 1, Call = 2, }

struct Origin { start: u32, end: u32, kind: OriginKind, }

struct Replacement { node: ExprId, value: ExprId, statement: StmtId, is_whole_statement: bool, }

struct Assignment { assignment: ExprId, value: ExprId, }

pub struct InnerModuleSpec {
    callback: FnId,
    exports_parameter: SymbolId?,
    module_parameter: SymbolId?,
    exposes_first_exports: bool,
    has_module_variable: bool,
}

pub enum CommonJsVar: u8 { Exports = 0, Module = 1, Require = 2, }

pub union(enum) SumBinding { CommonJs: CommonJsVar, Symbol: SymbolId, Arguments: void, Free: void, }

pub enum CodeUnitKind: u8 { File = 0, Other = 1, }

pub enum BinOp: u8 { And = 0, EqEq = 1, NotEq = 2, EqEqEq = 3, NotEqEq = 4, Comma = 5, Other = 6, }

pub enum UnOp: u8 { Not = 0, Typeof = 1, Delete = 2, Other = 3, }

pub enum Chain: u8 { No = 0, Optional = 1, }

pub enum FnKind: u8 { Arrow = 0, Method = 1, Other = 2, }

pub enum PropKind: u8 { Init = 0, Shorthand = 1, Method = 2, Spread = 3, Other = 4, }

pub union(enum) PropKey { Name: Atom, Other: void, }

pub union(enum) MemberKey { Name: Atom, Computed: ExprId, PrivateName: Atom, }

pub struct MemberKeyInfo { object: ExprId, key: MemberKey, }

pub struct ExprSpan { pos: u32, end: u32, }

pub struct StmtSpan { start: u32, end: u32, }

pub struct AssignInfo { has_op: bool, target: ExprId, value: ExprId, }

pub struct BinaryInfo { op: BinOp, left: ExprId, right: ExprId, }

pub struct DotOrIndexInfo { obj: ExprId, chain: Chain, }

pub union(enum) SumExprKind {
    This: void,
    Super: void,
    Ident: void,
    Dot: DotOrIndexInfo,
    Index: DotOrIndexInfo,
    Call: CallId,
    Assign: AssignInfo,
    Binary: BinaryInfo,
    Unary: UnOp,
    CondTest: ExprId,
    Object: []const PropId,
    Fn: FnId,
    YieldOrAwaitOrJsx: void,
    Other: void,
}

pub struct IfStmtInfo { test_expr: ExprId, yes: StmtId, no: StmtId, }

pub union(enum) SumStmtKind {
    Expr: ExprId,
    Return: void,
    Throw: void,
    ExportAssign: ExprId,
    Block: void,
    If: IfStmtInfo,
    Switch: void,
    Other: void,
}

pub union(enum) SumParent {
    None: void,
    File: void,
    Expr: ExprId,
    Stmt: StmtId,
    VarInit: VarDeclId,
    Case: CaseId,
    Prop: PropId,
    PropKey: PropId,
    MethodKey: PropId,
    FnBody: FnId,
    ParamDefault: ParamId,
    PatPropDefault: PropId,
    PatKey: PropId,
    PatElemDefault: u32,
    MemberInit: void,
    EnumInit: void,
    Module: void,
    Other: void,
}

pub union(enum) AssignmentTargetKind { AssignPlain: void, AssignCompound: void, Unary: void, ForInOrOf: void, }

pub union(enum) SumConstant { Boolean: bool, Number: f64, String: Atom, Undefined: void, Null: void, BigInt: void, }

pub enum ModuleObjectOwner: u8 { OwnFile = 0, Other = 1, }

pub enum ModuleObjectUse: u8 { Escaped = 0, HolderEscaped = 1, Object = 2, Other = 3, }

pub struct ModuleObjectMention { owner: ModuleObjectOwner, object_use: ModuleObjectUse, expr: ExprId, }

pub struct PropInfo { kind: PropKind, value: ExprId, }

pub struct FnRecordInfo { kind: FnKind, has_expr_owner: bool, owner_expr: ExprId, has_block_body: bool, block_stmts: []const StmtId, }

pub struct ImportSiteEntry {
    kind: ImportSiteKind,
    fn call(): ExprId? {
        return switch (_.kind) {
            .Require c, .ImportMetaRequire c, .RequireByTestRunner c, .ImportCall c, .ImportByTestRunner c, .RequireResolve c, .ImportMetaResolve c, .GetBuiltinModule c, .MockModule c => c,
            else => null,
        };
    }
}

pub struct IdentBindingEntry { expr: ExprId, binding: SumBinding, }

pub struct ExprParentResult { expr: ExprId, parent: SumParent, }

pub struct SummaryHost {
    ctx: *!?,
    file: FileId,
    has_parsed_source: bool,
    has_with_bodies: bool,
    has_esm_syntax: bool,
    file_uses_arguments: bool,
    redeclares_wrapper_params: bool,
    wrapped_names_super: bool,
    expr_count: u32,
    stmt_count: u32,
    body_stmts: []const StmtId,
    ident_bindings: []const IdentBindingEntry,
    unbound_name_stores: []const ExprId,
    eval_calls: []const ExprId,
    bindings_read_without_expr: []const SumBinding,
    module_object_mentions: []const ModuleObjectMention,
    import_sites: []const ImportSiteEntry,
    wrapped_calls: []const ExprId,
    inline_stars: []const InlineStar,
    is_half_fn: *const fn (*!?, ModuleRef): bool,
    expr_kind_fn: *const fn (*!?, ExprId): SumExprKind,
    expr_span_fn: *const fn (*!?, ExprId): ExprSpan,
    stmt_kind_fn: *const fn (*!?, StmtId): SumStmtKind,
    stmt_span_fn: *const fn (*!?, StmtId): StmtSpan,
    call_callee_fn: *const fn (*!?, CallId): ExprId,
    call_args_fn: *const fn (*!?, CallId): []const ExprId,
    prop_info_fn: *const fn (*!?, PropId): PropInfo,
    runtime_prop_key_fn: *const fn (*!?, PropId): PropKey,
    member_key_fn: *const fn (*!?, ExprId): MemberKeyInfo?,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    type_assertion_operand_fn: *const fn (*!?, ExprId): ExprId?,
    fn_record_fn: *const fn (*!?, FnId): FnRecordInfo,
    fn_returns_fn: *const fn (*!?, FnId): []const StmtId,
    import_equals_stmt_fn: *const fn (*!?, u32): StmtId,
    parent_of_expr_fn: *const fn (*!?, ExprId): SumParent,
    parent_of_stmt_fn: *const fn (*!?, StmtId): SumParent,
    statement_of_expr_fn: *const fn (*!?, ExprId): StmtId?,
    prop_owner_fn: *const fn (*!?, PropId): ExprId,
    var_stmt_fn: *const fn (*!?, VarDeclId): StmtId,
    case_stmt_fn: *const fn (*!?, CaseId): StmtId,
    param_fn_fn: *const fn (*!?, ParamId): FnId,
    pat_prop_parent_fn: *const fn (*!?, PropId): SumParent,
    pat_elem_parent_fn: *const fn (*!?, u32): SumParent,
    scope_of_stmt_fn: *const fn (*!?, StmtId): ScopeId,
    code_unit_fn: *const fn (*!?, ScopeId): CodeUnitKind,
    binding_fn: *const fn (*!?, ExprId): SumBinding,
    binding_initializer_expr_fn: *const fn (*!?, SymbolId): ExprId?,
    is_stable_binding_fn: *const fn (*!?, SymbolId): bool,
    is_evaluated_ident_fn: *const fn (*!?, ExprId): bool,
    is_in_type_query_fn: *const fn (*!?, ExprId): bool,
    get_assignment_target_fn: *const fn (*!?, ExprId): AssignmentTargetKind?,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    is_dead_stmt_fn: *const fn (*!?, StmtId): bool,
    is_truthy_without_effects_fn: *const fn (*!?, ExprId): bool,
    constant_fn: *const fn (*!?, ExprId): SumConstant?,
    atom_bytes_fn: *const fn (*!?, Atom): []const u8,
    is_plain_name_fn: *const fn (*!?, Atom): bool,
    is_stored_with_module_exports_fn: *const fn (*!?, ExprId): bool,
    builtin_of_expr_fn: *const fn (*!?, ExprId): BuiltinId?,
    has_builtin_of_expr_fn: *const fn (*!?, ExprId): bool,
    import_site_of_call_fn: *const fn (*!?, ExprId): usize?,
    always_evaluates_fn: *const fn (*!?, ExprId, ExprId): bool,
    is_operand_of_typeof_fn: *const fn (*!?, ExprId): bool,
    is_this_of_file_fn: *const fn (*!?, ExprId): bool,
    find_end_of_head_fn: *const fn (*!?, ([]const CallId)?, SymbolId?, ([]const StmtId)?): u32,
    find_arguments_of_assign_fn: *const fn (*!?, std.mem.Allocator, ExprId): std.array_list.Managed(ExprId)!std.mem.Allocator.Error,
    find_parts_of_object_fn: *const fn (*!?, std.mem.Allocator, ExprId): std.array_list.Managed(ExprId)!std.mem.Allocator.Error,
    find_literal_exported_under_name_fn: *const fn (*!?, ExprId): ExprId?,
    look_at_call_fn: *const fn (*!?, StmtId, ExprId, *ExportsSummary): bool!std.mem.Allocator.Error,
}

fn lessThanU32(ctx: void, a: u32, b: u32): bool { * = ctx; return a < b; }

fn binarySearchU32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return mid;
        if (slice[mid] < target) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return null;
}

fn containsU32(slice: []const u32, target: u32): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}

pub fn summarizeFile(allocator: std.mem.Allocator, host: *const SummaryHost): ExportsSummary! {
    if (!host.has_parsed_source) { return ExportsSummary.ofUnknownText(allocator); }
    let mentions: usize = 0;
    for (entry of host.ident_bindings) {
        switch (entry.binding) { .CommonJs v => { if (v == .Exports || v == .Module) mentions += 1; }, else => {}, }
    }
    let walk = SummaryWalk.init(allocator, host, null, mentions)?;
    walk.lookAtNamesOfWrapper();
    walk.lookAtModuleObject();
    walk.lookAtExpressions()?;
    return walk.finish();
}

pub fn namesExportsOfInnerModule(host: *const SummaryHost, inner: InnerModuleSpec, expression: ExprId): bool {
    if (sym := identSymbolOf(host, expression)) {
        if (ep := inner.exports_parameter) return ep == sym;
        return false;
    }
    const _mk_opt = host.member_key_fn(host.ctx, expression); if (_mk_opt == null) return false; const mk = _mk_opt.?;
    const obj = host.skip_type_assertions_fn(host.ctx, mk.object);
    const _obj_sym_opt = identSymbolOf(host, obj); if (_obj_sym_opt == null) return false; const obj_sym = _obj_sym_opt.?;
    if (mp := inner.module_parameter) return mp == obj_sym;
    return false;
}

fn identSymbolOf(host: *const SummaryHost, expr: ExprId): SymbolId? {
    const is_ident = switch (host.expr_kind_fn(host.ctx, expr)) {
        .Ident => true,
        else => false,
    };
    if (!is_ident) return null;
    return switch (host.binding_fn(host.ctx, expr)) {
        .Symbol s => s,
        else => null,
    };
}

struct CallbackRange { start: u32, end: u32, }

fn findRangeOfCallback(host: *const SummaryHost, callback: FnId): CallbackRange {
    const rec = host.fn_record_fn(host.ctx, callback);
    if (rec.has_expr_owner) {
        const sp = host.expr_span_fn(host.ctx, rec.owner_expr);
        return CallbackRange{ start: sp.pos, end: sp.end };
    }
    return CallbackRange{ start: 0, end: NONE_ID };
}

struct ParamWalkPair { symbol: SymbolId, walk_idx: u32, }

fn lessThanParamWalkPair(ctx: void, a: ParamWalkPair, b: ParamWalkPair): bool {
    * = ctx;
    if (a.symbol != b.symbol) return a.symbol < b.symbol;
    return a.walk_idx < b.walk_idx;
}

fn binarySearchParamWalk(slice: []const ParamWalkPair, symbol: SymbolId): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].symbol == symbol) return mid;
        if (slice[mid].symbol < symbol) {
            lo = mid + 1;
        } else { hi = mid; }
    }
    return null;
}

pub struct InnerSummaries {
    items: std.array_list.Managed(ExportsSummary),
    static fn init(allocator: std.mem.Allocator): InnerSummaries {
        return InnerSummaries{ items: std.array_list.Managed(ExportsSummary).init(allocator), };
    }
    ~init() {
        for (*s of _.items.items) s.~init();
        _.items.deinit();
    }
}

pub fn summarizeInnerModules(
    allocator: std.mem.Allocator,
    host: *const SummaryHost,
    inner_modules: []const InnerModuleSpec,
): InnerSummaries! {
    let out = InnerSummaries.init(allocator);
    errdefer out.~init();
    if (!host.has_parsed_source) {
        let i: usize = 0;
        while (i < inner_modules.len) : (i += 1) { out.items.append(ExportsSummary.ofUnknownText(allocator))?; }
        return out;
    }
    let loads = std.array_list.Managed(u32).init(allocator);
    defer loads.deinit();
    for (site of host.import_sites) {
        if (call := site.call()) {
            if (!host.is_dead_expr_fn(host.ctx, call)) { loads.append(host.expr_span_fn(host.ctx, call).pos)?; }
        }
    }
    for (call of host.wrapped_calls) {
        if (!host.is_dead_expr_fn(host.ctx, call)) { loads.append(host.expr_span_fn(host.ctx, call).pos)?; }
    }
    std.mem.sort(u32, loads.items, empty_ctx, lessThanU32);
    let ranges = std.array_list.Managed(CallbackRange).init(allocator);
    defer ranges.deinit();
    let parameters = std.array_list.Managed(ParamWalkPair).init(allocator);
    defer parameters.deinit();
    let walks = std.array_list.Managed(SummaryWalk).init(allocator);
    defer {
        for (*w of walks.items) w.~init();
        walks.deinit();
    }
    let idx: u32 = 0;
    for (inner of inner_modules) {
        const range = findRangeOfCallback(host, inner.callback);
        ranges.append(range)?;
        if (ep := inner.exports_parameter) {
            parameters.append(ParamWalkPair{ symbol: ep, walk_idx: idx })?;
        }
        if (mp := inner.module_parameter) {
            parameters.append(ParamWalkPair{ symbol: mp, walk_idx: idx })?;
        }
        let walk = SummaryWalk.init(allocator, host, inner, 0)?;
        let lo: usize = 0;
        let hi: usize = loads.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (loads.items[mid] < range.start) {
                lo = mid + 1;
            } else { hi = mid; }
        }
        if (lo < loads.items.len && loads.items[lo] < range.end) {
            walk.first_load_in_callback = loads.items[lo];
        } else { walk.first_load_in_callback = NONE_ID; }
        if (host.has_with_bodies) { walk.letEverythingEscape(); }
        if (inner.exposes_first_exports) walk.summary.object_escapes = true;
        if (inner.has_module_variable) walk.summary.module_object_escapes = true;
        walks.append(move walk)?;
        idx += 1;
    }
    std.mem.sort(ParamWalkPair, parameters.items, empty_ctx, lessThanParamWalkPair);
    let name: u32 = 0;
    while (name < host.expr_count) : (name += 1) {
        if (!host.is_evaluated_ident_fn(host.ctx, name)) continue;
        switch (host.binding_fn(host.ctx, name)) {
            .Symbol sym => {
                if (at := binarySearchParamWalk(parameters.items, sym)) {
                    const widx = usize(parameters.items[at].walk_idx);
                    walks.items[widx].lookAtParameter(name, sym)?;
                }
            },
            .CommonJs v => {
                if (v == .Exports) {
                    const pos = host.expr_span_fn(host.ctx, name).pos;
                    let lo: usize = 0;
                    let hi: usize = ranges.items.len;
                    while (lo < hi) {
                        const mid = lo + (hi - lo) / 2;
                        if (ranges.items[mid].start <= pos) {
                            lo = mid + 1;
                        } else { hi = mid; }
                    }
                    if (lo > 0 && pos < ranges.items[lo - 1].end) { walks.items[lo - 1].summary.names_exports_of_file = true; }
                }
            },
            .Arguments, .Free => {},
        }
    }
    let wi: usize = 0;
    while (wi < walks.items.len) : (wi += 1) {
        let finished = walks.items[wi].finishInto(allocator)?;
        out.items.append(move finished)?;
    }
    return out;
}

struct NameIndexPair { name: u32, index: u32, }

fn lessThanNameIndexPair(ctx: void, a: NameIndexPair, b: NameIndexPair): bool {
    * = ctx;
    if (a.name != b.name) return a.name < b.name;
    return a.index < b.index;
}

struct PlacedStoredName { may_be_skipped: bool, end: u32, start: u32, index: u32, entry: StoredName, }

fn lessThanPlacedStoredName(ctx: void, a: PlacedStoredName, b: PlacedStoredName): bool {
    * = ctx;
    if (a.may_be_skipped != b.may_be_skipped) return !a.may_be_skipped;
    if (a.end != b.end) return a.end < b.end;
    if (a.start != b.start) return a.start > b.start;
    return a.index < b.index;
}

pub struct SummaryWalk {
    allocator: std.mem.Allocator,
    host: *const SummaryHost,
    inner: InnerModuleSpec?,
    summary: ExportsSummary,
    is_half: bool,
    origins: std.array_list.Managed(Origin),
    replacement: Replacement?,
    replacement_count: u32,
    renames_exports: bool,
    mentions_original_exports: bool,
    understood_calls: std.array_list.Managed(CallId),
    methods_with_super: std.array_list.Managed(FnId),
    first_return_cache: u32?,
    end_of_head_cache: u32?,
    first_load_in_callback: u32,
    static fn init(allocator: std.mem.Allocator, host: *const SummaryHost, inner: InnerModuleSpec?, mentions: usize): SummaryWalk! {
        let mod_ref = ModuleRef{ File: host.file };
        if (inn := inner) {
            mod_ref = ModuleRef{ Inner: InnerModuleRef{ file: host.file, index: inn.callback } };
        }
        let origins = std.array_list.Managed(Origin).init(allocator);
        errdefer origins.deinit();
        if (mentions > 0) origins.ensureTotalCapacity(mentions)?;
        return SummaryWalk{
            allocator: allocator,
            host: host,
            inner: inner,
            summary: ExportsSummary.withRoomFor(allocator, mentions)?,
            is_half: host.is_half_fn(host.ctx, mod_ref),
            origins: origins,
            replacement: null,
            replacement_count: 0,
            renames_exports: false,
            mentions_original_exports: false,
            understood_calls: std.array_list.Managed(CallId).init(allocator),
            methods_with_super: std.array_list.Managed(FnId).init(allocator),
            first_return_cache: null,
            end_of_head_cache: null,
            first_load_in_callback: NONE_ID,
        };
    }
    ~init() {
        _.summary.~init();
        _.origins.deinit();
        _.understood_calls.deinit();
        _.methods_with_super.deinit();
    }
    fn findEndOfHead(understood: ([]const CallId)?, exports_param: SymbolId?): u32 {
        if (inn := _.inner) {
            const rec = _.host.fn_record_fn(_.host.ctx, inn.callback);
            if (rec.has_block_body && !_.summary.names_exports_of_file) {
                return _.host.find_end_of_head_fn(_.host.ctx, understood, exports_param, rec.block_stmts);
            }
            return 0;
        }
        return _.host.find_end_of_head_fn(_.host.ctx, understood, exports_param, null);
    }
    fn endOfHead(*_): u32 {
        if (cached := _.end_of_head_cache) return cached;
        const val = _.findEndOfHead(null, null);
        _.end_of_head_cache = val;
        return val;
    }
    fn firstReturn(*_): u32 {
        if (cached := _.first_return_cache) return cached;
        let min_start: u32 = NONE_ID;
        if (inn := _.inner) {
            const rets = _.host.fn_returns_fn(_.host.ctx, inn.callback);
            for (st of rets) {
                if (!_.host.is_dead_stmt_fn(_.host.ctx, st)) {
                    const s = _.host.stmt_span_fn(_.host.ctx, st).start;
                    if (s < min_start) min_start = s;
                }
            }
            _.first_return_cache = min_start;
            return min_start;
        }
        let st_id: u32 = 0;
        while (st_id < _.host.stmt_count) : (st_id += 1) {
            const is_ret = switch (_.host.stmt_kind_fn(_.host.ctx, st_id)) {
                .Return => true,
                else => false,
            };
            if (!is_ret || _.host.is_dead_stmt_fn(_.host.ctx, st_id)) continue;
            const scope = _.host.scope_of_stmt_fn(_.host.ctx, st_id);
            if (scope != NONE_ID && _.host.code_unit_fn(_.host.ctx, scope) == .File) {
                const s = _.host.stmt_span_fn(_.host.ctx, st_id).start;
                if (s < min_start) min_start = s;
            }
        }
        _.first_return_cache = min_start;
        return min_start;
    }
    fn firstLoad(): u32 {
        if (_.inner != null) return _.first_load_in_callback;
        let min_pos: u32 = NONE_ID;
        for (site of _.host.import_sites) {
            if (call := site.call()) {
                if (!_.host.is_dead_expr_fn(_.host.ctx, call)) {
                    const p = _.host.expr_span_fn(_.host.ctx, call).pos;
                    if (p < min_pos) min_pos = p;
                }
            } else {
                switch (site.kind) {
                    .ImportEquals decl => {
                        const st = _.host.import_equals_stmt_fn(_.host.ctx, decl);
                        const p = _.host.stmt_span_fn(_.host.ctx, st).start;
                        if (p < min_pos) min_pos = p;
                    },
                    else => { min_pos = 0; },
                }
            }
        }
        return min_pos;
    }
    fn parent(expression: ExprId): ExprParentResult {
        let outermost = expression;
        while (true) {
            const p = _.host.parent_of_expr_fn(_.host.ctx, outermost);
            switch (p) {
                .Expr user => {
                    if (user != NONE_ID) {
                        if (op := _.host.type_assertion_operand_fn(_.host.ctx, user)) {
                            if (op == outermost) {
                                outermost = user;
                                continue;
                            }
                        }
                    }
                    return ExprParentResult{ expr: outermost, parent: p };
                },
                else => return ExprParentResult{ expr: outermost, parent: p },
            }
        }
    }
    fn constant(expression: ExprId): SumConstant? {
        const skipped = _.host.skip_type_assertions_fn(_.host.ctx, expression);
        return _.host.constant_fn(_.host.ctx, skipped);
    }
    fn findTruthiness(expression: ExprId): bool? {
        if (_.host.is_truthy_without_effects_fn(_.host.ctx, expression)) return true;
        const _c_opt = _.constant(expression); if (_c_opt == null) return null; const c = _c_opt.?;
        return switch (c) {
            .Boolean flag => flag,
            .Number num => num != 0.0 && !std.math.isNan(num),
            .String text => _.host.atom_bytes_fn(_.host.ctx, text).len > 0,
            .Undefined, .Null => false,
            .BigInt => null,
        };
    }
    fn isUndefined(value_in: ExprId): bool {
        let value = value_in;
        while (true) {
            value = _.host.skip_type_assertions_fn(_.host.ctx, value);
            if (c := _.constant(value)) {
                switch (c) { .Undefined => return true, else => {}, }
            }
            switch (_.host.expr_kind_fn(_.host.ctx, value)) {
                .Assign asg => {
                    if (!asg.has_op) {
                        value = asg.value;
                        continue;
                    }
                    return false;
                },
                else => return false,
            }
        }
    }
    fn canBeVariable(name: Atom): bool { return _.host.is_plain_name_fn(_.host.ctx, name); }
    fn nameOfKey(key: MemberKey): Atom? {
        return switch (key) {
            .Name n => n,
            .Computed comp => {
                const _c_opt = _.constant(comp); if (_c_opt == null) return null; const c = _c_opt.?;
                return switch (c) { .String s => s, else => null, };
            },
            .PrivateName => null,
        };
    }
    fn isEvaluated(expression: ExprId): bool {
        const is_ident = switch (_.host.expr_kind_fn(_.host.ctx, expression)) {
            .Ident => true,
            else => false,
        };
        if (is_ident && !_.host.is_evaluated_ident_fn(_.host.ctx, expression)) return false;
        if (_.host.is_dead_expr_fn(_.host.ctx, expression)) return false;
        const p = _.host.parent_of_expr_fn(_.host.ctx, expression);
        const is_none = switch (p) { .None => true, else => false };
        return !is_none && !_.host.is_in_type_query_fn(_.host.ctx, expression);
    }
    fn isExpressionStatement(expression: ExprId): bool {
        const pr = _.parent(expression);
        return switch (pr.parent) {
            .Stmt st => switch (_.host.stmt_kind_fn(_.host.ctx, st)) {
                .Expr => true,
                else => false,
            },
            else => false,
        };
    }
    fn alwaysEvaluates(user: ExprId, operand: ExprId): bool {
        const suspends = switch (_.host.expr_kind_fn(_.host.ctx, user)) {
            .YieldOrAwaitOrJsx => true,
            else => false,
        };
        return !suspends && _.host.always_evaluates_fn(_.host.ctx, user, operand);
    }
    fn isDecidedArm(conditional: StmtId, arm: StmtId): bool {
        const info = switch (_.host.stmt_kind_fn(_.host.ctx, conditional)) {
            .If i => i,
            else => return false,
        };
        const _tr_opt = _.findTruthiness(info.test_expr); if (_tr_opt == null) return false; const tr = _tr_opt.?;
        return if (tr) arm == info.yes else arm == info.no;
    }
    fn findStatementInEveryRun(*_, expression: ExprId): StmtId? {
        let holder: StmtId = NONE_ID;
        let node = TextNode{ Expression: expression };
        while (true) {
            switch (node) {
                .Expression operand => {
                    const p = _.host.parent_of_expr_fn(_.host.ctx, operand);
                    switch (p) {
                        .Expr user => {
                            if (user == NONE_ID || !_.alwaysEvaluates(user, operand)) return null;
                            node = TextNode{ Expression: user };
                        },
                        .Prop prop, .PropKey prop => {
                            node = TextNode{ Expression: _.host.prop_owner_fn(_.host.ctx, prop) };
                        },
                        .VarInit decl => {
                            node = TextNode{ Statement: _.host.var_stmt_fn(_.host.ctx, decl) };
                        },
                        .Stmt user => {
                            if (user == NONE_ID) return null;
                            const ok = switch (_.host.stmt_kind_fn(_.host.ctx, user)) {
                                .Expr, .Throw, .ExportAssign, .If, .Switch => true,
                                else => false,
                            };
                            if (!ok) return null;
                            node = TextNode{ Statement: user };
                        },
                        else => return null,
                    }
                },
                .Statement st => {
                    if (holder == NONE_ID) holder = st;
                    const sp = _.host.parent_of_stmt_fn(_.host.ctx, st);
                    switch (sp) {
                        .File => {
                            if (_.inner == null) break;
                            return null;
                        },
                        .FnBody func => {
                            if (inn := _.inner) { if (inn.callback == func) break; }
                            return null;
                        },
                        .Stmt user => {
                            if (user == NONE_ID) return null;
                            const is_block = switch (_.host.stmt_kind_fn(_.host.ctx, user)) {
                                .Block => true,
                                else => false,
                            };
                            if (is_block || _.isDecidedArm(user, st)) {
                                node = TextNode{ Statement: user };
                            } else { return null; }
                        },
                        else => return null,
                    }
                },
            }
        }
        const pos = _.host.expr_span_fn(_.host.ctx, expression).pos;
        return if (pos < _.firstReturn()) holder else null;
    }
    fn findAssignment(target_in: ExprId): Assignment? {
        const pr = _.parent(target_in);
        const user = switch (pr.parent) { .Expr u => u, else => return null, };
        if (user == NONE_ID) return null;
        const asg = switch (_.host.expr_kind_fn(_.host.ctx, user)) {
            .Assign a => a,
            else => return null,
        };
        if (!asg.has_op && asg.target == pr.expr && _.host.get_assignment_target_fn(_.host.ctx, user) == null) {
            return Assignment{ assignment: user, value: asg.value };
        }
        return null;
    }
    fn letEverythingEscape(*_) { _.summary.object_escapes = true; _.summary.module_object_escapes = true; }
    fn lookAtNamesOfWrapper(*_) {
        let is_out_of_sight = _.host.file_uses_arguments
            || _.host.redeclares_wrapper_params
            || _.host.has_with_bodies;
        if (!is_out_of_sight) {
            for (call of _.host.eval_calls) {
                if (!_.host.is_dead_expr_fn(_.host.ctx, call)) {
                    is_out_of_sight = true;
                    break;
                }
            }
        }
        for (target of _.host.unbound_name_stores) {
            if (_.host.is_dead_expr_fn(_.host.ctx, target)) continue;
            switch (_.host.binding_fn(_.host.ctx, target)) {
                .CommonJs v => {
                    if (v == .Exports && _.host.is_stored_with_module_exports_fn(_.host.ctx, target)) {
                        _.renames_exports = true;
                    } else { is_out_of_sight = true; }
                },
                else => {},
            }
        }
        for (b of _.host.bindings_read_without_expr) {
            switch (b) { .CommonJs v => { if (v == .Exports || v == .Module) is_out_of_sight = true; }, else => {}, }
        }
        if (is_out_of_sight) { _.letEverythingEscape(); }
    }
    fn isOnlyCompared(expression: ExprId): bool {
        const pr = _.parent(expression);
        return switch (pr.parent) {
            .Expr user => {
                if (user == NONE_ID) return false;
                return switch (_.host.expr_kind_fn(_.host.ctx, user)) {
                    .Binary b => b.op == .EqEq || b.op == .NotEq || b.op == .EqEqEq || b.op == .NotEqEq,
                    else => false,
                };
            },
            else => false,
        };
    }
    fn lookAtModuleObject(*_) {
        for (mention of _.host.module_object_mentions) {
            if (mention.owner != .OwnFile) continue;
            const escapes = switch (mention.object_use) {
                .Escaped, .HolderEscaped => true,
                .Object => !_.isOnlyCompared(mention.expr),
                .Other => false,
            };
            if (escapes) {
                _.letEverythingEscape();
                return;
            }
        }
    }
    fn isModuleVariable(expr_in: ExprId): bool {
        const expr = _.host.skip_type_assertions_fn(_.host.ctx, expr_in);
        const is_ident = switch (_.host.expr_kind_fn(_.host.ctx, expr)) {
            .Ident => true,
            else => false,
        };
        if (!is_ident) return false;
        return switch (_.host.binding_fn(_.host.ctx, expr)) {
            .CommonJs v => v == .Module,
            else => false,
        };
    }
    fn findMention(expression: ExprId): Mention? {
        const ek = _.host.expr_kind_fn(_.host.ctx, expression);
        if (inn := _.inner) {
            if (!namesExportsOfInnerModule(_.host, inn, expression)) return null;
            return switch (ek) { .Ident => Mention.ExportsName, else => Mention.ModuleExports, };
        }
        const is_ident = switch (ek) { .Ident => true, else => false };
        if (is_ident) {
            switch (_.host.binding_fn(_.host.ctx, expression)) {
                .CommonJs v => { if (v == .Exports) return .ExportsName; },
                else => {},
            }
        }
        const bid = _.host.builtin_of_expr_fn(_.host.ctx, expression);
        if (bid == null || bid.? != .ModuleObjectExports) return null;
        return switch (ek) {
            .Dot info, .Index info => {
                if (info.chain == .No && _.isModuleVariable(info.obj)) return .ModuleExports;
                return .AnotherSpelling;
            },
            else => .AnotherSpelling,
        };
    }
    fn lookAtExpressions(*_)! {
        let e: u32 = 0;
        while (e < _.host.expr_count) : (e += 1) {
            switch (_.host.expr_kind_fn(_.host.ctx, e)) {
                .This, .Super => _.lookAtThis(e)?,
                .Ident, .Dot, .Index, .Call => _.lookAtName(e)?,
                .Binary b => { if (b.op == .Comma) _.lookAtName(e)?; },
                else => {},
            }
        }
        for (st of _.host.body_stmts) {
            switch (_.host.stmt_kind_fn(_.host.ctx, st)) {
                .ExportAssign val => {
                    if (!_.host.is_dead_stmt_fn(_.host.ctx, st)) {
                        const found_st = _.findStatementInEveryRun(val);
                        _.replacement_count += 1;
                        _.replacement = Replacement{
                            node: val,
                            value: val,
                            statement: if (found_st != null) found_st.? else NONE_ID,
                            is_whole_statement: true,
                        };
                    }
                },
                else => {},
            }
        }
    }
    fn lookAtParameter(*_, name: ExprId, parameter: SymbolId)! {
        if (!_.isEvaluated(name)) return;
        if (inn := _.inner) {
            if (ep := inn.exports_parameter) {
                if (ep == parameter) {
                    _.lookAtMention(name, .ExportsName)?;
                    return;
                }
            }
        }
        if (_.host.is_operand_of_typeof_fn(_.host.ctx, name)) return;
        const pr = _.parent(name);
        switch (pr.parent) { .Expr member => { if (member != NONE_ID) { _.lookAtMention(member, .ModuleExports)?; return; }
            },
            else => {},
        }
        _.letEverythingEscape();
    }
    fn mayNameSuper(func: FnId): bool {
        if (_.inner != null) {
            const rec = _.host.fn_record_fn(_.host.ctx, func);
            return rec.kind == .Method && _.host.wrapped_names_super;
        }
        return containsU32(_.methods_with_super.items, func);
    }
    fn lookAtName(*_, expression: ExprId)! {
        const mention = _.findMention(expression);
        const is_unknown_module = mention == null
            && _.isModuleVariable(expression)
            && !_.host.has_builtin_of_expr_fn(_.host.ctx, expression);
        if ((mention == null && !is_unknown_module) || !_.isEvaluated(expression)) return;
        if (m := mention) {
            if (m == .AnotherSpelling) {
                _.summary.object_escapes = true;
            } else { _.lookAtMention(expression, m)?; }
        } else { _.letEverythingEscape(); }
    }
    fn findOwnerOfThis(expression: ExprId): OwnerOfThis {
        let node = TextNode{ Expression: expression };
        while (true) {
            let p = switch (node) {
                .Expression e => _.host.parent_of_expr_fn(_.host.ctx, e),
                .Statement s => _.host.parent_of_stmt_fn(_.host.ctx, s),
            };
            switch (p) {
                .PatPropDefault prop, .PatKey prop => p = _.host.pat_prop_parent_fn(_.host.ctx, prop),
                .PatElemDefault elem => p = _.host.pat_elem_parent_fn(_.host.ctx, elem),
                else => {},
            }
            let func: FnId = NONE_ID;
            switch (p) {
                .Expr user => {
                    node = TextNode{ Expression: user };
                    continue;
                },
                .Stmt user => {
                    node = TextNode{ Statement: user };
                    continue;
                },
                .VarInit decl => {
                    node = TextNode{ Statement: _.host.var_stmt_fn(_.host.ctx, decl) };
                    continue;
                },
                .Case c => {
                    node = TextNode{ Statement: _.host.case_stmt_fn(_.host.ctx, c) };
                    continue;
                },
                .Prop prop, .PropKey prop, .MethodKey prop => {
                    node = TextNode{ Expression: _.host.prop_owner_fn(_.host.ctx, prop) };
                    continue;
                },
                .FnBody f => func = f,
                .ParamDefault param => func = _.host.param_fn_fn(_.host.ctx, param),
                .MemberInit, .EnumInit, .Module => return OwnerOfThis{ Other: {} },
                else => return OwnerOfThis{ Body: {} },
            }
            const rec = _.host.fn_record_fn(_.host.ctx, func);
            if (rec.kind == .Arrow) {
                if (rec.has_expr_owner) {
                    node = TextNode{ Expression: rec.owner_expr };
                    continue;
                }
                return OwnerOfThis{ Body: {} };
            }
            return OwnerOfThis{ Function: func };
        }
    }
    fn readsPlainNameOfThis(member_in: ExprId): bool {
        const member = _.host.skip_type_assertions_fn(_.host.ctx, member_in);
        const is_plain = switch (_.host.expr_kind_fn(_.host.ctx, member)) {
            .Dot info, .Index info => info.chain == .No,
            else => false,
        };
        if (!is_plain) return false;
        const _mk_opt = _.host.member_key_fn(_.host.ctx, member); if (_mk_opt == null) return false; const mk = _mk_opt.?;
        const name = switch (mk.key) { .Name n => n, else => return false, };
        const obj = _.host.skip_type_assertions_fn(_.host.ctx, mk.object);
        const is_this = switch (_.host.expr_kind_fn(_.host.ctx, obj)) {
            .This => true,
            else => false,
        };
        return is_this && _.canBeVariable(name);
    }
    fn isInTestOfUntouchedObject(*_, this_expr: ExprId): bool {
        if (!_.host.is_this_of_file_fn(_.host.ctx, this_expr)) return false;
        if (_.host.expr_span_fn(_.host.ctx, this_expr).pos >= _.endOfHead()) return false;
        let pr = _.parent(this_expr);
        switch (pr.parent) {
            .Expr member => {
                if (member != NONE_ID) {
                    if (mk := _.host.member_key_fn(_.host.ctx, member)) {
                        if (mk.object == pr.expr) { pr = _.parent(member); }
                    }
                }
            },
            else => {},
        }
        const test_expr = switch (pr.parent) { .Expr t => t, else => return false, };
        if (test_expr == NONE_ID) return false;
        const bin = switch (_.host.expr_kind_fn(_.host.ctx, test_expr)) {
            .Binary b => b,
            else => return false,
        };
        if (bin.op != .And) return false;
        if (pr.expr != bin.left && pr.expr != bin.right) return false;
        const left_skipped = _.host.skip_type_assertions_fn(_.host.ctx, bin.left);
        const left_is_this = switch (_.host.expr_kind_fn(_.host.ctx, left_skipped)) {
            .This => true,
            else => false,
        };
        return left_is_this && _.readsPlainNameOfThis(bin.right);
    }
    fn lookAtThis(*_, expression: ExprId)! {
        if (!_.isEvaluated(expression)) return;
        const is_super = switch (_.host.expr_kind_fn(_.host.ctx, expression)) {
            .Super => true,
            else => false,
        };
        switch (_.findOwnerOfThis(expression)) {
            .Function func => {
                if (is_super && _.host.fn_record_fn(_.host.ctx, func).has_expr_owner) { _.methods_with_super.append(func)?; }
            },
            .Other => {},
            .Body => {
                if (!_.host.has_esm_syntax && !_.isInTestOfUntouchedObject(expression)) { _.summary.object_escapes = true; }
            },
        }
    }
    fn addInlineStar(*_, star: InlineStar): bool! {
        for (stored of _.summary.names.items) {
            switch (stored) { .AllOf a => { if (a.statement == star.statement) return true; }, else => {}, }
        }
        const _loaded_raw_opt = _.host.binding_initializer_expr_fn(_.host.ctx, star.holder); if (_loaded_raw_opt == null) return false; const loaded_raw = _loaded_raw_opt.?;
        const loaded = _.host.skip_type_assertions_fn(_.host.ctx, loaded_raw);
        const _site_idx_opt = _.host.import_site_of_call_fn(_.host.ctx, loaded); if (_site_idx_opt == null) return false; const site_idx = _site_idx_opt.?;
        if (site_idx >= _.host.import_sites.len) return false;
        const is_req = switch (_.host.import_sites[site_idx].kind) { .Require => true, else => false, };
        if (!is_req) return false;
        const _in_every_opt = _.findStatementInEveryRun(star.call); if (_in_every_opt == null) return false; const in_every = _in_every_opt.?;
        if (in_every != star.statement || !_.host.is_stable_binding_fn(_.host.ctx, star.holder)) return false;
        _.summary.names.append(StoredName{
            AllOf: StoredAllOfData{ statement: in_every, site: u32(site_idx), },
        })?;
        _.noteOriginOfNewNames(star.call, .Call)?;
        return true;
    }
    fn lookAtMention(*_, mention: ExprId, kind: Mention)! {
        if (_.inner == null) {
            const sp = _.host.expr_span_fn(_.host.ctx, mention);
            for (star of _.host.inline_stars) {
                if (star.start <= sp.pos && sp.end <= star.end) {
                    const followed = kind == .ExportsName && _.addInlineStar(star)?;
                    if (kind == .ExportsName) _.mentions_original_exports = true;
                    if (!followed) _.summary.object_escapes = true;
                    return;
                }
            }
        }
        const pr = _.parent(mention);
        if (_.host.get_assignment_target_fn(_.host.ctx, pr.expr) != null) {
            if (kind == .ModuleExports) { _.addReplacement(mention); }
            return;
        }
        if (kind == .ExportsName) _.mentions_original_exports = true;
        let is_followed = false;
        switch (pr.parent) {
            .Expr user => {
                if (user != NONE_ID) { is_followed = _.lookAtUser(pr.expr, user)?; }
            },
            .Stmt user => {
                if (user != NONE_ID) {
                    is_followed = switch (_.host.stmt_kind_fn(_.host.ctx, user)) {
                        .If, .Expr => true,
                        else => false,
                    };
                }
            },
            else => {},
        }
        if (!is_followed) _.summary.object_escapes = true;
    }
    fn lookAtUser(*_, mention: ExprId, user: ExprId): bool! {
        return switch (_.host.expr_kind_fn(_.host.ctx, user)) {
            .Dot info, .Index info => {
                if (info.obj == mention) return _.lookAtAccess(user)?;
                return false;
            },
            .Binary b => {
                if (b.op == .And) return b.left == mention;
                if (b.op == .EqEq || b.op == .NotEq || b.op == .EqEqEq || b.op == .NotEqEq) {
                    const other = if (b.left == mention) b.right else b.left;
                    if (c := _.constant(other)) {
                        return switch (c) { .Undefined, .Null => true, else => false };
                    }
                    return false;
                }
                return false;
            },
            .Unary op => {
                if (op == .Not) return true;
                if (op == .Typeof) return _.constant(user) != null;
                return false;
            },
            .CondTest t => t == mention,
            .Call cid => {
                if (_.host.call_callee_fn(_.host.ctx, cid) != mention) { return _.lookAtCallWithMention(user, cid, mention)?; }
                return false;
            },
            else => false,
        };
    }
    fn lookAtAccess(*_, access: ExprId): bool! {
        const chain = switch (_.host.expr_kind_fn(_.host.ctx, access)) {
            .Dot info, .Index info => info.chain,
            else => return false,
        };
        const _mk_opt = _.host.member_key_fn(_.host.ctx, access); if (_mk_opt == null) return false; const mk = _mk_opt.?;
        const _name_opt = _.nameOfKey(mk.key); if (_name_opt == null) return false; const name = _name_opt.?;
        if (chain != .No || !_.canBeVariable(name)) return false;
        const pr = _.parent(access);
        const target_kind = _.host.get_assignment_target_fn(_.host.ctx, pr.expr);
        if (tk := target_kind) {
            return switch (tk) {
                .AssignPlain => {
                    const _asg_opt = _.findAssignment(access); if (_asg_opt == null) return false; const asg = _asg_opt.?;
                    const st_opt = _.findStatementInEveryRun(asg.assignment);
                    _.summary.names.append(StoredName{
                        Value: StoredValueData{ name: name, statement: if (st_opt != null) st_opt.? else NONE_ID, value: asg.value, },
                    })?;
                    _.noteOriginOfNewNames(asg.assignment, .Store)?;
                    return true;
                },
                .AssignCompound, .Unary, .ForInOrOf => false,
            };
        }
        let is_deleted = false;
        switch (pr.parent) {
            .Expr user => {
                if (user != NONE_ID) {
                    is_deleted = switch (_.host.expr_kind_fn(_.host.ctx, user)) {
                        .Unary op => op == .Delete,
                        else => false,
                    };
                }
            },
            else => {},
        }
        if (!is_deleted && !_.readsUntouchedExports(pr.expr, pr.parent)) { _.summary.names_read_by_own_text.append(name)?; }
        return !is_deleted;
    }
    /// `exports && exports.__exportStar` in front of everything that the body of a module in a wrapper runs.
    fn readsUntouchedExports(access: ExprId, parent_node: SumParent): bool {
        const _inn_opt = _.inner; if (_inn_opt == null) return false; const inn = _inn_opt.?;
        const test_expr = switch (parent_node) { .Expr t => t, else => return false, };
        if (test_expr == NONE_ID) return false;
        const rec = _.host.fn_record_fn(_.host.ctx, inn.callback);
        if (!rec.has_block_body) return false;
        const is_tested = switch (_.host.expr_kind_fn(_.host.ctx, test_expr)) {
            .Binary b => b.op == .And && b.right == access,
            else => false,
        };
        if (!is_tested) return false;
        const _st_opt = _.host.statement_of_expr_fn(_.host.ctx, access); if (_st_opt == null) return false; const st = _st_opt.?;
        const is_in_body = switch (_.host.parent_of_stmt_fn(_.host.ctx, st)) {
            .FnBody f => f == inn.callback,
            else => false,
        };
        if (!is_in_body) return false;
        const end_head = _.host.find_end_of_head_fn(_.host.ctx, null, inn.exports_parameter, rec.block_stmts);
        return _.host.expr_span_fn(_.host.ctx, access).pos < end_head;
    }
    fn noteOriginOfNewNames(*_, node: ExprId, kind: OriginKind)! {
        const sp = _.host.expr_span_fn(_.host.ctx, node);
        const origin = Origin{ start: sp.pos, end: sp.end, kind: kind };
        const target_len = _.summary.names.items.len;
        if (_.origins.items.len > target_len) { _.origins.shrinkRetainingCapacity(target_len); }
        while (_.origins.items.len < target_len) { _.origins.append(origin)?; }
    }
    fn addReplacement(*_, target: ExprId) {
        _.replacement_count += 1;
        const _asg_opt = _.findAssignment(target);
        if (_asg_opt == null) {
            _.summary.object_escapes = true;
            return;
        }
        const asg = _asg_opt.?;
        const st_opt = _.findStatementInEveryRun(asg.assignment);
        _.replacement = Replacement{
            node: asg.assignment,
            value: asg.value,
            statement: if (st_opt != null) st_opt.? else NONE_ID,
            is_whole_statement: _.isExpressionStatement(asg.assignment),
        };
    }
    fn lookAtCallWithMention(*_, node: ExprId, call: CallId, mention: ExprId): bool! {
        const args = _.host.call_args_fn(_.host.ctx, call);
        for (arg of args) {
            if (arg == mention) break;
            const skipped = _.host.skip_type_assertions_fn(_.host.ctx, arg);
            if (m := _.findMention(skipped)) { if (m == .ExportsName || m == .ModuleExports) return true; }
        }
        if (st := _.findStatementInEveryRun(node)) {
            if (_.isExpressionStatement(node)) { return _.askAboutCall(st, node)?; }
        }
        return false;
    }
    fn askAboutCall(*_, statement: StmtId, call: ExprId): bool! {
        const count = _.summary.names.items.len;
        const marker = _.summary.marker;
        if (_.addNamesOfAssignment(statement, call)?) {
            _.noteOriginOfNewNames(call, .Literal)?;
            return true;
        }
        _.summary.names.shrinkRetainingCapacity(count);
        const is_understood = _.host.look_at_call_fn(_.host.ctx, statement, call, &_.summary)?;
        const marker_of_call = _.summary.marker;
        _.summary.marker = marker;
        if (!is_understood) {
            _.summary.names.shrinkRetainingCapacity(count);
            return false;
        }
        const marker_changed = !markerEql(marker_of_call, marker);
        if (marker_changed) {
            const is_true = marker_of_call != null && marker_of_call.? == .Present;
            _.summary.names.insert(count, StoredName{
                Value: StoredValueData{ name: KNOWN_ES_MODULE, statement: if (is_true) statement else NONE_ID, value: NONE_ID, },
            })?;
        }
        _.noteOriginOfNewNames(call, .Call)?;
        switch (_.host.expr_kind_fn(_.host.ctx, call)) {
            .Call cid => _.understood_calls.append(cid)?,
            else => {},
        }
        return true;
    }
    fn siteOfRequire(operand: ExprId): u32? {
        let call = _.host.skip_type_assertions_fn(_.host.ctx, operand);
        const is_ident = switch (_.host.expr_kind_fn(_.host.ctx, call)) {
            .Ident => true,
            else => false,
        };
        if (is_ident) {
            switch (_.host.binding_fn(_.host.ctx, call)) {
                .Symbol holder => {
                    if (_.host.is_stable_binding_fn(_.host.ctx, holder)) {
                        if (loaded := _.host.binding_initializer_expr_fn(_.host.ctx, holder)) {
                            call = _.host.skip_type_assertions_fn(_.host.ctx, loaded);
                        }
                    }
                },
                else => {},
            }
        }
        const _site_idx_opt = _.host.import_site_of_call_fn(_.host.ctx, call); if (_site_idx_opt == null) return null; const site_idx = _site_idx_opt.?;
        if (site_idx >= _.host.import_sites.len) return null;
        return switch (_.host.import_sites[site_idx].kind) { .Require => u32(site_idx), else => null, };
    }
    /// `Object.assign(exports, require("./a"), { own })`
    fn addNamesOfAssignment(*_, statement: StmtId, call: ExprId): bool! {
        let arguments = _.host.find_arguments_of_assign_fn(_.host.ctx, _.allocator, call)?;
        defer arguments.deinit();
        if (arguments.items.len <= 1 || _.is_half || _.inner != null) return false;
        const first_m = _.findMention(arguments.items[0]);
        if (first_m == null) return false;
        if (first_m.? != .ExportsName && first_m.? != .ModuleExports) return false;
        return _.addNamesOfParts(statement, arguments.items[1..])?;
    }
    fn addNamesOfLiteral(*_, replacement: Replacement, literal: ExprId): bool! {
        let parts = _.host.find_parts_of_object_fn(_.host.ctx, _.allocator, literal)?;
        defer parts.deinit();
        const added = _.addNamesOfParts(replacement.statement, parts.items)?;
        if (added) { _.noteOriginOfNewNames(replacement.node, .Literal)?; }
        return added;
    }
    fn addNamesOfParts(*_, statement: StmtId, parts: []const ExprId): bool! {
        let calls = std.array_list.Managed(u32).init(_.allocator);
        defer calls.deinit();
        for (part of parts) {
            const is_obj = switch (_.host.expr_kind_fn(_.host.ctx, part)) {
                .Object => true,
                else => false,
            };
            if (!is_obj) {
                const _site_opt = _.siteOfRequire(part); if (_site_opt == null) return false; const site = _site_opt.?;
                calls.append(site)?;
            }
        }
        for (part of parts) {
            const props = switch (_.host.expr_kind_fn(_.host.ctx, part)) {
                .Object p => p,
                else => continue,
            };
            for (pid of props) {
                const prop = _.host.prop_info_fn(_.host.ctx, pid);
                if (prop.kind == .Spread) {
                    if (_.siteOfRequire(prop.value) == null) return false;
                    continue;
                }
                const needs_literal = switch (_.host.expr_kind_fn(_.host.ctx, prop.value)) {
                    .Fn method => _.mayNameSuper(method),
                    else => false,
                };
                const key_ok = switch (_.host.runtime_prop_key_fn(_.host.ctx, pid)) {
                    .Name n => _.canBeVariable(n),
                    .Other => false,
                };
                const kind_ok = prop.kind == .Init || prop.kind == .Shorthand || prop.kind == .Method;
                if (!key_ok || !kind_ok || needs_literal) return false;
            }
        }
        for (site of calls.items) {
            _.summary.names.append(StoredName{
                AllOf: StoredAllOfData{ statement: statement, site: site },
            })?;
        }
        for (part of parts) {
            const props = switch (_.host.expr_kind_fn(_.host.ctx, part)) {
                .Object p => p,
                else => continue,
            };
            for (pid of props) {
                const prop = _.host.prop_info_fn(_.host.ctx, pid);
                switch (_.host.runtime_prop_key_fn(_.host.ctx, pid)) {
                    .Name name => {
                        _.summary.names.append(StoredName{
                            Value: StoredValueData{ name: name, statement: statement, value: prop.value, },
                        })?;
                    },
                    .Other => {
                        if (site := _.siteOfRequire(prop.value)) {
                            _.summary.names.append(StoredName{
                                AllOf: StoredAllOfData{ statement: statement, site: site },
                            })?;
                        }
                    },
                }
            }
        }
        return true;
    }
    fn finishReplacement(*_)! {
        const _rep_opt = _.replacement; if (_rep_opt == null) return; const rep = _rep_opt.?;
        if (_.replacement_count != 1 || rep.statement == NONE_ID) {
            _.summary.object_escapes = true;
            return;
        }
        const end = _.host.expr_span_fn(_.host.ctx, rep.node).end;
        let all_after = true;
        let i: usize = 0;
        while (i < _.summary.names.items.len && i < _.origins.items.len) : (i += 1) {
            if (_.summary.names.items[i].statement() == NONE_ID || _.origins.items[i].start < end) {
                all_after = false;
                break;
            }
        }
        const uses_only_new = rep.is_whole_statement
            && !_.renames_exports
            && !_.mentions_original_exports
            && all_after;
        let value = _.host.skip_type_assertions_fn(_.host.ctx, rep.value);
        if (lit := _.host.find_literal_exported_under_name_fn(_.host.ctx, value)) { value = lit; }
        let is_spelled_out = false;
        if (uses_only_new) {
            switch (_.host.expr_kind_fn(_.host.ctx, value)) {
                .Object => { is_spelled_out = !_.is_half && _.addNamesOfLiteral(rep, value)?; },
                .Call => {
                    let parts = _.host.find_parts_of_object_fn(_.host.ctx, _.allocator, value)?;
                    const has_parts = parts.items.len > 0;
                    parts.deinit();
                    if (has_parts) {
                        is_spelled_out = !_.is_half && _.addNamesOfLiteral(rep, value)?;
                    } else { is_spelled_out = _.askAboutCall(rep.statement, value)?; }
                },
                else => {},
            }
        }
        if (!is_spelled_out) { _.summary.replaced_by = rep.value; }
    }
    fn checkNamesThatCallsDefine(*_)! {
        let has_call_origin = false;
        for (o of _.origins.items) {
            if (o.kind == .Call) {
                has_call_origin = true;
                break;
            }
        }
        if (!has_call_origin) return;
        let by_name = std.array_list.Managed(NameIndexPair).init(_.allocator);
        defer by_name.deinit();
        let idx: u32 = 0;
        for (entry of _.summary.names.items) {
            if (n := entry.name()) {
                by_name.append(NameIndexPair{ name: n, index: idx })?;
            }
            idx += 1;
        }
        std.mem.sort(NameIndexPair, by_name.items, empty_ctx, lessThanNameIndexPair);
        let is_cleared = std.array_list.Managed(bool).init(_.allocator);
        defer is_cleared.deinit();
        is_cleared.appendNTimes(false, _.summary.names.items.len)?;
        let names_of_getters = std.array_list.Managed(u32).init(_.allocator);
        defer names_of_getters.deinit();
        let is_refused = false;
        let pos: usize = 0;
        while (pos < by_name.items.len) {
            const cur_name = by_name.items[pos].name;
            const start_pos = pos;
            while (pos < by_name.items.len && by_name.items[pos].name == cur_name) : (pos += 1) {}
            const group = by_name.items[start_pos..pos];
            let def_opt: u32? = null;
            for (g of group) {
                if (_.origins.items[usize(g.index)].kind == .Call) {
                    def_opt = g.index;
                    break;
                }
            }
            const _definition_opt = def_opt; if (_definition_opt == null) continue; const definition = _definition_opt.?;
            const is_getter = switch (_.summary.names.items[usize(definition)]) {
                .Getter => true,
                else => false,
            };
            if (is_getter) { names_of_getters.append(cur_name)?; }
            const def_start = _.origins.items[usize(definition)].start;
            for (g of group) {
                if (g.index == definition) continue;
                const origin = _.origins.items[usize(g.index)];
                let is_cleared_before = false;
                if (is_getter && origin.kind == .Store && origin.end <= def_start) {
                    switch (_.summary.names.items[usize(g.index)]) {
                        .Value v => {
                            if (v.statement != NONE_ID && _.isUndefined(v.value)) { is_cleared_before = true; }
                        },
                        else => {},
                    }
                }
                is_cleared.items[usize(g.index)] = is_cleared_before;
                if (!is_cleared_before) is_refused = true;
            }
        }
        for (read_name of _.summary.names_read_by_own_text.items) {
            if (binarySearchU32(names_of_getters.items, read_name) != null) {
                is_refused = true;
                break;
            }
        }
        if (is_refused) {
            _.summary.object_escapes = true;
            return;
        }
        let w: usize = 0;
        let r: usize = 0;
        while (r < _.summary.names.items.len) : (r += 1) {
            if (!is_cleared.items[r]) {
                _.summary.names.items[w] = _.summary.names.items[r];
                if (r < _.origins.items.len) { _.origins.items[w] = _.origins.items[r]; }
                w += 1;
            }
        }
        _.summary.names.shrinkRetainingCapacity(w);
        if (_.origins.items.len > w) { _.origins.shrinkRetainingCapacity(w); }
    }
    fn findCallWithLiteralAround(getter: ExprId): CallId? {
        const prop = switch (_.host.parent_of_expr_fn(_.host.ctx, getter)) {
            .Prop p => p,
            else => return null,
        };
        const owner = _.host.prop_owner_fn(_.host.ctx, prop);
        const pr = _.parent(owner);
        const user = switch (pr.parent) { .Expr u => u, else => return null, };
        if (user == NONE_ID) return null;
        return switch (_.host.expr_kind_fn(_.host.ctx, user)) {
            .Call cid => cid,
            else => null,
        };
    }
    /// Returns the end of the head with its definitions, where the module may be seen half done.
    fn checkNamesVisibleMidEvaluation(*_): u32?! {
        if (!_.is_half) return null;
        let copy_stmt: StmtId? = null;
        if (_.summary.replaced_by == null) {
            if (rep := _.replacement) { if (rep.statement != NONE_ID) copy_stmt = rep.statement; }
        }
        let calls_on_copied = std.array_list.Managed(CallId).init(_.allocator);
        defer calls_on_copied.deinit();
        for (entry of _.summary.names.items) {
            switch (entry) {
                .Getter g => {
                    if (copy_stmt != null && g.statement == copy_stmt.?) {
                        if (cid := _.findCallWithLiteralAround(g.getter)) {
                            if (calls_on_copied.items.len == 0 || calls_on_copied.items[calls_on_copied.items.len - 1] != cid) {
                                calls_on_copied.append(cid)?;
                            }
                        }
                    }
                },
                else => {},
            }
        }
        _.understood_calls.appendSlice(calls_on_copied.items)?;
        std.mem.sort(u32, _.understood_calls.items, empty_ctx, lessThanU32);
        const end_of_head = _.findEndOfHead(_.understood_calls.items, null);
        let is_seen_too_early = false;
        for (entry of _.summary.names.items) {
            switch (entry) {
                .Getter g => {
                    if (g.statement == NONE_ID
                        || ((copy_stmt == null || g.statement != copy_stmt.?)
                            && _.host.stmt_span_fn(_.host.ctx, g.statement).start >= end_of_head))
                    {
                        is_seen_too_early = true;
                        break;
                    }
                },
                .AllOf a => {
                    if (a.statement == NONE_ID
                        || ((copy_stmt == null || a.statement != copy_stmt.?)
                            && _.host.stmt_span_fn(_.host.ctx, a.statement).start >= end_of_head))
                    {
                        is_seen_too_early = true;
                        break;
                    }
                },
                .Value => {},
            }
        }
        const is_copied_too_late = if (copy_stmt != null)
            _.host.stmt_span_fn(_.host.ctx, copy_stmt.?).start > end_of_head
        else
            false;
        if (is_seen_too_early || is_copied_too_late) { _.summary.object_escapes = true; }
        return end_of_head;
    }
    fn sortNames(*_)! {
        let placed = std.array_list.Managed(PlacedStoredName).init(_.allocator);
        defer placed.deinit();
        let i: usize = 0;
        while (i < _.summary.names.items.len && i < _.origins.items.len) : (i += 1) {
            const entry = _.summary.names.items[i];
            const origin = _.origins.items[i];
            placed.append(PlacedStoredName{
                may_be_skipped: entry.statement() == NONE_ID,
                end: origin.end,
                start: origin.start,
                index: u32(i),
                entry: entry,
            })?;
        }
        let sorted = true;
        if (placed.items.len >= 2) {
            let k: usize = 0;
            while (k + 1 < placed.items.len) : (k += 1) {
                if (lessThanPlacedStoredName(empty_ctx, placed.items[k + 1], placed.items[k])) {
                    sorted = false;
                    break;
                }
            }
        }
        if (sorted) return;
        std.mem.sort(PlacedStoredName, placed.items, empty_ctx, lessThanPlacedStoredName);
        let j: usize = 0;
        while (j < placed.items.len) : (j += 1) { _.summary.names.items[j] = placed.items[j].entry; }
    }
    fn isAheadOfEveryLoad(statement: StmtId, end_of_head: u32?): bool {
        const span = _.host.stmt_span_fn(_.host.ctx, statement);
        if (span.end > _.firstLoad()) return false;
        if (eoh := end_of_head) { return span.start <= eoh; }
        return true;
    }
    fn findMarker(end_of_head: u32?): KnownMarker? {
        if (_.summary.object_escapes || _.summary.module_object_escapes || _.summary.replaced_by != null) { return null; }
        let store_count: usize = 0;
        let first_stmt: StmtId = NONE_ID;
        let first_is_true = false;
        let takes_unknown_names = false;
        for (entry of _.summary.names.items) {
            switch (entry) {
                .Value v => {
                    if (v.name == KNOWN_ES_MODULE) {
                        let is_true = false;
                        if (v.value != NONE_ID) {
                            if (c := _.constant(v.value)) {
                                is_true = switch (c) { .Boolean b => b, else => false };
                            }
                        } else { is_true = v.statement != NONE_ID; }
                        if (store_count == 0) {
                            first_stmt = v.statement;
                            first_is_true = is_true;
                        }
                        store_count += 1;
                    }
                },
                .Getter g => {
                    if (g.name == KNOWN_ES_MODULE) {
                        if (store_count == 0) {
                            first_stmt = NONE_ID;
                            first_is_true = false;
                        }
                        store_count += 1;
                    }
                },
                .AllOf => { takes_unknown_names = true; },
            }
        }
        if (store_count == 0) { return if (!takes_unknown_names) KnownMarker.Absent else null; }
        const is_known = store_count == 1
            && first_is_true
            && first_stmt != NONE_ID
            && _.isAheadOfEveryLoad(first_stmt, end_of_head);
        return if (is_known) KnownMarker.Present else null;
    }
    fn finish(move _): ExportsSummary! { return _.finishInto(_.allocator); }
    fn finishInto(*_, allocator: std.mem.Allocator): ExportsSummary! {
        _.finishReplacement()?;
        _.summary.first_exports_are_unread = _.summary.replaced_by != null
            && !_.summary.object_escapes
            && !_.summary.module_object_escapes
            && !_.renames_exports
            && !_.is_half
            && _.summary.names_read_by_own_text.items.len == 0;
        _.checkNamesThatCallsDefine()?;
        const end_of_head = _.checkNamesVisibleMidEvaluation()?;
        _.sortNames()?;
        if (_.summary.module_object_escapes) { _.summary.object_escapes = true; }
        _.summary.marker = _.findMarker(end_of_head);
        let out = ExportsSummary.withRoomFor(allocator, _.summary.names.items.len)?;
        errdefer out.~init();
        out.names.appendSlice(_.summary.names.items)?;
        out.marker = _.summary.marker;
        out.object_escapes = _.summary.object_escapes;
        out.module_object_escapes = _.summary.module_object_escapes;
        out.replaced_by = _.summary.replaced_by;
        out.first_exports_are_unread = _.summary.first_exports_are_unread;
        out.names_read_by_own_text.appendSlice(_.summary.names_read_by_own_text.items)?;
        out.names_exports_of_file = _.summary.names_exports_of_file;
        return out;
    }
}

fn markerEql(a: KnownMarker?, b: KnownMarker?): bool {
    if (a == null && b == null) return true;
    if (a == null || b == null) return false;
    return a.? == b.?;
}
