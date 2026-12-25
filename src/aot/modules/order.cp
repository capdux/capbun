// Source: bun-v1.5.0 src/aot/modules/order.rs | Eco: decouple

import load_proj from "../load/project.cp";
import load_sources from "../load/sources.cp";
import failures_mod from "./failures.cp";
import interop_mod from "./interop.cp";
import spelled_mod from "./spelled_files.cp";
pub const FileId = load_proj.FileId;
pub const SourceKind = load_sources.SourceKind;
pub const ImportSiteKind = failures_mod.ImportSiteKind;
pub const ModuleRef = failures_mod.ModuleRef;
pub const InnerModuleRef = failures_mod.InnerModuleRef;
pub const ImportPhase = interop_mod.ImportPhase;
pub const ModuleKind = interop_mod.ModuleKind;
pub const RequireResult = interop_mod.RequireResult;
pub const Interop = interop_mod.Interop;
pub const TextThatSpellsFile = spelled_mod.TextThatSpellsFile;
pub const Atom = u32;
pub const ExprId = u32;
pub const StmtId = u32;
pub const FnId = u32;
pub const PropId = u32;
pub const VarDeclId = u32;
pub const ParamId = u32;
pub const CallId = u32;
pub const ScopeId = u32;
pub const ImportEqualsId = u32;
pub const NONE_ID: u32 = 0xFFFF_FFFF;
pub const NOBODY: u32 = 0xFFFF_FFFF;
const empty_ctx: void = undefined;
const EMPTY_SITES: [0]PlannedSite = [];
const EMPTY_PAIRS: [0]ModuleRefPair = [];
pub enum SitePosition: u8 {
    InOrder = 0,
    Sometimes = 1,
    Late = 2,
    fn maxWith(other: SitePosition): SitePosition { return if (@intFromEnum(_) >= @intFromEnum(other)) _ else other; }
}
pub union(enum) SiteKey {
    Call: ExprId,
    ImportEquals: ImportEqualsId,
    /// The call makes a function that evaluates the module.
    Request: ExprId,
}
pub struct PlannedSite {
    key: SiteKey,
    referrer: ModuleRef,
    target: ModuleRef,
    position: SitePosition,
    is_proven: bool,
    evaluates: bool,
    start: u32,
}
pub struct ModuleRefPair {
    referrer: ModuleRef,
    target: ModuleRef,
    fn eql(other: ModuleRefPair): bool { return _.referrer.eql(other.referrer) && _.target.eql(other.target); }
}
pub struct InnerModuleEntry {
    file: FileId,
    callback: FnId,
    fn order(other: InnerModuleEntry): std.math.Order {
        if (_.file.raw != other.file.raw) return std.math.order(_.file.raw, other.file.raw);
        return std.math.order(_.callback, other.callback);
    }
}
fn lessThanInnerModuleEntry(ctx: void, a: InnerModuleEntry, b: InnerModuleEntry): bool { * = ctx; return a.order(b) == .lt; }
fn lessThanPlannedSite(ctx: void, a: PlannedSite, b: PlannedSite): bool { * = ctx; return a.start < b.start; }
fn lessThanFileId(ctx: void, a: FileId, b: FileId): bool { * = ctx; return a.raw < b.raw; }
fn lessThanU32(ctx: void, a: u32, b: u32): bool { * = ctx; return a < b; }
pub struct U32Pair { first: u32, second: u32, }
fn lessThanU32Pair(ctx: void, a: U32Pair, b: U32Pair): bool { * = ctx; if (a.first != b.first) return a.first < b.first; return a.second < b.second; }
pub struct TypedImporter { loader_tag: u8, importer: u32, }
fn lessThanTypedImporter(ctx: void, a: TypedImporter, b: TypedImporter): bool {
    * = ctx;
    if (a.loader_tag != b.loader_tag) return a.loader_tag < b.loader_tag;
    return a.importer < b.importer;
}
pub struct FileIdPair { first: FileId, second: FileId, }
fn binarySearchU32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return mid;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn binarySearchFileId(slice: []const FileId, target: FileId): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid].raw == target.raw) return mid;
        if (slice[mid].raw < target.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}
fn containsU32(slice: []const u32, target: u32): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}
fn containsBool(slice: []const bool, target: bool): bool {
    for (v of slice) { if (v == target) return true; }
    return false;
}
struct FileSites {
    sites: std.array_list.Managed(PlannedSite),
    other_loads: std.array_list.Managed(ModuleRefPair),
    required_candidates: std.array_list.Managed(ModuleRefPair),
    requires_by_unknown_name_in_body: bool,
    static fn init(allocator: std.mem.Allocator): FileSites {
        return FileSites{
            sites: std.array_list.Managed(PlannedSite).init(allocator),
            other_loads: std.array_list.Managed(ModuleRefPair).init(allocator),
            required_candidates: std.array_list.Managed(ModuleRefPair).init(allocator),
            requires_by_unknown_name_in_body: false,
        };
    }
    ~init() { _.sites.deinit(); _.other_loads.deinit(); _.required_candidates.deinit(); }
}
pub struct ModuleNumbers {
    file_count: usize,
    inner_modules: std.array_list.Managed(InnerModuleEntry),
    static fn init(allocator: std.mem.Allocator, file_count: usize, raw_inner: []const InnerModuleEntry): ModuleNumbers! {
        let list = std.array_list.Managed(InnerModuleEntry).init(allocator); errdefer list.deinit();
        list.appendSlice(raw_inner)?;
        std.mem.sort(InnerModuleEntry, list.items, empty_ctx, lessThanInnerModuleEntry);
        return ModuleNumbers{ file_count: file_count, inner_modules: list, };
    }
    ~init() { _.inner_modules.deinit(); }
    fn len(): usize { return _.file_count + _.inner_modules.items.len; }
    fn innerModules(): []const InnerModuleEntry { return _.inner_modules.items; }
    fn numberOf(module: ModuleRef): usize? {
        return switch (module) {
            .File f => if (usize(f.raw) < _.file_count) usize(f.raw) else null,
            .Inner inner => {
                const key = InnerModuleEntry{ file: inner.file, callback: inner.index };
                let lo: usize = 0;
                let hi: usize = _.inner_modules.items.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const ord = _.inner_modules.items[mid].order(key);
                    if (ord == .eq) return _.file_count + mid;
                    if (ord == .lt) { lo = mid + 1; } else { hi = mid; }
                }
                return null;
            }, else => null,
        };
    }
}
pub struct PlannedSites {
    allocator: std.mem.Allocator,
    by_file: std.array_list.Managed(std.array_list.Managed(PlannedSite)),
    candidates_by_file: std.array_list.Managed(std.array_list.Managed(ModuleRefPair)),
    static fn init(allocator: std.mem.Allocator, file_count: usize): PlannedSites! {
        let by_file = std.array_list.Managed(std.array_list.Managed(PlannedSite)).init(allocator);
        errdefer { for (*list of by_file.items) list.deinit(); by_file.deinit(); }
        let cands = std.array_list.Managed(std.array_list.Managed(ModuleRefPair)).init(allocator);
        errdefer { for (*list of cands.items) list.deinit(); cands.deinit(); }
        let i: usize = 0;
        while (i < file_count) : (i += 1) {
            by_file.append(std.array_list.Managed(PlannedSite).init(allocator))?;
            cands.append(std.array_list.Managed(ModuleRefPair).init(allocator))?;
        }
        return PlannedSites{ allocator: allocator, by_file: by_file, candidates_by_file: cands, };
    }
    ~init() {
        for (*list of _.by_file.items) list.deinit();
        _.by_file.deinit();
        for (*list of _.candidates_by_file.items) list.deinit();
        _.candidates_by_file.deinit();
    }
    fn of(file: FileId): []const PlannedSite {
        const idx = usize(file.raw);
        if (idx >= _.by_file.items.len) return EMPTY_SITES[0..0];
        return _.by_file.items[idx].items;
    }
    fn candidatesOf(file: FileId): []const ModuleRefPair {
        const idx = usize(file.raw);
        if (idx >= _.candidates_by_file.items.len) return EMPTY_PAIRS[0..0];
        return _.candidates_by_file.items[idx].items;
    }
    fn settle(*_, host: *const SettleHost) {
        const name_opt = host.lookup_atom_fn(host.ctx, "module.exports");
        for (*list of _.by_file.items) {
            for (*site of list.items) { if (site.evaluates && !answersAsTheBuildSays(host, name_opt, site.target)) { site.evaluates = false; } }
        }
        for (*cands of _.candidates_by_file.items) {
            let write_idx: usize = 0;
            let read_idx: usize = 0;
            while (read_idx < cands.items.len) : (read_idx += 1) {
                if (answersAsTheBuildSays(host, name_opt, cands.items[read_idx].target)) {
                    cands.items[write_idx] = cands.items[read_idx];
                    write_idx += 1;
                }
            }
            cands.shrinkRetainingCapacity(write_idx);
        }
    }
}
pub enum ExportResolution: u8 { Found = 0, NotFound = 1, Ambiguous = 2, }
pub struct SettleHost {
    ctx: *!?,
    lookup_atom_fn: *const fn (*!?, []const u8): Atom?,
    interop_fn: *const fn (*!?, ModuleRef): Interop,
    looks_for_forms_first_fn: *const fn (*!?, ModuleRef): bool,
    has_dynamic_names_fn: *const fn (*!?, ModuleRef): bool,
    resolve_in_fn: *const fn (*!?, ModuleRef, Atom): ExportResolution,
}
fn answersAsTheBuildSays(host: *const SettleHost, name_opt: Atom?, target: ModuleRef): bool {
    const interop = host.interop_fn(host.ctx, target);
    return switch (interop.kind) {
        .SourceText => {
            if (interop.require_result != .Namespace) return false;
            if (host.looks_for_forms_first_fn(host.ctx, target)) return false;
            if (host.has_dynamic_names_fn(host.ctx, target)) return false;
            if (name := name_opt) { const res = host.resolve_in_fn(host.ctx, target, name); return res == .NotFound || res == .Ambiguous; }
            return true;
        },
        .CommonJs => !host.looks_for_forms_first_fn(host.ctx, target), else => false,
    };
}
pub struct OrderParts {
    numbers: ModuleNumbers,
    is_code_of_program: std.array_list.Managed(bool),
    is_half: std.array_list.Managed(bool),
    component_of: std.array_list.Managed(u32),
    is_required_at_any_time: std.array_list.Managed(bool),
    is_loaded_by_loader: std.array_list.Managed(bool),
    is_required_during_load: std.array_list.Managed(bool),
    /// CommonJS files that run in a `require()` whose error the program may catch.
    may_fail_in_require: std.array_list.Managed(bool),
    is_importable_during_evaluation: std.array_list.Managed(bool),
    makes_values_at_load: std.array_list.Managed(bool),
    is_imported_as_es_module: std.array_list.Managed(bool),
    prefix_roots: std.array_list.Managed(FileId),
    required_prefix_roots: std.array_list.Managed(FileId),
    texts_that_spell_files: (std.array_list.Managed(TextThatSpellsFile))?,
    static fn withoutSites(allocator: std.mem.Allocator, file_count: usize): OrderParts! {
        const empty_inner: [0]InnerModuleEntry = [];
        let numbers = ModuleNumbers.init(allocator, file_count, empty_inner[0..0])?;
        errdefer numbers.~init();
        let comp = std.array_list.Managed(u32).init(allocator); errdefer comp.deinit();
        let i: u32 = 0;
        while (usize(i) < file_count) : (i += 1) { comp.append(i)?; }
        return OrderParts{
            numbers: numbers,
            is_code_of_program: allocBoolList(allocator, file_count, false)?,
            is_half: allocBoolList(allocator, file_count, false)?,
            component_of: comp,
            is_required_at_any_time: allocBoolList(allocator, file_count, false)?,
            is_loaded_by_loader: allocBoolList(allocator, file_count, false)?,
            is_required_during_load: allocBoolList(allocator, file_count, false)?,
            may_fail_in_require: allocBoolList(allocator, file_count, false)?,
            is_importable_during_evaluation: allocBoolList(allocator, file_count, false)?,
            makes_values_at_load: allocBoolList(allocator, file_count, false)?,
            is_imported_as_es_module: allocBoolList(allocator, file_count, false)?,
            prefix_roots: std.array_list.Managed(FileId).init(allocator),
            required_prefix_roots: std.array_list.Managed(FileId).init(allocator),
            texts_that_spell_files: null,
        };
    }
    ~init() {
        _.numbers.~init();
        _.is_code_of_program.deinit();
        _.is_half.deinit();
        _.component_of.deinit();
        _.is_required_at_any_time.deinit();
        _.is_loaded_by_loader.deinit();
        _.is_required_during_load.deinit();
        _.may_fail_in_require.deinit();
        _.is_importable_during_evaluation.deinit();
        _.makes_values_at_load.deinit();
        _.is_imported_as_es_module.deinit();
        _.prefix_roots.deinit();
        _.required_prefix_roots.deinit();
        if (_.texts_that_spell_files != null) { _.texts_that_spell_files.?.deinit(); }
    }
}
pub struct EvaluationOrder {
    parts: OrderParts,
    is_on_cycle: std.array_list.Managed(bool),
    is_half_at_link: std.array_list.Managed(bool),
    needs_loader: std.array_list.Managed(bool),
    defers_cycles_to_loader: bool,
    ~init() {
        _.parts.~init();
        _.is_on_cycle.deinit();
        _.is_half_at_link.deinit();
        _.needs_loader.deinit();
    }
    fn defersCyclesToLoader(): bool { return _.defers_cycles_to_loader; }
    fn has(set: []const bool, module: ModuleRef): bool {
        if (num := _.parts.numbers.numberOf(module)) { if (num < set.len) return set[num]; }
        return false;
    }
    fn half(module: ModuleRef): bool { return _.has(_.parts.is_half.items, module); }
    fn halfAtLink(module: ModuleRef): bool { return _.has(_.is_half_at_link.items, module); }
    fn isPrefixRoot(file: FileId): bool { return binarySearchFileId(_.parts.prefix_roots.items, file) != null; }
    fn isCodeOfProgram(module: ModuleRef): bool { return _.has(_.parts.is_code_of_program.items, module); }
    fn canEvaluate(interop_kind: ModuleKind, referrer: ModuleRef, target: ModuleRef): bool {
        const is_seen_whole = switch (interop_kind) { .SourceText => !_.has(_.is_on_cycle.items, target), else => true, };
        return _.isCodeOfProgram(referrer) && _.isCodeOfProgram(target) && !_.has(_.needs_loader.items, target)
            && !_.has(_.parts.is_importable_during_evaluation.items, target) && is_seen_whole;
    }
}
fn allocBoolList(allocator: std.mem.Allocator, count: usize, value: bool): std.array_list.Managed(bool)! {
    let list = std.array_list.Managed(bool).init(allocator); errdefer list.deinit();
    list.appendNTimes(value, count)?;
    return list;
}
pub enum InnerModuleKind: u8 { CommonJs = 0, Esm = 1, }
pub struct InnerModuleInfo { callback: FnId, kind: InnerModuleKind, }
pub struct CallInnerPair { call: ExprId, inner: InnerModuleInfo, }
pub union(enum) CodeUnit {
    File: void,
    Function: FnId,
    FieldInitializer: u32,
    fn eql(other: CodeUnit): bool {
        return switch (_) {
            .File => switch (other) { .File => true, else => false },
            .Function a => switch (other) { .Function b => a == b, else => false },
            .FieldInitializer a => switch (other) { .FieldInitializer b => a == b, else => false },
        };
    }
}
pub struct FirstTurnEntry { unit: CodeUnit, start: u32, }
pub enum BinOpKind: u8 {
    And = 0,
    Or = 1,
    Nullish = 2,
    Other = 3,
    fn isChoice(): bool { return _ == .And || _ == .Or || _ == .Nullish; }
}
pub enum ChainKind: u8 { No = 0, Optional = 1, }
pub enum CommonJsVar: u8 { Require = 0, Exports = 1, Module = 2, }
pub union(enum) BindingKind { CommonJs: CommonJsVar, ArgumentsFile: void, Other: void, }
pub union(enum) OrderParent {
    None: void,
    File: void,
    Expr: ExprId,
    Prop: PropId,
    PropKey: PropId,
    MethodKey: PropId,
    VarInit: VarDeclId,
    Stmt: StmtId,
    FnBody: FnId,
    ParamDefault: ParamId,
    Other: void,
}
pub union(enum) OrderExprKind {
    Ident: void,
    Spread: void,
    CondTest: ExprId,
    Binary: struct { op: BinOpKind, left: ExprId },
    Assign: struct { has_op: bool, op: BinOpKind, value: ExprId },
    Index: struct { obj: ExprId, chain: ChainKind },
    CallLike: CallId,
    Call: CallId,
    Other: void,
}
pub struct OrderCallInfo { callee: ExprId, chain: ChainKind, args: []const ExprId, }
pub union(enum) OrderStmtKind {
    Expr: void,
    Return: void,
    Throw: void,
    ExportDefault: void,
    ExportAssign: void,
    Directive: void,
    Block: void,
    Try: void,
    VarUsing: bool,
    IfTest: ExprId,
    SwitchExpr: ExprId,
    ForInExpr: ExprId,
    ForOf: struct { expr: ExprId, is_await: bool },
    Other: void,
}
pub struct ExprBindingPair { expr: ExprId, binding: BindingKind, }
pub struct FileTextHost {
    ctx: *!?,
    file: FileId,
    stmt_count: u32,
    has_inner_modules: bool,
    has_top_level_await: bool,
    has_mapped_arguments_file: bool,
    import_meta_may_be_modified: bool,
    stmt_kind_fn: *const fn (*!?, StmtId): OrderStmtKind,
    stmt_start_fn: *const fn (*!?, StmtId): u32,
    expr_kind_fn: *const fn (*!?, ExprId): OrderExprKind,
    expr_pos_fn: *const fn (*!?, ExprId): u32,
    call_info_fn: *const fn (*!?, CallId): OrderCallInfo,
    skip_type_assertions_fn: *const fn (*!?, ExprId): ExprId,
    has_member_key_fn: *const fn (*!?, ExprId): bool,
    is_dead_stmt_fn: *const fn (*!?, StmtId): bool,
    is_dead_expr_fn: *const fn (*!?, ExprId): bool,
    scope_of_stmt_fn: *const fn (*!?, StmtId): ScopeId,
    code_unit_fn: *const fn (*!?, ScopeId): CodeUnit,
    parent_of_expr_fn: *const fn (*!?, ExprId): OrderParent,
    parent_of_stmt_fn: *const fn (*!?, StmtId): OrderParent,
    prop_owner_fn: *const fn (*!?, PropId): ExprId,
    var_stmt_fn: *const fn (*!?, VarDeclId): StmtId,
    param_fn_fn: *const fn (*!?, ParamId): FnId,
    fn_owner_expr_fn: *const fn (*!?, FnId): ExprId?,
    fn_is_async_or_gen_fn: *const fn (*!?, FnId): bool,
    is_called_only_where_written_fn: *const fn (*!?, FnId): bool,
    has_assignment_target_fn: *const fn (*!?, ExprId): bool,
    has_dynamic_lookup_scope_fn: *const fn (*!?, ExprId): bool,
    binding_fn: *const fn (*!?, ExprId): BindingKind,
    unbound_name_stores: []const ExprId,
    eval_calls: []const ExprId,
    ident_bindings: []const ExprBindingPair,
    of_callback_fn: *const fn (*!?, FileId, FnId): InnerModuleInfo?,
    enclosing_inner_fn: *const fn (*!?, FileId, ExprId): InnerModuleInfo?,
    of_call_inner_fn: *const fn (*!?, FileId, ExprId): InnerModuleInfo?,
    find_module_printed_as_require_fn: *const fn (*!?, ExprId): bool,
    is_own_require_made_fn: *const fn (*!?, ExprId): bool,
    may_call_have_made_base_fn: *const fn (*!?, ExprId): bool,
    import_equals_stmt_fn: *const fn (*!?, ImportEqualsId): StmtId,
}
union(enum) WalkNode { Expression: ExprId, Statement: StmtId, Function: FnId, }
struct BodyLocation { unit: CodeUnit, position: SitePosition, }
struct LocatedSite { referrer: ModuleRef, position: SitePosition, }
struct CalledCacheEntry { func: FnId, value: bool, }
pub struct FileText {
    allocator: std.mem.Allocator,
    host: FileTextHost,
    first_turns_ready: bool,
    first_turns: std.array_list.Managed(FirstTurnEntry),
    may_replace_require_cache: bool?,
    called_only_where_written: std.array_list.Managed(CalledCacheEntry),
    static fn init(allocator: std.mem.Allocator, host: FileTextHost): FileText {
        return FileText{
            allocator: allocator,
            host: host,
            first_turns_ready: false,
            first_turns: std.array_list.Managed(FirstTurnEntry).init(allocator),
            may_replace_require_cache: null,
            called_only_where_written: std.array_list.Managed(CalledCacheEntry).init(allocator),
        };
    }
    ~init() { _.first_turns.deinit(); _.called_only_where_written.deinit(); }
    fn isBody(unit: CodeUnit): bool { return switch (unit) { .File => true, .Function func => _.isCallbackOfInnerModule(func), .FieldInitializer => false, }; }
    fn isCallbackOfInnerModule(func: FnId): bool {
        if (!_.host.has_inner_modules) return false;
        return _.host.of_callback_fn(_.host.ctx, _.host.file, func) != null;
    }
    fn ensureFirstTurns(*_)! {
        if (_.first_turns_ready) return;
        _.first_turns_ready = true;
        let st_id: u32 = 0;
        while (st_id < _.host.stmt_count) : (st_id += 1) {
            const sk = _.host.stmt_kind_fn(_.host.ctx, st_id);
            const is_turn = switch (sk) { .Return => true, .VarUsing has_using => has_using, else => false, };
            if (!is_turn || _.host.is_dead_stmt_fn(_.host.ctx, st_id)) continue;
            const scope = _.host.scope_of_stmt_fn(_.host.ctx, st_id);
            if (scope == NONE_ID) continue;
            const unit = _.host.code_unit_fn(_.host.ctx, scope);
            if (!_.isBody(unit)) continue;
            const start = _.host.stmt_start_fn(_.host.ctx, st_id);
            let updated = false;
            for (*entry of _.first_turns.items) { if (entry.unit.eql(unit)) { if (start < entry.start) entry.start = start; updated = true; break; } }
            if (!updated) { _.first_turns.append(FirstTurnEntry{ unit: unit, start: start })?; }
        }
    }
    fn enclosingModule(expression: ExprId): ModuleRef {
        if (!_.host.has_inner_modules) return ModuleRef{ File: _.host.file };
        if (inner := _.host.enclosing_inner_fn(_.host.ctx, _.host.file, expression)) {
            return ModuleRef{ Inner: InnerModuleRef{ file: _.host.file, index: inner.callback } };
        }
        return ModuleRef{ File: _.host.file };
    }
    fn asCommonJsModule(inner: InnerModuleInfo): ModuleRef? {
        if (inner.kind != .CommonJs) return null;
        return ModuleRef{ Inner: InnerModuleRef{ file: _.host.file, index: inner.callback } };
    }
    fn findInnerCommonJsModuleOfCall(call: ExprId): ModuleRef? {
        if (inner := _.host.of_call_inner_fn(_.host.ctx, _.host.file, call)) { return _.asCommonJsModule(inner); }
        return null;
    }
    fn alwaysEvaluates(parent: ExprId, operand: ExprId): bool {
        const ek = _.host.expr_kind_fn(_.host.ctx, parent);
        return switch (ek) {
            .CondTest test_expr => operand == test_expr,
            .Binary b => !b.op.isChoice() || operand == b.left,
            .Assign a => {
                if (a.has_op) return !a.op.isChoice() || operand != a.value;
                return operand != a.value || !_.host.has_assignment_target_fn(_.host.ctx, parent);
            },
            .Index idx => idx.chain == .No || operand == idx.obj,
            .CallLike cid, .Call cid => {
                const ci = _.host.call_info_fn(_.host.ctx, cid);
                return ci.chain == .No || ci.callee == operand;
            }, else => true,
        };
    }
    fn statementAlwaysEvaluates(statement: StmtId, expression: ExprId): bool {
        const sk = _.host.stmt_kind_fn(_.host.ctx, statement);
        return switch (sk) {
            .Expr, .Return, .Throw, .ExportDefault, .ExportAssign, .Directive => true,
            .IfTest t => t == expression,
            .SwitchExpr e => e == expression,
            .ForInExpr e => e == expression,
            .ForOf fo => fo.expr == expression && !fo.is_await, else => false,
        };
    }
    fn isCalledWhereWritten(*_, func: FnId): bool! {
        if (_.host.fn_is_async_or_gen_fn(_.host.ctx, func)) return false;
        for (entry of _.called_only_where_written.items) { if (entry.func == func) return entry.value; }
        const val = _.host.is_called_only_where_written_fn(_.host.ctx, func);
        _.called_only_where_written.append(CalledCacheEntry{ func: func, value: val })?;
        return val;
    }
    fn findBody(*_, start: WalkNode, goes_past_try: bool): BodyLocation?! {
        let position = SitePosition.InOrder;
        let node = start;
        while (true) {
            switch (node) {
                .Expression child => {
                    const p = _.host.parent_of_expr_fn(_.host.ctx, child);
                    switch (p) {
                        .Expr parent => {
                            if (parent == NONE_ID) return null;
                            if (!_.alwaysEvaluates(parent, child)) { position = .Sometimes; }
                            node = WalkNode{ Expression: parent };
                        },
                        .Prop prop, .PropKey prop, .MethodKey prop => { node = WalkNode{ Expression: _.host.prop_owner_fn(_.host.ctx, prop) }; },
                        .VarInit decl => { node = WalkNode{ Statement: _.host.var_stmt_fn(_.host.ctx, decl) }; },
                        .Stmt st => {
                            if (!_.statementAlwaysEvaluates(st, child)) { position = .Sometimes; }
                            node = WalkNode{ Statement: st };
                        },
                        .FnBody func => { node = WalkNode{ Function: func }; },
                        .ParamDefault param => {
                            position = .Sometimes;
                            node = WalkNode{ Function: _.host.param_fn_fn(_.host.ctx, param) };
                        },
                        .File => return BodyLocation{ unit: CodeUnit{ File: {} }, position: position },
                        .None, .Other => return null,
                    }
                },
                .Statement child => {
                    const p = _.host.parent_of_stmt_fn(_.host.ctx, child);
                    switch (p) {
                        .File => return BodyLocation{ unit: CodeUnit{ File: {} }, position: position },
                        .FnBody func => node = WalkNode{ Function: func },
                        .Stmt parent => {
                            const sk = _.host.stmt_kind_fn(_.host.ctx, parent);
                            switch (sk) {
                                .Block => {},
                                .Try => {
                                    if (!goes_past_try) return null;
                                    position = .Sometimes;
                                }, else => position = .Sometimes,
                            }
                            node = WalkNode{ Statement: parent };
                        }, else => return null,
                    }
                },
                .Function func => {
                    if (_.isCallbackOfInnerModule(func)) { return BodyLocation{ unit: CodeUnit{ Function: func }, position: position }; }
                    const written_opt = _.host.fn_owner_expr_fn(_.host.ctx, func);
                    const _written_opt = written_opt; if (_written_opt == null) return null; const written = _written_opt.?;
                    if (!_.isCalledWhereWritten(func)?) return null;
                    position = .Sometimes;
                    node = WalkNode{ Expression: written };
                },
            }
        }
    }
    fn locate(*_, node: WalkNode, start: u32): LocatedSite! {
        const body_opt = _.findBody(node, false)?;
        if (body_opt == null) {
            const fallback = switch (node) {
                .Expression e => _.enclosingModule(e),
                .Statement, .Function => ModuleRef{ File: _.host.file },
            };
            return LocatedSite{ referrer: fallback, position: .Late };
        }
        const body = body_opt.?;
        const module = switch (body.unit) {
            .Function cb => ModuleRef{ Inner: InnerModuleRef{ file: _.host.file, index: cb } },
            .File, .FieldInitializer => ModuleRef{ File: _.host.file },
        };
        _.ensureFirstTurns()?;
        let first_turn_before = false;
        for (entry of _.first_turns.items) { if (entry.unit.eql(body.unit)) { first_turn_before = entry.start < start; break; } }
        const is_file_unit = switch (body.unit) { .File => true, else => false, };
        const may_be_skipped = first_turn_before || (is_file_unit && _.host.has_top_level_await);
        const pos = if (may_be_skipped) body.position.maxWith(.Sometimes) else body.position;
        return LocatedSite{ referrer: module, position: pos };
    }
    fn mayReplaceRequire(*_): bool {
        if (cached := _.may_replace_require_cache) return cached;
        let replaced = false;
        for (target of _.host.unbound_name_stores) {
            const b = _.host.binding_fn(_.host.ctx, target);
            const is_req = switch (b) { .CommonJs v => v == .Require, else => false, };
            if (is_req && !_.host.is_dead_expr_fn(_.host.ctx, target)) { replaced = true; break; }
        }
        if (!replaced) { for (call of _.host.eval_calls) { if (!_.host.is_dead_expr_fn(_.host.ctx, call)) { replaced = true; break; } } }
        if (!replaced && _.host.has_mapped_arguments_file) {
            for (pair of _.host.ident_bindings) {
                const is_args = switch (pair.binding) { .ArgumentsFile => true, else => false, };
                if (is_args && !_.host.is_dead_expr_fn(_.host.ctx, pair.expr)) { replaced = true; break; }
            }
        }
        _.may_replace_require_cache = replaced;
        return replaced;
    }
    fn isFree(expression: ExprId, variable: CommonJsVar): bool {
        const ek = _.host.expr_kind_fn(_.host.ctx, expression);
        const is_ident = switch (ek) { .Ident => true, else => false, };
        if (!is_ident) return false;
        const b = _.host.binding_fn(_.host.ctx, expression);
        const matches_var = switch (b) { .CommonJs v => v == variable, else => false, };
        return matches_var && !_.host.has_dynamic_lookup_scope_fn(_.host.ctx, expression);
    }
    fn isProvenCall(*_, site: ImportSiteKind, call: ExprId, kind: ModuleKind, runs_tests: bool): bool {
        const ek = _.host.expr_kind_fn(_.host.ctx, call);
        const cid = switch (ek) { .Call id => id, else => return false, };
        const ci = _.host.call_info_fn(_.host.ctx, cid);
        if (ci.chain != .No) return false;
        for (arg of ci.args) {
            const ak = _.host.expr_kind_fn(_.host.ctx, arg);
            switch (ak) { .Spread => return false, else => {}, }
        }
        const callee = _.host.skip_type_assertions_fn(_.host.ctx, ci.callee);
        return switch (site) {
            .ImportMetaRequire => {
                if (kind != .SourceText || _.host.import_meta_may_be_modified) return false;
                return !runs_tests || _.host.has_member_key_fn(_.host.ctx, callee);
            },
            .Require => {
                if (_.isFree(callee, .Require) || _.host.find_module_printed_as_require_fn(_.host.ctx, callee)) { return !_.mayReplaceRequire(); }
                if (_.host.has_member_key_fn(_.host.ctx, callee)) return false;
                return !runs_tests && _.host.is_own_require_made_fn(_.host.ctx, callee) && !_.host.may_call_have_made_base_fn(_.host.ctx, callee);
            }, else => false,
        };
    }
}
pub enum EntryKind: u8 { Main = 0, Additional = 1, LoadedByTestRunner = 2, HostLoadedModule = 3, ImportedModule = 4, Library = 5, }
pub struct OrderEntryPoint { file: FileId, kind: EntryKind, }
pub struct RangeU32 { start: u32, end: u32, }
pub union(enum) OrderScannedSite { Module: ModuleRef, Candidates: RangeU32, AllModules: void, Unresolved: void, Erased: void, }
pub struct OrderRequest { target: ModuleRef, phase: ImportPhase, }
pub struct OrderFileScan {
    interop: Interop,
    sites: []const OrderScannedSite,
    spellings: []const ModuleRef,
    requests: []const OrderRequest,
    candidates: []const ModuleRef,
}
pub struct LeftToLoaderRecord { importer: FileId, loader_tag: u8?, target: FileId, }
pub struct OrderInput {
    ctx: *!?,
    file_count: usize,
    compiled_files: []const FileId,
    inner_modules: []const InnerModuleEntry,
    entry_points: []const OrderEntryPoint,
    entry_point_files: []const FileId,
    written_entry_point_count: usize,
    left_to_loader: []const LeftToLoaderRecord,
    runs_tests: bool,
    runner_starts_entry_points: bool,
    entry_points_run_again: bool,
    runs_code_out_of_sight: bool,
    imports_drain_microtasks: bool,
    is_every_file_found_by_name: bool,
    program_loads_by_unpatterned_name: bool,
    source_kind_fn: *const fn (*!?, FileId): SourceKind,
    scan_of_fn: *const fn (*!?, FileId): OrderFileScan,
    import_sites_fn: *const fn (*!?, FileId): []const ImportSiteKind,
    has_live_tla_fn: *const fn (*!?, FileId): bool,
    is_uncompiled_code_fn: *const fn (*!?, ModuleRef): bool,
    module_behind_fn: *const fn (*!?, ModuleRef): ModuleRef,
    makes_values_at_load_fn: *const fn (*!?, FileId): bool,
    is_imported_as_esm_fn: *const fn (*!?, FileId): bool,
    file_text_host_fn: *const fn (*!?, FileId): FileTextHost,
    wrapped_calls_fn: *const fn (*!?, FileId): []const CallInnerPair,
    wrapped_requests_fn: *const fn (*!?, FileId): []const CallInnerPair,
    wrapped_of_callback_fn: *const fn (*!?, FileId, FnId): InnerModuleInfo?,
    runs_own_code_alone_fn: *const fn (*!?, FileId): bool,
    inner_runs_own_code_alone_fn: *const fn (*!?, FileId, FnId): bool,
    find_texts_that_spell_files_fn: *const fn (*!?, std.mem.Allocator): (std.array_list.Managed(TextThatSpellsFile))?!std.mem.Allocator.Error,
    take_or_list_texts_fn: *const fn (*!?, std.mem.Allocator): (std.array_list.Managed(TextThatSpellsFile))?!std.mem.Allocator.Error,
    list_made_names_fn: *const fn (*!?, std.mem.Allocator, []const TextThatSpellsFile, []const FileId, []const FileId): std.array_list.Managed(FileIdPair)!std.mem.Allocator.Error,
}
fn loadingCall(site: ImportSiteKind): ExprId? { return switch (site) { .ImportCall c => c, .Require c => c, .ImportMetaRequire c => c, else => null, }; }
fn isRequiredForJsx(site: ImportSiteKind, kind: ModuleKind): bool {
    const is_jsx = switch (site) { .JsxRuntime, .JsxPackage => true, else => false, };
    return is_jsx && kind == .CommonJs;
}
fn planFileSites(allocator: std.mem.Allocator, input: *const OrderInput, file: FileId): FileSites! {
    let planned = FileSites.init(allocator);
    errdefer planned.~init();
    const scan = input.scan_of_fn(input.ctx, file);
    const sites = input.import_sites_fn(input.ctx, file);
    const wrapped_calls = input.wrapped_calls_fn(input.ctx, file);
    const wrapped_requests = input.wrapped_requests_fn(input.ctx, file);
    let has_loading_site = false;
    for (sk of sites) {
        const is_imp_eq = switch (sk) { .ImportEquals => true, else => false };
        if (loadingCall(sk) != null || is_imp_eq || isRequiredForJsx(sk, scan.interop.kind)) { has_loading_site = true; break; }
    }
    if (!has_loading_site && wrapped_calls.len == 0 && wrapped_requests.len == 0) { return planned; }
    const host = input.file_text_host_fn(input.ctx, file);
    let text = FileText.init(allocator, host);
    const pair_len = if (sites.len < scan.sites.len) sites.len else scan.sites.len;
    let i: usize = 0;
    while (i < pair_len) : (i += 1) {
        const sk = sites[i];
        const answer = scan.sites[i];
        let target = ModuleRef{ File: file };
        let have_target = false;
        switch (answer) {
            .Module m => { target = m; have_target = true; },
            .Candidates range => {
                if (call := loadingCall(sk)) {
                    const referrer = text.enclosingModule(call);
                    const s = usize(range.start);
                    const e = usize(range.end);
                    const is_imp_call = switch (sk) { .ImportCall => true, else => false };
                    if (s < e && e <= scan.spellings.len) {
                        for (spelled of scan.spellings[s..e]) {
                            const pair = ModuleRefPair{ referrer: referrer, target: spelled };
                            if (!is_imp_call) { planned.required_candidates.append(pair)?; }
                            planned.other_loads.append(pair)?;
                        }
                    }
                }
                continue;
            },
            .AllModules => {
                switch (sk) {
                    .Require call, .ImportMetaRequire call => {
                        if (text.findBody(WalkNode{ Expression: call }, true)? != null) { planned.requires_by_unknown_name_in_body = true; }
                    }, else => {},
                }
                continue;
            },
            .Unresolved, .Erased => continue,
        }
        if (!have_target) continue;
        let key = SiteKey{ Call: 0 };
        let node = WalkNode{ Expression: 0 };
        let start: u32 = 0;
        let is_proven = false;
        let handled = false;
        switch (sk) {
            .Require call, .ImportMetaRequire call => {
                key = SiteKey{ Call: call };
                node = WalkNode{ Expression: call };
                start = text.host.expr_pos_fn(text.host.ctx, call);
                is_proven = text.isProvenCall(sk, call, scan.interop.kind, input.runs_tests);
                handled = true;
            },
            .ImportEquals decl => {
                const st = text.host.import_equals_stmt_fn(text.host.ctx, decl);
                key = SiteKey{ ImportEquals: decl };
                node = WalkNode{ Statement: st };
                start = text.host.stmt_start_fn(text.host.ctx, st);
                is_proven = true;
                handled = true;
            },
            .ImportCall call => {
                planned.other_loads.append(ModuleRefPair{ referrer: text.enclosingModule(call), target: target, })?;
                continue;
            }, else => {
                if (isRequiredForJsx(sk, scan.interop.kind)) {
                    const pair = ModuleRefPair{ referrer: ModuleRef{ File: file }, target: target };
                    planned.required_candidates.append(pair)?;
                    planned.other_loads.append(pair)?;
                }
                continue;
            },
        }
        if (!handled) continue;
        const loc = text.locate(node, start)?;
        const pos = if (is_proven) loc.position else loc.position.maxWith(.Sometimes);
        planned.sites.append(PlannedSite{
            key: key,
            referrer: loc.referrer,
            target: target,
            position: pos,
            is_proven: is_proven,
            evaluates: true,
            start: start,
        })?;
    }
    for (wc of wrapped_calls) {
        const pos_u32 = text.host.expr_pos_fn(text.host.ctx, wc.call);
        const loc = text.locate(WalkNode{ Expression: wc.call }, pos_u32)?;
        planned.sites.append(PlannedSite{
            key: SiteKey{ Call: wc.call },
            referrer: loc.referrer,
            target: ModuleRef{ Inner: InnerModuleRef{ file: file, index: wc.inner.callback } },
            position: loc.position,
            is_proven: true,
            evaluates: true,
            start: pos_u32,
        })?;
    }
    for (wr of wrapped_requests) {
        const pos_u32 = text.host.expr_pos_fn(text.host.ctx, wr.call);
        planned.sites.append(PlannedSite{
            key: SiteKey{ Request: wr.call },
            referrer: text.enclosingModule(wr.call),
            target: ModuleRef{ Inner: InnerModuleRef{ file: file, index: wr.inner.callback } },
            position: .Late,
            is_proven: true,
            evaluates: true,
            start: pos_u32,
        })?;
    }
    std.mem.sort(PlannedSite, planned.sites.items, empty_ctx, lessThanPlannedSite);
    return planned;
}
struct AdjGraph {
    lists: std.array_list.Managed(std.array_list.Managed(u32)),
    static fn init(allocator: std.mem.Allocator, count: usize): AdjGraph! {
        let lists = std.array_list.Managed(std.array_list.Managed(u32)).init(allocator);
        errdefer { for (*l of lists.items) l.deinit(); lists.deinit(); }
        let i: usize = 0;
        while (i < count) : (i += 1) { lists.append(std.array_list.Managed(u32).init(allocator))?; }
        return AdjGraph{ lists: lists };
    }
    ~init() { for (*l of _.lists.items) l.deinit(); _.lists.deinit(); }
    fn len(): usize { return _.lists.items.len; }
    fn addUnique(*_, src: usize, dst: u32)! { if (!containsU32(_.lists.items[src].items, dst)) { _.lists.items[src].append(dst)?; } }
    fn add(*_, src: usize, dst: u32)! { _.lists.items[src].append(dst)?; }
}
struct EdgesAndImporters {
    edges: AdjGraph,
    importers: AdjGraph,
    ~init() { _.edges.~init(); _.importers.~init(); }
}
struct FileSitesEntry {
    file: FileId,
    sites: FileSites,
    ~init() { _.sites.~init(); }
}
fn collectEdges(
    allocator: std.mem.Allocator,
    input: *const OrderInput,
    numbers: *const ModuleNumbers,
    planned: []const FileSitesEntry,
    use_other_loads: bool,
): EdgesAndImporters! {
    let edges = AdjGraph.init(allocator, numbers.len())?;
    errdefer edges.~init();
    let importers = AdjGraph.init(allocator, numbers.len())?;
    errdefer importers.~init();
    for (file of input.compiled_files) {
        const scan = input.scan_of_fn(input.ctx, file);
        const ref_num = numbers.numberOf(ModuleRef{ File: file });
        for (req of scan.requests) {
            const tgt_num = numbers.numberOf(req.target);
            if (r := ref_num) { if (t := tgt_num) { edges.addUnique(r, u32(t))?; } }
            if (t := tgt_num) { importers.add(t, file.raw)?; }
        }
    }
    for (entry of planned) {
        for (site of entry.sites.sites.items) {
            if (r := numbers.numberOf(site.referrer)) { if (t := numbers.numberOf(site.target)) { edges.addUnique(r, u32(t))?; } }
        }
        const extra = if (use_other_loads) entry.sites.other_loads.items else entry.sites.required_candidates.items;
        for (pair of extra) { if (r := numbers.numberOf(pair.referrer)) { if (t := numbers.numberOf(pair.target)) { edges.addUnique(r, u32(t))?; } } }
    }
    return EdgesAndImporters{ edges: edges, importers: importers };
}
struct TarjanStep { node: u32, edge_idx: usize, }
struct CycleResult {
    is_on_cycle: std.array_list.Managed(bool),
    component_of: std.array_list.Managed(u32),
    ~init() { _.is_on_cycle.deinit(); _.component_of.deinit(); }
}
fn computeScc(allocator: std.mem.Allocator, edges: *const AdjGraph): CycleResult! {
    const n = edges.len();
    let index_of = std.array_list.Managed(u32).init(allocator); defer index_of.deinit();
    index_of.appendNTimes(NOBODY, n)?;
    let lowlink = std.array_list.Managed(u32).init(allocator); defer lowlink.deinit();
    lowlink.appendNTimes(0, n)?;
    let on_stack = allocBoolList(allocator, n, false)?; defer on_stack.deinit();
    let comp_of = std.array_list.Managed(u32).init(allocator); errdefer comp_of.deinit();
    comp_of.appendNTimes(0, n)?;
    let comp_sizes = std.array_list.Managed(u32).init(allocator); defer comp_sizes.deinit();
    let tstack = std.array_list.Managed(u32).init(allocator); defer tstack.deinit();
    let cstack = std.array_list.Managed(TarjanStep).init(allocator); defer cstack.deinit();
    let next_idx: u32 = 0;
    let comp_count: u32 = 0;
    let root: usize = 0;
    while (root < n) : (root += 1) {
        if (index_of.items[root] != NOBODY) continue;
        index_of.items[root] = next_idx;
        lowlink.items[root] = next_idx;
        next_idx += 1;
        tstack.append(u32(root))?;
        on_stack.items[root] = true;
        cstack.append(TarjanStep{ node: u32(root), edge_idx: 0 })?;
        while (cstack.items.len > 0) {
            const top = cstack.items.len - 1;
            const v = cstack.items[top].node;
            const e_idx = cstack.items[top].edge_idx;
            const neighbors = edges.lists.items[usize(v)].items;
            if (e_idx < neighbors.len) {
                cstack.items[top].edge_idx = e_idx + 1;
                const w = neighbors[e_idx];
                const wu = usize(w);
                if (wu >= n) continue;
                if (index_of.items[wu] == NOBODY) {
                    index_of.items[wu] = next_idx;
                    lowlink.items[wu] = next_idx;
                    next_idx += 1;
                    tstack.append(w)?;
                    on_stack.items[wu] = true;
                    cstack.append(TarjanStep{ node: w, edge_idx: 0 })?;
                } else if (on_stack.items[wu]) { if (index_of.items[wu] < lowlink.items[usize(v)]) { lowlink.items[usize(v)] = index_of.items[wu]; } }
            } else {
                * = cstack.pop();
                if (lowlink.items[usize(v)] == index_of.items[usize(v)]) {
                    let sz: u32 = 0;
                    while (tstack.items.len > 0) {
                        const w = tstack.pop().?;
                        on_stack.items[usize(w)] = false;
                        comp_of.items[usize(w)] = comp_count;
                        sz += 1;
                        if (w == v) break;
                    }
                    comp_sizes.append(sz)?;
                    comp_count += 1;
                }
                if (cstack.items.len > 0) {
                    const p = cstack.items[cstack.items.len - 1].node;
                    if (lowlink.items[usize(v)] < lowlink.items[usize(p)]) { lowlink.items[usize(p)] = lowlink.items[usize(v)]; }
                }
            }
        }
    }
    let is_on_cycle = allocBoolList(allocator, n, false)?; errdefer is_on_cycle.deinit();
    let node: usize = 0;
    while (node < n) : (node += 1) {
        const cid = usize(comp_of.items[node]);
        if (comp_sizes.items[cid] > 1 || containsU32(edges.lists.items[node].items, u32(node))) { is_on_cycle.items[node] = true; }
    }
    return CycleResult{ is_on_cycle: is_on_cycle, component_of: comp_of };
}
fn findReached(allocator: std.mem.Allocator, edges: *const AdjGraph, seeds: []const u32): std.array_list.Managed(bool)! {
    let is_reached = allocBoolList(allocator, edges.len(), false)?; errdefer is_reached.deinit();
    let pending = std.array_list.Managed(u32).init(allocator); defer pending.deinit();
    pending.appendSlice(seeds)?;
    while (pending.items.len > 0) {
        const m = pending.pop().?;
        const idx = usize(m);
        if (idx >= is_reached.items.len) continue;
        if (!is_reached.items[idx]) { is_reached.items[idx] = true; pending.appendSlice(edges.lists.items[idx].items)?; }
    }
    return is_reached;
}

/// The files in whose evaluation code of others may run, which may find them half-done.
fn findFilesThatLetOthersRun(
    allocator: std.mem.Allocator,
    input: *const OrderInput,
    numbers: *const ModuleNumbers,
    edges: *const AdjGraph,
    is_exposed: []const bool,
): std.array_list.Managed(bool)! {
    let lets_others_run = allocBoolList(allocator, edges.len(), true)?; errdefer lets_others_run.deinit();
    if (input.runs_tests || !containsBool(is_exposed, true)) { return lets_others_run; }
    for (file of input.compiled_files) {
        const idx = usize(file.raw);
        if (idx < is_exposed.len && is_exposed[idx]) { lets_others_run.items[idx] = !input.runs_own_code_alone_fn(input.ctx, file); }
    }
    let idx: usize = 0;
    while (idx < numbers.inner_modules.items.len) : (idx += 1) {
        const num = numbers.file_count + idx;
        if (num < is_exposed.len && is_exposed[num]) {
            const entry = numbers.inner_modules.items[idx];
            if (input.wrapped_of_callback_fn(input.ctx, entry.file, entry.callback) != null) {
                lets_others_run.items[num] = !input.inner_runs_own_code_alone_fn(input.ctx, entry.file, entry.callback);
            }
        }
    }
    let rev = AdjGraph.init(allocator, edges.len())?;
    let imp: usize = 0;
    while (imp < edges.len()) : (imp += 1) { for (tgt of edges.lists.items[imp].items) { if (usize(tgt) < rev.len()) { rev.add(usize(tgt), u32(imp))?; } } }
    let seeds = std.array_list.Managed(u32).init(allocator); defer seeds.deinit();
    let m: usize = 0;
    while (m < lets_others_run.items.len) : (m += 1) { if (lets_others_run.items[m]) { seeds.append(u32(m))?; } }
    lets_others_run.deinit();
    return findReached(allocator, &rev, seeds.items);
}
struct FilesStartedByTestRunner {
    started_behind_first: std.array_list.Managed(u32),
    reached_by_several: std.array_list.Managed(u32),
    static fn find(
        allocator: std.mem.Allocator,
        edges: *const AdjGraph,
        candidates: []const U32Pair,
        started: []const u32,
        move started_behind_first: std.array_list.Managed(u32),
    ): FilesStartedByTestRunner! {
        let first_to_reach = std.array_list.Managed(u32).init(allocator); defer first_to_reach.deinit();
        first_to_reach.appendNTimes(NOBODY, edges.len())?;
        let is_reached_by_several = allocBoolList(allocator, edges.len(), false)?; defer is_reached_by_several.deinit();
        let reached_by_several = std.array_list.Managed(u32).init(allocator); errdefer reached_by_several.deinit();
        let pending = std.array_list.Managed(u32).init(allocator); defer pending.deinit();
        let reached_again = std.array_list.Managed(u32).init(allocator); defer reached_again.deinit();
        let number: u32 = 0;
        for (file of started) {
            pending.append(file)?;
            while (pending.items.len > 0) {
                const mod_id = pending.pop().?;
                const idx = usize(mod_id);
                if (idx >= first_to_reach.items.len) continue;
                const first = first_to_reach.items[idx];
                if (first == NOBODY) {
                    first_to_reach.items[idx] = number;
                    followModuleWithCandidates(edges, candidates, mod_id, &pending)?;
                } else if (first != number) { reached_again.append(mod_id)?; }
            }
            while (reached_again.items.len > 0) {
                const mod_id = reached_again.pop().?;
                const idx = usize(mod_id);
                if (idx >= is_reached_by_several.items.len) continue;
                if (!is_reached_by_several.items[idx]) {
                    is_reached_by_several.items[idx] = true;
                    reached_by_several.append(mod_id)?;
                    followModuleWithCandidates(edges, candidates, mod_id, &reached_again)?;
                }
            }
            number += 1;
        }
        return FilesStartedByTestRunner{ started_behind_first: started_behind_first, reached_by_several: reached_by_several, };
    }
    ~init() { _.started_behind_first.deinit(); _.reached_by_several.deinit(); }
    fn findReachedWith(allocator: std.mem.Allocator, edges: *const AdjGraph, seeds: []const u32): std.array_list.Managed(bool)! {
        let pending = std.array_list.Managed(u32).init(allocator); defer pending.deinit();
        for (m of seeds) { if (binarySearchU32(_.started_behind_first.items, m) == null) { pending.append(m)?; } }
        pending.appendSlice(_.reached_by_several.items)?;
        let reached = findReached(allocator, edges, pending.items)?;
        for (f of _.started_behind_first.items) { if (usize(f) < reached.items.len) { reached.items[usize(f)] = true; } }
        return reached;
    }
}
fn followModuleWithCandidates(
    edges: *const AdjGraph,
    candidates: []const U32Pair,
    module: u32,
    pending: *std.array_list.Managed(u32),
)! {
    pending.appendSlice(edges.lists.items[usize(module)].items)?;
    let lo: usize = 0;
    let hi: usize = candidates.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (candidates[mid].first < module) { lo = mid + 1; } else { hi = mid; }
    }
    let i = lo;
    while (i < candidates.len && candidates[i].first == module) : (i += 1) { pending.append(candidates[i].second)?; }
}
fn findProgramCode(
    allocator: std.mem.Allocator,
    input: *const OrderInput,
    numbers: *const ModuleNumbers,
): std.array_list.Managed(bool)! {
    let is_code = allocBoolList(allocator, numbers.len(), false)?; errdefer is_code.deinit();
    for (file of input.compiled_files) {
        const idx = usize(file.raw);
        if (idx >= is_code.items.len) continue;
        const sk = input.source_kind_fn(input.ctx, file);
        const mk = input.scan_of_fn(input.ctx, file).interop.kind;
        is_code.items[idx] = sk == .Program && (mk == .SourceText || mk == .CommonJs);
    }
    for (ep of input.entry_points) { if (ep.kind == .Library && usize(ep.file.raw) < is_code.items.len) { is_code.items[usize(ep.file.raw)] = false; } }
    for (entry of numbers.inner_modules.items) {
        const num_opt = numbers.numberOf(ModuleRef{ Inner: InnerModuleRef{ file: entry.file, index: entry.callback } });
        if (num := num_opt) { is_code.items[num] = is_code.items[usize(entry.file.raw)]; }
    }
    return is_code;
}
struct LoadsSeenByProgram {
    is_loaded_by_loader: std.array_list.Managed(bool),
    is_required_during_load: std.array_list.Managed(bool),
    may_fail_in_require: std.array_list.Managed(bool),
    is_importable_during_evaluation: std.array_list.Managed(bool),
    static fn init(allocator: std.mem.Allocator, count: usize): LoadsSeenByProgram! {
        return LoadsSeenByProgram{
            is_loaded_by_loader: allocBoolList(allocator, count, false)?,
            is_required_during_load: allocBoolList(allocator, count, false)?,
            may_fail_in_require: allocBoolList(allocator, count, false)?,
            is_importable_during_evaluation: allocBoolList(allocator, count, false)?,
        };
    }
    ~init() {
        _.is_loaded_by_loader.deinit();
        _.is_required_during_load.deinit();
        _.may_fail_in_require.deinit();
        _.is_importable_during_evaluation.deinit();
    }
}
struct ProgramFileKind { file: FileId, kind: ModuleKind, }
fn kindOfProgramModule(input: *const OrderInput, is_code: []const bool, module: ModuleRef): ProgramFileKind? {
    return switch (module) {
        .File f => {
            const idx = usize(f.raw);
            if (idx < is_code.len && is_code[idx]) { return ProgramFileKind{ file: f, kind: input.scan_of_fn(input.ctx, f).interop.kind }; }
            return null;
        }, else => null,
    };
}
fn collectRequiredPairsForFile(
    file: FileId,
    file_sites: *const FileSites,
    found_by_made_names: []const FileIdPair,
    out: *std.array_list.Managed(ModuleRefPair),
)! {
    out.clearRetainingCapacity();
    for (site of file_sites.sites.items) { out.append(ModuleRefPair{ referrer: site.referrer, target: site.target })?; }
    out.appendSlice(file_sites.required_candidates.items)?;
    let lo: usize = 0;
    let hi: usize = found_by_made_names.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (found_by_made_names[mid].first.raw < file.raw) { lo = mid + 1; } else { hi = mid; }
    }
    let i = lo;
    while (i < found_by_made_names.len && found_by_made_names[i].first.raw == file.raw) : (i += 1) {
        out.append(ModuleRefPair{
            referrer: ModuleRef{ File: found_by_made_names[i].first },
            target: ModuleRef{ File: found_by_made_names[i].second },
        })?;
    }
}
fn containsModuleRefPair(slice: []const ModuleRefPair, pair: ModuleRefPair): bool {
    for (item of slice) { if (item.eql(pair)) return true; }
    return false;
}
fn findLoadsSeenByProgram(
    allocator: std.mem.Allocator,
    input: *const OrderInput,
    numbers: *const ModuleNumbers,
    base_edges: *const AdjGraph,
    is_code_of_program: []const bool,
    planned: []const FileSitesEntry,
    found_by_made_names: []const FileIdPair,
): LoadsSeenByProgram! {
    const count = is_code_of_program.len;
    let seen = LoadsSeenByProgram.init(allocator, count)?;
    errdefer seen.~init();
    let imports = std.array_list.Managed(FileIdPair).init(allocator); defer imports.deinit();
    for (file of input.compiled_files) {
        const _known_opt = kindOfProgramModule(input, is_code_of_program, ModuleRef{ File: file }); if (_known_opt == null) continue; const known = _known_opt.?;
        if (known.kind != .SourceText) continue;
        const scan = input.scan_of_fn(input.ctx, file);
        for (req of scan.requests) {
            if (tgt := kindOfProgramModule(input, is_code_of_program, req.target)) {
                if (tgt.kind == .CommonJs) { imports.append(FileIdPair{ first: file, second: tgt.file })?; }
            }
        }
    }
    for (entry of planned) {
        if (input.scan_of_fn(input.ctx, entry.file).interop.kind == .CommonJs) {
            for (ld of entry.sites.other_loads.items) {
                if (ld.target.eql(ModuleRef{ File: entry.file })) { seen.is_importable_during_evaluation.items[usize(entry.file.raw)] = true; break; }
            }
        }
    }
    if (imports.items.len == 0) return seen;
    let ext_edges = AdjGraph.init(allocator, base_edges.len())?;
    let i: usize = 0;
    while (i < base_edges.len()) : (i += 1) { ext_edges.lists.items[i].appendSlice(base_edges.lists.items[i].items)?; }
    for (pair of found_by_made_names) { if (usize(pair.first.raw) < ext_edges.len()) { ext_edges.add(usize(pair.first.raw), pair.second.raw)?; } }
    let imported_seeds = std.array_list.Managed(u32).init(allocator); defer imported_seeds.deinit();
    for (imp of imports.items) { imported_seeds.append(imp.second.raw)?; }
    let runs_during_load = findReached(allocator, &ext_edges, imported_seeds.items)?;
    defer runs_during_load.deinit();
    let caught_seeds = std.array_list.Managed(u32).init(allocator); defer caught_seeds.deinit();
    for (entry of planned) {
        for (site of entry.sites.sites.items) {
            if (site.position == .Late) { if (tgt := kindOfProgramModule(input, is_code_of_program, site.target)) { caught_seeds.append(tgt.file.raw)?; } }
        }
        for (cand of entry.sites.required_candidates.items) {
            if (tgt := kindOfProgramModule(input, is_code_of_program, cand.target)) { caught_seeds.append(tgt.file.raw)?; }
        }
    }
    let runs_if_caught = findReached(allocator, &ext_edges, caught_seeds.items)?;
    defer runs_if_caught.deinit();
    for (imp of imports.items) { seen.may_fail_in_require.items[usize(imp.second.raw)] = runs_if_caught.items[usize(imp.second.raw)]; }
    let has_scc = false;
    let component_of = std.array_list.Managed(u32).init(allocator); defer component_of.deinit();
    let components_that_lead_back = std.array_list.Managed(u32).init(allocator); defer components_that_lead_back.deinit();
    let components_imported_back = std.array_list.Managed(u32).init(allocator); defer components_imported_back.deinit();
    let files_imported_back = std.array_list.Managed(FileId).init(allocator); defer files_imported_back.deinit();
    let req_buf = std.array_list.Managed(ModuleRefPair).init(allocator); defer req_buf.deinit();
    for (entry of planned) {
        const file_kind = input.scan_of_fn(input.ctx, entry.file).interop.kind;
        if (file_kind == .CommonJs) {
            for (ld of entry.sites.other_loads.items) {
                const _tgt_opt = kindOfProgramModule(input, is_code_of_program, ld.target); if (_tgt_opt == null) continue; const tgt = _tgt_opt.?;
                if (tgt.kind != .SourceText && tgt.kind != .CommonJs) continue;
                const _ref_num_opt = numbers.numberOf(ld.referrer); if (_ref_num_opt == null) continue; const ref_num = _ref_num_opt.?;
                if (!runs_during_load.items[ref_num]) continue;
                if (!has_scc) { let scc = computeScc(allocator, &ext_edges)?; component_of.appendSlice(scc.component_of.items)?; has_scc = true; }
                if (component_of.items[ref_num] != component_of.items[usize(tgt.file.raw)]) continue;
                if (tgt.kind == .SourceText) { components_imported_back.append(component_of.items[ref_num])?; continue; }
                if (!containsModuleRefPair(entry.sites.required_candidates.items, ld)) { files_imported_back.append(tgt.file)?; }
            }
        }
        collectRequiredPairsForFile(entry.file, &entry.sites, found_by_made_names, &req_buf)?;
        for (pair of req_buf.items) {
            const _tgt_opt = kindOfProgramModule(input, is_code_of_program, pair.target); if (_tgt_opt == null) continue; const tgt = _tgt_opt.?;
            if (tgt.kind != .SourceText) continue;
            const _ref_num_opt = numbers.numberOf(pair.referrer); if (_ref_num_opt == null) continue; const ref_num = _ref_num_opt.?;
            if (!runs_during_load.items[ref_num]) continue;
            seen.is_required_during_load.items[usize(tgt.file.raw)] = true;
            if (file_kind != .CommonJs) continue;
            if (!has_scc) { let scc = computeScc(allocator, &ext_edges)?; component_of.appendSlice(scc.component_of.items)?; has_scc = true; }
            if (component_of.items[ref_num] == component_of.items[usize(tgt.file.raw)]) { components_that_lead_back.append(component_of.items[ref_num])?; }
        }
    }
    if (!has_scc) return seen;
    for (imp of imports.items) {
        const f_comp = component_of.items[usize(imp.second.raw)];
        if (containsU32(components_imported_back.items, f_comp) && component_of.items[usize(imp.first.raw)] == f_comp) {
            seen.is_importable_during_evaluation.items[usize(imp.second.raw)] = true;
        }
    }
    for (file of files_imported_back.items) { seen.is_importable_during_evaluation.items[usize(file.raw)] = true; }
    if (components_that_lead_back.items.len == 0) return seen;
    let askers = AdjGraph.init(allocator, count)?;
    for (file of input.compiled_files) {
        const scan = input.scan_of_fn(input.ctx, file);
        const ref_num = numbers.numberOf(ModuleRef{ File: file });
        for (req of scan.requests) { if (r := ref_num) { if (t := numbers.numberOf(req.target)) { askers.add(t, u32(r))?; } } }
    }
    for (entry of planned) {
        collectRequiredPairsForFile(entry.file, &entry.sites, found_by_made_names, &req_buf)?;
        for (pair of req_buf.items) { if (r := numbers.numberOf(pair.referrer)) { if (t := numbers.numberOf(pair.target)) { askers.add(t, u32(r))?; } } }
    }
    let cycle_seeds = std.array_list.Managed(u32).init(allocator); defer cycle_seeds.deinit();
    let m: usize = 0;
    while (m < count) : (m += 1) { if (containsU32(components_that_lead_back.items, component_of.items[m])) { cycle_seeds.append(u32(m))?; } }
    let comes_to_cycle = findReached(allocator, &askers, cycle_seeds.items)?;
    defer comes_to_cycle.deinit();
    for (file of input.compiled_files) {
        if (kindOfProgramModule(input, is_code_of_program, ModuleRef{ File: file }) != null) {
            seen.is_loaded_by_loader.items[usize(file.raw)] = comes_to_cycle.items[usize(file.raw)];
        }
    }
    for (imp of imports.items) {
        const f_comp = component_of.items[usize(imp.second.raw)];
        if (containsU32(components_that_lead_back.items, f_comp) && component_of.items[usize(imp.first.raw)] == f_comp) {
            seen.is_importable_during_evaluation.items[usize(imp.second.raw)] = true;
        }
    }
    return seen;
}

/// The files whose loads come to statements that ask for a data file under several types.
fn findMultipleTypeImporters(allocator: std.mem.Allocator, input: *const OrderInput): (std.array_list.Managed(bool))?! {
    const count = input.file_count;
    let typed = std.array_list.Managed(std.array_list.Managed(TypedImporter)).init(allocator);
    defer { for (*l of typed.items) l.deinit(); typed.deinit(); }
    let i: usize = 0;
    while (i < count) : (i += 1) { typed.append(std.array_list.Managed(TypedImporter).init(allocator))?; }
    for (rec of input.left_to_loader) {
        if (tag := rec.loader_tag) {
            const idx = usize(rec.target.raw);
            if (idx < count) { typed.items[idx].append(TypedImporter{ loader_tag: tag, importer: rec.importer.raw })?; }
        }
    }
    let any_multi = false;
    for (*stmts of typed.items) {
        if (stmts.items.len < 2) { stmts.clearRetainingCapacity(); continue; }
        const first_tag = stmts.items[0].loader_tag;
        let differs = false;
        for (it of stmts.items) { if (it.loader_tag != first_tag) { differs = true; break; } }
        if (!differs) { stmts.clearRetainingCapacity(); } else { any_multi = true; }
    }
    if (!any_multi) return null;
    let loaders = AdjGraph.init(allocator, count)?;
    for (loader of input.compiled_files) {
        const scan = input.scan_of_fn(input.ctx, loader);
        for (req of scan.requests) { addLoaderEdge(&loaders, input, req.target, loader.raw)?; }
        for (site of scan.sites) { switch (site) { .Module m => addLoaderEdge(&loaders, input, m, loader.raw)?, else => {}, } }
        for (cand of scan.candidates) { addLoaderEdge(&loaders, input, cand, loader.raw)?; }
    }
    let reaches_several = allocBoolList(allocator, count, false)?; errdefer reaches_several.deinit();
    let chunk_seeds = std.array_list.Managed(u32).init(allocator); defer chunk_seeds.deinit();
    let reaches_one = allocBoolList(allocator, count, false)?; defer reaches_one.deinit();
    for (*stmts of typed.items) {
        if (stmts.items.len == 0) continue;
        std.mem.sort(TypedImporter, stmts.items, empty_ctx, lessThanTypedImporter);
        for (*flag of reaches_one.items) flag.* = false;
        let pos: usize = 0;
        while (pos < stmts.items.len) {
            const cur_tag = stmts.items[pos].loader_tag;
            chunk_seeds.clearRetainingCapacity();
            while (pos < stmts.items.len && stmts.items[pos].loader_tag == cur_tag) : (pos += 1) { chunk_seeds.append(stmts.items[pos].importer)?; }
            let comes = findReached(allocator, &loaders, chunk_seeds.items)?;
            defer comes.deinit();
            let m: usize = 0;
            while (m < count) : (m += 1) {
                if (comes.items[m]) {
                    if (reaches_one.items[m]) { reaches_several.items[m] = true; }
                    reaches_one.items[m] = true;
                }
            }
        }
    }
    return reaches_several;
}
fn addLoaderEdge(loaders: *AdjGraph, input: *const OrderInput, loaded: ModuleRef, loader: u32)! {
    const behind = input.module_behind_fn(input.ctx, loaded);
    switch (behind) { .File f, .Facade f => { if (usize(f.raw) < loaders.len()) { loaders.add(usize(f.raw), loader)?; } }, else => {}, }
}
fn findPrefixRoots(
    allocator: std.mem.Allocator,
    input: *const OrderInput,
    is_code_of_program: []const bool,
    planned: []const FileSitesEntry,
): std.array_list.Managed(FileId)! {
    let roots = std.array_list.Managed(FileId).init(allocator); errdefer roots.deinit();
    for (ep of input.entry_points) { maybePushPrefixRoot(input, is_code_of_program, ModuleRef{ File: ep.file }, &roots)?; }
    for (entry of planned) {
        for (site of entry.sites.sites.items) { maybePushPrefixRoot(input, is_code_of_program, site.target, &roots)?; }
        for (ld of entry.sites.other_loads.items) { maybePushPrefixRoot(input, is_code_of_program, ld.target, &roots)?; }
    }
    for (rec of input.left_to_loader) { maybePushPrefixRoot(input, is_code_of_program, ModuleRef{ File: rec.target }, &roots)?; }
    std.mem.sort(FileId, roots.items, empty_ctx, lessThanFileId);
    let w: usize = 0;
    let r: usize = 0;
    while (r < roots.items.len) : (r += 1) { if (w == 0 || roots.items[w - 1].raw != roots.items[r].raw) { roots.items[w] = roots.items[r]; w += 1; } }
    roots.shrinkRetainingCapacity(w);
    return roots;
}
fn maybePushPrefixRoot(
    input: *const OrderInput,
    is_code_of_program: []const bool,
    module: ModuleRef,
    out: *std.array_list.Managed(FileId),
)! {
    switch (module) {
        .File f => {
            const idx = usize(f.raw);
            if (idx < is_code_of_program.len && is_code_of_program[idx]) { if (input.scan_of_fn(input.ctx, f).interop.kind == .SourceText) { out.append(f)?; } }
        }, else => {},
    }
}
pub struct ComputedOrder {
    order: EvaluationOrder,
    sites: PlannedSites,
    ~init() { _.order.~init(); _.sites.~init(); }
}
pub fn computeOrder(allocator: std.mem.Allocator, input: *const OrderInput): ComputedOrder! {
    const file_count = input.file_count;
    let numbers = ModuleNumbers.init(allocator, file_count, input.inner_modules)?;
    errdefer numbers.~init();
    let planned = std.array_list.Managed(FileSitesEntry).init(allocator);
    defer { for (*entry of planned.items) entry.~init(); planned.deinit(); }
    for (file of input.compiled_files) {
        let fs = planFileSites(allocator, input, file)?;
        planned.append(FileSitesEntry{ file: file, sites: move fs })?;
    }
    let graph = collectEdges(allocator, input, &numbers, planned.items, true)?;
    let is_code_of_program = findProgramCode(allocator, input, &numbers)?;
    errdefer is_code_of_program.deinit();
    let needs_loader_seeds = std.array_list.Managed(u32).init(allocator); defer needs_loader_seeds.deinit();
    for (file of input.compiled_files) {
        const scan = input.scan_of_fn(input.ctx, file);
        let needs = scan.interop.kind == .SourceText && input.has_live_tla_fn(input.ctx, file);
        if (!needs) { for (req of scan.requests) { if (req.phase == .Defer || input.is_uncompiled_code_fn(input.ctx, req.target)) { needs = true; break; } } }
        if (needs) { needs_loader_seeds.append(file.raw)?; }
    }
    let needs_loader = findReached(allocator, &graph.importers, needs_loader_seeds.items)?;
    errdefer needs_loader.deinit();
    let texts_that_spell_files = input.find_texts_that_spell_files_fn(input.ctx, allocator)?;
    errdefer { if (texts_that_spell_files != null) { texts_that_spell_files.?.deinit(); } }
    const empty_texts: [0]TextThatSpellsFile = [];
    const spelled_slice: []const TextThatSpellsFile = if (texts_that_spell_files != null)
        texts_that_spell_files.?.items
    else
        empty_texts[0..0];
    let loaded_by_name_files = std.array_list.Managed(FileId).init(allocator); defer loaded_by_name_files.deinit();
    for (ep of input.entry_points) { if (ep.kind != .Main && ep.kind != .Library) { loaded_by_name_files.append(ep.file)?; } }
    for (t of spelled_slice) { loaded_by_name_files.append(t.spelled)?; }
    if (input.is_every_file_found_by_name) {
        for (file of input.compiled_files) { if (is_code_of_program.items[usize(file.raw)]) { loaded_by_name_files.append(file)?; } }
    }
    let es_modules_found_by_name = std.array_list.Managed(FileId).init(allocator); defer es_modules_found_by_name.deinit();
    for (file of loaded_by_name_files.items) {
        const idx = usize(file.raw);
        if (idx < is_code_of_program.items.len && is_code_of_program.items[idx] && input.scan_of_fn(input.ctx, file).interop.kind == .SourceText)
        { es_modules_found_by_name.append(file)?; }
    }
    const runner_starts_each_once = input.runner_starts_entry_points && !input.entry_points_run_again;
    let found_by_load = std.array_list.Managed(u32).init(allocator); defer found_by_load.deinit();
    if (input.written_entry_point_count < input.entry_point_files.len) {
        let i = input.written_entry_point_count;
        while (i < input.entry_point_files.len) : (i += 1) { found_by_load.append(input.entry_point_files[i].raw)?; }
    }
    std.mem.sort(u32, found_by_load.items, empty_ctx, lessThanU32);
    let started_behind_first = std.array_list.Managed(u32).init(allocator); errdefer started_behind_first.deinit();
    let started = std.array_list.Managed(u32).init(allocator); defer started.deinit();
    for (ep of input.entry_points) {
        const is_started = switch (ep.kind) {
            .Main => true,
            .Additional => runner_starts_each_once && binarySearchU32(found_by_load.items, ep.file.raw) == null,
            .LoadedByTestRunner, .HostLoadedModule, .ImportedModule, .Library => false,
        };
        if (!is_started) continue;
        started.append(ep.file.raw)?;
        if (ep.kind == .Additional && !input.is_every_file_found_by_name) {
            let is_spelled = false;
            for (t of spelled_slice) { if (t.spelled.raw == ep.file.raw) { is_spelled = true; break; } }
            if (!is_spelled) { started_behind_first.append(ep.file.raw)?; }
        }
    }
    std.mem.sort(u32, started_behind_first.items, empty_ctx, lessThanU32);
    let cand_pairs = std.array_list.Managed(U32Pair).init(allocator); defer cand_pairs.deinit();
    for (entry of planned.items) {
        for (c of entry.sites.required_candidates.items) {
            if (r := numbers.numberOf(c.referrer)) { if (t := numbers.numberOf(c.target)) { cand_pairs.append(U32Pair{ first: u32(r), second: u32(t) })?; } }
        }
    }
    std.mem.sort(U32Pair, cand_pairs.items, empty_ctx, lessThanU32Pair);
    let started_by_runner = FilesStartedByTestRunner.find(allocator, &graph.edges, cand_pairs.items, started.items, move started_behind_first)?;
    let required_at_once = std.array_list.Managed(u32).init(allocator); defer required_at_once.deinit();
    let linked_late = std.array_list.Managed(u32).init(allocator); defer linked_late.deinit();
    let late_targets = std.array_list.Managed(u32).init(allocator); defer late_targets.deinit();
    for (entry of planned.items) {
        for (site of entry.sites.sites.items) {
            if (site.position == .Late) { if (num := numbers.numberOf(site.target)) { required_at_once.append(u32(num))?; late_targets.append(u32(num))?; } }
        }
        for (c of entry.sites.required_candidates.items) { if (num := numbers.numberOf(c.target)) { required_at_once.append(u32(num))?; } }
        for (ld of entry.sites.other_loads.items) { if (num := numbers.numberOf(ld.target)) { linked_late.append(u32(num))?; } }
    }
    for (file of loaded_by_name_files.items) {
        if (num := numbers.numberOf(ModuleRef{ File: file })) { required_at_once.append(u32(num))?; linked_late.append(u32(num))?; }
    }
    late_targets.appendSlice(linked_late.items)?;
    let is_required_at_any_time = started_by_runner.findReachedWith(allocator, &graph.edges, required_at_once.items)?;
    errdefer is_required_at_any_time.deinit();
    let is_exposed = started_by_runner.findReachedWith(allocator, &graph.edges, late_targets.items)?;
    defer is_exposed.deinit();
    let cycles = computeScc(allocator, &graph.edges)?;
    let lets_others_run = findFilesThatLetOthersRun(allocator, input, &numbers, &graph.edges, is_exposed.items)?;
    defer lets_others_run.deinit();
    let is_half = allocBoolList(allocator, numbers.len(), false)?; errdefer is_half.deinit();
    let m_idx: usize = 0;
    while (m_idx < numbers.len()) : (m_idx += 1) {
        is_half.items[m_idx] = cycles.is_on_cycle.items[m_idx] || (is_exposed.items[m_idx] && lets_others_run.items[m_idx]);
    }
    if (!input.imports_drain_microtasks) {
        let loads_at_once = collectEdges(allocator, input, &numbers, planned.items, false)?;
        let cjs_exposed = started_by_runner.findReachedWith(allocator, &loads_at_once.edges, required_at_once.items)?;
        defer cjs_exposed.deinit();
        let cjs_cycles = computeScc(allocator, &loads_at_once.edges)?;
        for (file of input.compiled_files) {
            const idx = usize(file.raw);
            if (is_code_of_program.items[idx] && input.scan_of_fn(input.ctx, file).interop.kind == .CommonJs) {
                is_half.items[idx] = cjs_cycles.is_on_cycle.items[idx] || (cjs_exposed.items[idx] && lets_others_run.items[idx]);
            }
        }
        let ii: usize = 0;
        while (ii < numbers.inner_modules.items.len) : (ii += 1) {
            const num = numbers.file_count + ii;
            if (!is_code_of_program.items[num]) continue;
            const entry = numbers.inner_modules.items[ii];
            if (info := input.wrapped_of_callback_fn(input.ctx, entry.file, entry.callback)) {
                if (info.kind == .CommonJs) { is_half.items[num] = cjs_cycles.is_on_cycle.items[num] || (cjs_exposed.items[num] && lets_others_run.items[num]); }
            }
        }
    }
    const waits = containsBool(needs_loader.items, true);
    let is_half_at_link = allocBoolList(allocator, numbers.len(), false)?; errdefer is_half_at_link.deinit();
    let hi_idx: usize = 0;
    while (hi_idx < numbers.len()) : (hi_idx += 1) {
        if (is_half.items[hi_idx]) {
            let any_imp_half = waits;
            if (!any_imp_half) { for (imp of graph.importers.lists.items[hi_idx].items) { if (is_half.items[usize(imp)]) { any_imp_half = true; break; } } }
            is_half_at_link.items[hi_idx] = any_imp_half;
        }
    }
    for (tgt of linked_late.items) { if (usize(tgt) < is_half_at_link.items.len) { is_half_at_link.items[usize(tgt)] = true; } }
    const finds_main_by_name = input.runs_code_out_of_sight || (texts_that_spell_files != null && input.program_loads_by_unpatterned_name);
    if (finds_main_by_name) {
        for (ep of input.entry_points) { if (ep.kind == .Main && usize(ep.file.raw) < is_half.items.len) { is_half.items[usize(ep.file.raw)] = true; } }
    }
    let prefix_roots = findPrefixRoots(allocator, input, is_code_of_program.items, planned.items)?;
    errdefer prefix_roots.deinit();
    let texts_beside = if (input.is_every_file_found_by_name)
        input.take_or_list_texts_fn(input.ctx, allocator)?
    else
        null;
    defer { if (texts_beside != null) { texts_beside.?.deinit(); } }
    const active_texts: []const TextThatSpellsFile = if (texts_that_spell_files != null)
        texts_that_spell_files.?.items else if (texts_beside != null)
        texts_beside.?.items
    else
        empty_texts[0..0];
    let req_in_bodies = std.array_list.Managed(FileId).init(allocator); defer req_in_bodies.deinit();
    for (entry of planned.items) { if (entry.sites.requires_by_unknown_name_in_body) { req_in_bodies.append(entry.file)?; } }
    let found_by_made_names = input.list_made_names_fn(input.ctx, allocator, active_texts, req_in_bodies.items, es_modules_found_by_name.items)?;
    defer found_by_made_names.deinit();
    let loads = findLoadsSeenByProgram(
        allocator,
        input,
        &numbers,
        &graph.edges,
        is_code_of_program.items,
        planned.items,
        found_by_made_names.items,
    )?;
    const defers_cycles_to_loader = containsBool(loads.is_loaded_by_loader.items, true);
    let multi_type_opt = findMultipleTypeImporters(allocator, input)?;
    if (multi_type_opt != null) {
        let comes = multi_type_opt.?;
        defer comes.deinit();
        let ci: usize = 0;
        while (ci < loads.is_loaded_by_loader.items.len && ci < comes.items.len && ci < is_code_of_program.items.len) : (ci += 1) {
            if (comes.items[ci] && is_code_of_program.items[ci]) { loads.is_loaded_by_loader.items[ci] = true; }
        }
    }
    let makes_values_at_load = allocBoolList(allocator, file_count, false)?; errdefer makes_values_at_load.deinit();
    let is_imported_as_es_module = allocBoolList(allocator, file_count, false)?; errdefer is_imported_as_es_module.deinit();
    for (file of input.compiled_files) {
        const idx = usize(file.raw);
        if (idx >= file_count) continue;
        makes_values_at_load.items[idx] = input.scan_of_fn(input.ctx, file).interop.kind == .Data && input.makes_values_at_load_fn(input.ctx, file);
        is_imported_as_es_module.items[idx] = input.is_imported_as_esm_fn(input.ctx, file);
    }
    let is_found_by_load = allocBoolList(allocator, file_count, false)?; defer is_found_by_load.deinit();
    if (input.written_entry_point_count < input.entry_point_files.len) {
        let i = input.written_entry_point_count;
        while (i < input.entry_point_files.len) : (i += 1) {
            const idx = usize(input.entry_point_files[i].raw);
            if (idx < file_count) is_found_by_load.items[idx] = true;
        }
    }
    let is_required = allocBoolList(allocator, file_count, false)?; defer is_required.deinit();
    for (entry of planned.items) {
        for (site of entry.sites.sites.items) {
            switch (site.target) { .File f => { if (usize(f.raw) < file_count) { is_required.items[usize(f.raw)] = true; } }, else => {}, }
        }
        for (cand of entry.sites.required_candidates.items) {
            switch (cand.target) { .File f => { if (usize(f.raw) < file_count) { is_required.items[usize(f.raw)] = true; } }, else => {}, }
        }
    }
    for (ep of input.entry_points) {
        if (ep.kind != .Main && ep.kind != .Library) {
            const idx = usize(ep.file.raw);
            if (idx < file_count && (!input.runner_starts_entry_points || is_found_by_load.items[idx])) { is_required.items[idx] = true; }
        }
    }
    let required_prefix_roots = std.array_list.Managed(FileId).init(allocator); errdefer required_prefix_roots.deinit();
    for (root of prefix_roots.items) { if (usize(root.raw) < file_count && is_required.items[usize(root.raw)]) { required_prefix_roots.append(root)?; } }
    let out_on_cycle = allocBoolList(allocator, cycles.is_on_cycle.items.len, false)?; errdefer out_on_cycle.deinit();
    @memcpy(out_on_cycle.items, cycles.is_on_cycle.items);
    let out_comp = std.array_list.Managed(u32).init(allocator); errdefer out_comp.deinit();
    out_comp.appendSlice(cycles.component_of.items)?;
    let out_loaded = allocBoolList(allocator, loads.is_loaded_by_loader.items.len, false)?; errdefer out_loaded.deinit();
    @memcpy(out_loaded.items, loads.is_loaded_by_loader.items);
    let out_req_during = allocBoolList(allocator, loads.is_required_during_load.items.len, false)?; errdefer out_req_during.deinit();
    @memcpy(out_req_during.items, loads.is_required_during_load.items);
    let out_may_fail = allocBoolList(allocator, loads.may_fail_in_require.items.len, false)?; errdefer out_may_fail.deinit();
    @memcpy(out_may_fail.items, loads.may_fail_in_require.items);
    let out_importable = allocBoolList(allocator, loads.is_importable_during_evaluation.items.len, false)?; errdefer out_importable.deinit();
    @memcpy(out_importable.items, loads.is_importable_during_evaluation.items);
    let parts = OrderParts{
        numbers: move numbers,
        is_code_of_program: is_code_of_program,
        is_half: is_half,
        component_of: out_comp,
        is_required_at_any_time: is_required_at_any_time,
        is_loaded_by_loader: out_loaded,
        is_required_during_load: out_req_during,
        may_fail_in_require: out_may_fail,
        is_importable_during_evaluation: out_importable,
        makes_values_at_load: makes_values_at_load,
        is_imported_as_es_module: is_imported_as_es_module,
        prefix_roots: prefix_roots,
        required_prefix_roots: required_prefix_roots,
        texts_that_spell_files: texts_that_spell_files,
    };
    let order = EvaluationOrder{
        parts: move parts,
        is_on_cycle: out_on_cycle,
        is_half_at_link: is_half_at_link,
        needs_loader: needs_loader,
        defers_cycles_to_loader: defers_cycles_to_loader,
    };
    let out_sites = PlannedSites.init(allocator, file_count)?;
    for (*entry of planned.items) {
        const fidx = usize(entry.file.raw);
        if (fidx >= file_count) continue;
        for (*site of entry.sites.sites.items) {
            const tgt_kind = moduleKindOf(input, site.target);
            site.evaluates = order.canEvaluate(tgt_kind, site.referrer, site.target);
        }
        out_sites.by_file.items[fidx].appendSlice(entry.sites.sites.items)?;
        for (cand of entry.sites.required_candidates.items) {
            const tgt_kind = moduleKindOf(input, cand.target);
            if (order.canEvaluate(tgt_kind, cand.referrer, cand.target)) { out_sites.candidates_by_file.items[fidx].append(cand)?; }
        }
    }
    return ComputedOrder{ order: move order, sites: move out_sites, };
}
fn moduleKindOf(input: *const OrderInput, module: ModuleRef): ModuleKind {
    return switch (module) {
        .File f => input.scan_of_fn(input.ctx, f).interop.kind,
        .Inner inner => {
            if (info := input.wrapped_of_callback_fn(input.ctx, inner.file, inner.index)) {
                return if (info.kind == .CommonJs) ModuleKind.CommonJs else ModuleKind.SourceText;
            }
            return .CommonJs;
        }, else => .CommonJs,
    };
}
