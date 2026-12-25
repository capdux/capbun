// Source: bun-v1.5.0 src/aot/known_helpers/resolve.rs | Eco: decouple

import published from "./published.cp";
import find from "./find.cp";

pub const Helper = published.Helper;
pub const Shape = published.Shape;
pub const Atom = find.Atom;
pub const Interner = find.Interner;
pub const KNOWN_DEFAULT = find.KNOWN_DEFAULT;
pub const SymbolId = find.SymbolId;
pub const ExprId = find.ExprId;
pub const StmtId = find.StmtId;
pub const FnId = find.FnId;
pub const CallId = find.CallId;
pub const FileId = find.FileId;
pub const IdList = find.IdList;
pub const BinOp = find.BinOp;
pub const Binding = find.Binding;
pub const BindingInitializer = find.BindingInitializer;
pub const BindingKind = find.BindingKind;
pub const MemberKey = find.MemberKey;
pub const MemberKeyResult = find.MemberKeyResult;
pub const KnownReference = find.KnownReference;
pub const KnownFunction = find.KnownFunction;
pub const HeldFunction = find.HeldFunction;
pub const Certainty = find.Certainty;
pub const BindingValues = find.BindingValues;
pub const FileHelpers = find.FileHelpers;

pub const MAX_INDIRECT_EXPORTS: usize = 8;

// --- Decoupled HIR / ModuleGraph / KnownHelpers interface types ---

pub enum Chain: u8 { No, Optional, Continuing }

pub union(enum) NodeData {
    Expr: ExprId,
    Stmt: StmtId,
    Pat: u32,
}

pub struct Sym { file: FileId, id: SymbolId, }

pub union(enum) Constant {
    String: Atom,
    Number: f64,
    Bool: bool,
    Null: void,
    Other: void,
}

pub union(enum) FoldedValue { Unknown: void, Constant: Constant, }

pub struct ResolveBinaryExpr {
    op: BinOp,
    left: ExprId,
    right: ExprId,
}

pub union(enum) ResolveExprKind {
    Ident: Atom,
    Number: f64,
    String: Atom,
    True: void,
    False: void,
    Null: void,
    Spread: ExprId,
    Call: CallId,
    Binary: ResolveBinaryExpr,
    Member: MemberKeyResult,
    TypeAssertion: ExprId,
    Other: void,
}

pub struct ResolveExpr {
    kind: ResolveExprKind,
    pos: u32 = 0,
    end: u32 = 0,
}

pub struct ResolveCall {
    callee: ExprId,
    args: IdList,
    chain: Chain,
}

pub struct ResolveHirFile {
    exprs: []const ResolveExpr,
    calls: []const ResolveCall,
    id_pool: []const u32,

    fn expr(id: ExprId): ResolveExpr { return _.exprs[id.idx()]; }
    fn call(id: CallId): ResolveCall { return _.calls[id.idx()]; }

    fn raw_ids(list: IdList): []const u32 {
        const s = usize(list.start);
        const e = s + usize(list.len);
        if (e > _.id_pool.len) return [];
        return _.id_pool[s..e];
    }

    fn id_at_expr(list: IdList, index: usize): ExprId {
        return ExprId{ raw: _.raw_ids(list)[index] };
    }

    fn skip_type_assertions(id: ExprId): ExprId {
        let cur = id;
        while (true) {
            switch (_.expr(cur).kind) {
                .TypeAssertion inner => { cur = inner; },
                else => return cur,
            }
        }
    }

    fn member_key(id: ExprId): MemberKeyResult? {
        return switch (_.expr(id).kind) { .Member m => m, else => null, };
    }
}

pub struct ResolveBound {
    expr_bindings: []const Binding,
    expr_dynamic_scope: []const bool,
    symbol_kinds: []const BindingKind,
    symbol_initializers: []const BindingInitializer,
    symbol_names: []const Atom,

    fn binding(id: ExprId): Binding { return if (id.idx() < _.expr_bindings.len) _.expr_bindings[id.idx()] else .Free; }

    fn has_dynamic_lookup_scope(node: NodeData): bool {
        return switch (node) {
            .Expr id => id.idx() < _.expr_dynamic_scope.len && _.expr_dynamic_scope[id.idx()],
            else => false,
        };
    }

    fn binding_kind(symbol: SymbolId): BindingKind {
        return if (usize(symbol.raw) < _.symbol_kinds.len) _.symbol_kinds[usize(symbol.raw)] else .Other;
    }

    fn binding_initializer(hir: *const ResolveHirFile, symbol: SymbolId): BindingInitializer {
        * = hir;
        return if (usize(symbol.raw) < _.symbol_initializers.len) _.symbol_initializers[usize(symbol.raw)] else .None;
    }

    fn symbol_name(symbol: SymbolId): Atom {
        return if (usize(symbol.raw) < _.symbol_names.len) _.symbol_names[usize(symbol.raw)] else Atom.NONE;
    }
}

pub struct ResolveDecisions {
    folded_values: []const FoldedValue,

    fn constant(hir: *const ResolveHirFile, id: ExprId): FoldedValue {
        * = hir;
        return if (id.idx() < _.folded_values.len) _.folded_values[id.idx()] else .Unknown;
    }
}

pub union(enum) ResolveImportSiteKind { Require: u32, Other: void, }

pub struct ResolveImportSite { kind: ResolveImportSiteKind, }

pub struct ResolveAnalysis {
    decisions: ResolveDecisions,
    import_sites: []const ResolveImportSite,
    call_to_site: []const (usize?),

    fn import_site_of_call(call_expr: ExprId): usize? {
        return if (call_expr.idx() < _.call_to_site.len) _.call_to_site[call_expr.idx()] else null;
    }
}

pub struct ResolveFiles {
    atoms: Interner,
    hirs: []const ResolveHirFile,
    bounds: []const ResolveBound,
    analyses: []const ResolveAnalysis,
    module_exports_syms: []const (SymbolId?),

    fn hir(file: FileId): *const ResolveHirFile { const h = _.hirs; return &h[file.idx()]; }
    fn bound(file: FileId): *const ResolveBound { const b = _.bounds; return &b[file.idx()]; }
    fn analysis(file: FileId): *const ResolveAnalysis { const a = _.analyses; return &a[file.idx()]; }
    fn module_exports_symbol(file: FileId): SymbolId? {
        return if (file.idx() < _.module_exports_syms.len) _.module_exports_syms[file.idx()] else null;
    }
}

pub union(enum) ModuleRef {
    File: FileId,
    Inner: u32,
    Facade: u32,
    Check: u32,
    Runtime: u32,
    External: u32,
}

pub struct IndirectExport { module: ModuleRef, name: Atom, }

pub union(enum) ExportBinding {
    Variable: Sym,
    Indirect: IndirectExport,
    Synthetic: u32,
    Namespace: u32,
}

pub union(enum) ExportLookup {
    Found: ExportBinding,
    Unknown: void,
    Absent: void,
}

pub struct NamespaceReadInfo { module: ModuleRef, name: Atom, }

pub union(enum) ImportBinding {
    Variable: Sym,
    Synthetic: u32,
    NamespaceRead: NamespaceReadInfo,
    Exports: ModuleRef,
    Other: void,
}

pub struct SyntheticExport { module: ModuleRef, name: Atom, }

pub union(enum) SiteAnswer {
    Module: ModuleRef,
    Computed: void,
    Failed: void,
    Erased: void,
}

pub struct MemberBindingEntry {
    file: FileId,
    expr: ExprId,
    binding: ImportBinding,
}

pub struct ExportEntry {
    file: FileId,
    name: Atom,
    lookup: ExportLookup,
}

pub struct SiteAnswerEntry {
    file: FileId,
    site_id: u32,
    answer: SiteAnswer,
}

pub struct ImportBindingEntry {
    file: FileId,
    symbol: SymbolId,
    binding: ImportBinding,
}

pub struct ModuleGraph {
    import_bindings: []const ImportBindingEntry,
    member_bindings: []const MemberBindingEntry,
    synthetic_exports: []const SyntheticExport,
    export_entries: []const ExportEntry,
    site_answers: []const SiteAnswerEntry,
    mock_reaching_files: []const bool,
    mocked_files: []const bool,

    fn import_binding(file: FileId, symbol: SymbolId): ImportBinding {
        for (entry of _.import_bindings) {
            if (entry.file.raw == file.raw && entry.symbol.eql(symbol)) return entry.binding;
        }
        return .Other;
    }

    fn member_binding(file: FileId, expr: ExprId): ImportBinding? {
        for (entry of _.member_bindings) { if (entry.file.raw == file.raw && entry.expr.eql(expr)) return entry.binding; }
        return null;
    }

    fn synthetic_export(id: u32): SyntheticExport { return _.synthetic_exports[usize(id)]; }

    fn find_export(module: ModuleRef, name: Atom, atoms: *const Interner): ExportLookup {
        * = atoms;
        const file = switch (module) { .File f => f, else => return .Unknown, };
        for (entry of _.export_entries) { if (entry.file.raw == file.raw && entry.name.eql(name)) return entry.lookup; }
        return .Absent;
    }

    fn reaches_mock(file: FileId): bool {
        return file.idx() < _.mock_reaching_files.len && _.mock_reaching_files[file.idx()];
    }

    fn may_be_mocked(module: ModuleRef): bool {
        return switch (module) { .File f => f.idx() < _.mocked_files.len && _.mocked_files[f.idx()], else => false, };
    }

    fn site_answer(file: FileId, kind: ResolveImportSiteKind): SiteAnswer {
        const sid = switch (kind) { .Require id => id, else => return .Erased, };
        for (entry of _.site_answers) { if (entry.file.raw == file.raw && entry.site_id == sid) return entry.answer; }
        return .Erased;
    }
}

pub struct KnownHelpers {
    files_helpers: []const FileHelpers,
    binding_names: []const Atom,

    fn file(file_id: FileId): (*const FileHelpers)? {
        const list = _.files_helpers;
        if (file_id.idx() >= list.len) return null;
        return &list[file_id.idx()];
    }

    fn function(file_id: FileId, func_id: FnId): (*const KnownFunction)? {
        if (fh := _.file(file_id)) return fh.function(func_id);
        return null;
    }

    fn binding(file_id: FileId, symbol: SymbolId): (*const BindingValues)? {
        if (fh := _.file(file_id)) return fh.binding(symbol);
        return null;
    }

    fn is_binding_name(name: Atom): bool {
        for (n of _.binding_names) { if (n.eql(name)) return true; }
        return false;
    }

    static fn holds_at_call(files: *const ResolveFiles, file_id: FileId, values: *const BindingValues, callee: ExprId,): bool {
        * = files;
        * = file_id;
        * = callee;
        return values.holds_from_the_start;
    }
}

// --- Core resolve.rs types & logic ---

pub struct ResolveInput {
    files: *const ResolveFiles,
    modules: *const ModuleGraph,
    helpers: *const KnownHelpers,
}

pub struct KnownCallee {
    file: FileId,
    functions: std.array_list.Managed(HeldFunction),
    certainty: Certainty,
    holds_from_the_start: bool,

    static fn init_from_values(allocator: std.mem.Allocator, file: FileId, values: *const BindingValues,): KnownCallee! {
        let fns = std.array_list.Managed(HeldFunction).init(allocator);
        errdefer fns.deinit();
        fns.appendSlice(values.functions.items)?;
        return KnownCallee{
            file: file,
            functions: move fns,
            certainty: values.certainty,
            holds_from_the_start: values.holds_from_the_start,
        };
    }

    ~init() { _.functions.deinit(); }

    fn predicted(move _): KnownCallee {
        return KnownCallee{
            file: _.file,
            functions: move _.functions,
            certainty: .MayHoldOtherValues,
            holds_from_the_start: false,
        };
    }

    fn shape_of(helpers: *const KnownHelpers, function: HeldFunction): Shape? {
        if (known := helpers.function(_.file, function.definition)) return known.shape;
        return null;
    }

    fn helper(helpers: *const KnownHelpers): Helper? {
        if (_.functions.items.len == 0) return null;
        const first_shape_opt = _.shape_of(helpers, _.functions.items[0]);
        if (first_shape_opt == null) return null;
        const first = first_shape_opt.?.helper();
        let i: usize = 1;
        while (i < _.functions.items.len) : (i += 1) {
            const s_opt = _.shape_of(helpers, _.functions.items[i]);
            if (s_opt == null || s_opt.?.helper() != first) return null;
        }
        return first;
    }

    fn needs_guard(): bool { return _.functions.items.len != 1 || (_.certainty != .Always && !_.holds_from_the_start); }
}

pub struct ResolvedReference {
    symbol: SymbolId,
    function: HeldFunction,
    needs_guard: bool,
}

pub enum PrivateStateKind: u8 { Field, Brand, }

pub enum PrivateStateRole: u8 {
    Definition,
    Test,
    HelperArgument,
    Update,
}

pub struct PrivateStateSite {
    state: SymbolId,
    kind: PrivateStateKind,
    role: PrivateStateRole,
}

pub enum PrivateMemberKind: u8 {
    Field,
    Method,
    Getter,
    Setter,
}

pub struct AccessSet { value: usize }
pub struct AccessGetMethod { member: usize }
pub struct AccessApplyDescriptor { function: FnId, value: usize? }
pub struct AccessAdd { value: usize?, answers_collection: bool }
pub struct AccessCallGetter { getter: usize, receiver_is_argument: bool }
pub struct AccessCallSetter { setter: usize, value: usize, receiver_is_argument: bool }

pub union(enum) PrivateFieldAccess {
    Get: void,
    Set: AccessSet,
    GetMethod: AccessGetMethod,
    GetReceiver: void,
    Has: void,
    /// An operator steps what the accessors of the answer read and store.
    Update: void,
    /// The entry is a descriptor, which the function reads or stores through.
    ApplyDescriptor: AccessApplyDescriptor,
    Add: AccessAdd,
    CallGetter: AccessCallGetter,
    CallSetter: AccessCallSetter,
}

pub struct TargetMember { kind: PrivateMemberKind, argument: usize?, }

pub union(enum) PrivateTarget { Member: TargetMember, DescriptorAppliedBy: FnId, }

pub struct PrivateFieldCall {
    callee: KnownCallee,
    helper: Helper,
    shape: Shape,
    /// Every function that the helper calls is the published one.
    is_settled: bool,
    receiver: usize,
    state: usize,
    value: usize?,
    target: PrivateTarget,

    ~init() { _.callee.~init(); }

    fn access(kind: PrivateStateKind): PrivateFieldAccess? {
        let member_kind: PrivateMemberKind = .Field;
        let member_arg: usize? = null;
        switch (_.target) {
            .Member m => {
                member_kind = m.kind;
                member_arg = m.argument;
            },
            .DescriptorAppliedBy function => {
                if (kind == .Field) {
                    return PrivateFieldAccess{
                        .ApplyDescriptor = AccessApplyDescriptor{ function: function, value: _.value },
                    };
                }
                return null;
            },
        }
        switch (_.helper) {
            .ClassPrivateFieldGet => {
                if (kind == .Field && member_kind == .Field && member_arg == null) return .Get;
                if (kind == .Brand && member_kind == .Method) {
                    if (m := member_arg) return PrivateFieldAccess{ .GetMethod = AccessGetMethod{ member: m } };
                }
                if (kind == .Brand && member_kind == .Getter) {
                    if (g := member_arg) {
                        return PrivateFieldAccess{
                            .CallGetter = AccessCallGetter{ getter: g, receiver_is_argument: false },
                        };
                    }
                }
                return null;
            },
            .PrivateGetterCall => {
                if (kind == .Brand && member_kind == .Getter) {
                    if (g := member_arg) {
                        return PrivateFieldAccess{
                            .CallGetter = AccessCallGetter{ getter: g, receiver_is_argument: true },
                        };
                    }
                }
                return null;
            },
            .ClassPrivateFieldSet => {
                if (kind == .Field && member_kind == .Field && member_arg == null) {
                    if (v := _.value) return PrivateFieldAccess{ .Set = AccessSet{ value: v } };
                }
                if (kind == .Brand && member_kind == .Setter) {
                    if (s := member_arg) {
                        if (v := _.value) {
                            return PrivateFieldAccess{
                                .CallSetter = AccessCallSetter{ setter: s, value: v, receiver_is_argument: false },
                            };
                        }
                    }
                }
                return null;
            },
            .PrivateSetterCall => {
                if (kind == .Brand && member_kind == .Setter) {
                    if (s := member_arg) {
                        if (v := _.value) {
                            return PrivateFieldAccess{
                                .CallSetter = AccessCallSetter{ setter: s, value: v, receiver_is_argument: true },
                            };
                        }
                    }
                }
                return null;
            },
            .ClassPrivateFieldIn => return .Has,
            .PrivateWrapper => {
                if (kind == .Field && member_kind == .Field && member_arg == null) return .Update;
                return null;
            },
            .AssertClassBrand => {
                if (m := member_arg) return PrivateFieldAccess{ .GetMethod = AccessGetMethod{ member: m } };
                return .GetReceiver;
            },
            .PrivateElementAdd => {
                switch (_.shape) {
                    .PrivateFieldAddSetsEntry => { if (kind == .Brand) return null; },
                    .PrivateMethodAddAddsEntry => { if (kind == .Field) return null; },
                    else => {},
                }
                const answers_col = switch (_.shape) { .PrivateElementAddAnswersCollection => true, else => false, };
                return PrivateFieldAccess{
                    .Add = AccessAdd{ value: _.value, answers_collection: answers_col },
                };
            },
            else => return null,
        }
    }

    /// The helper compares the state with the receiver where it holds a class.
    fn compares_classes(): bool {
        return switch (_.shape) {
            .ClassPrivateFieldGetByKind,
            .ClassPrivateFieldSetByKind,
            .ClassPrivateFieldInAsksStateOrComparesConstructor => true,
            else => false,
        };
    }

    fn supports_private_state(kind: PrivateStateKind): bool {
        const is_callee_certain = _.callee.functions.items.len == 1
            && switch (_.callee.certainty) { .Always, .OnceInitialized => true, .MayHoldOtherValues => false, };
        return is_callee_certain && _.is_settled && _.access(kind) != null;
    }
}

pub union(enum) ShapeFilter {
    Any: void,
    Exact: Shape,
    ByHelper: Helper,

    fn accepts(shape: Shape): bool {
        return switch (_) {
            .Any => true,
            .Exact expected => shape_tag_eql(shape, expected),
            .ByHelper expected_helper => shape.helper() == expected_helper,
        };
    }
}

fn shape_tag_eql(a: Shape, b: Shape): bool { return @intFromEnum(a) == @intFromEnum(b); }

pub fn resolve_callee(allocator: std.mem.Allocator, input: *const ResolveInput, file: FileId, callee_raw: ExprId,): (KnownCallee?)! {
    const hir = input.files.hir(file);
    const bound = input.files.bound(file);
    let callee = hir.skip_type_assertions(callee_raw);
    while (true) {
        switch (hir.expr(callee).kind) {
            .Binary bin => {
                if (bin.op != .Comma) break;
                const is_lit = switch (hir.expr(hir.skip_type_assertions(bin.left)).kind) {
                    .Number, .String, .True, .False, .Null => true,
                    else => false,
                };
                if (!is_lit) return null;
                callee = hir.skip_type_assertions(bin.right);
            },
            else => break,
        }
    }
    switch (hir.expr(callee).kind) {
        .Ident => {
            if (bound.has_dynamic_lookup_scope(NodeData{ .Expr = callee })) return null;
            switch (bound.binding(callee)) {
                .Symbol symbol => {
                    if (values := input.helpers.binding(file, symbol)) {
                        let res = KnownCallee.init_from_values(allocator, file, values)?;
                        res.holds_from_the_start = KnownHelpers.holds_at_call(input.files, file, values, callee);
                        return move res;
                    }
                    if (bound.binding_kind(symbol) == .Import) {
                        return resolve_import(allocator, input, input.modules.import_binding(file, symbol));
                    }
                    if (required := find_required_file(input, file, callee)) {
                        return predict_exports(allocator, input, ModuleRef{ .File = required });
                    }
                    return null;
                },
                else => return null,
            }
        },
        else => {},
    }
    const mk_opt = hir.member_key(callee);
    if (mk_opt == null) return null;
    const mk = mk_opt.?;
    const name = switch (mk.key) { .Name n => n, else => return null, };
    if (binding := input.modules.member_binding(file, callee)) { return resolve_import(allocator, input, binding); }
    if (name.eql(KNOWN_DEFAULT)) {
        const req_opt = find_file_required_behind_wrapper(input, file, mk.object);
        if (req_opt == null) return null;
        return predict_exports(allocator, input, ModuleRef{ .File = req_opt.? });
    }
    if (!input.helpers.is_binding_name(name)) return null;
    const req_opt = find_required_file(input, file, mk.object);
    if (req_opt == null) return null;
    const exp_opt = resolve_export(allocator, input, req_opt.?, name)?;
    if (exp_opt == null) return null;
    let exp = exp_opt.?;
    return exp.predicted();
}

pub fn resolve_reference(
    input: *const ResolveInput,
    file: FileId,
    reference: KnownReference,
    filter: ShapeFilter,
): ResolvedReference? {
    let symbol = SymbolId.NONE;
    let is_initialized_first = false;
    switch (reference) {
        .Helper href => {
            symbol = href.symbol;
            is_initialized_first = href.is_initialized_first;
        },
        else => return null,
    }
    const values_opt = input.helpers.binding(file, symbol);
    if (values_opt == null) return null;
    const values = values_opt.?;
    let found_fn: HeldFunction? = null;
    for (func of values.functions.items) {
        if (known := input.helpers.function(file, func.definition)) {
            if (filter.accepts(known.shape)) { found_fn = func; break; }
        }
    }
    if (found_fn == null) return null;
    const is_declaration = input.files.bound(file).binding_kind(symbol) == .Function;
    const is_always_bound = values.functions.items.len == 1
        && switch (values.certainty) {
            .Always => is_initialized_first || is_declaration || values.holds_from_the_start,
            .OnceInitialized => is_initialized_first || values.holds_from_the_start,
            .MayHoldOtherValues => false,
        };
    return ResolvedReference{
        symbol: symbol,
        function: found_fn.?,
        needs_guard: !is_always_bound,
    };
}

pub enum PublicFieldAnswer: u8 {
    Value,
    DefinedObjectOrStoredValue,
    Object,
}

pub struct PublicFieldCallee {
    file: FileId,
    answer: PublicFieldAnswer,
    /// The function that stores: whether it is strict decides what a refused store does.
    defines: HeldFunction,
}

/// `__publicField` where nothing else can be called, neither by the call nor by the helper.
pub fn resolve_public_field(
    allocator: std.mem.Allocator,
    input: *const ResolveInput,
    file: FileId,
    callee_expr: ExprId,
): (PublicFieldCallee?)! {
    const callee_opt = resolve_callee(allocator, input, file, callee_expr)?;
    if (callee_opt == null) return null;
    let callee = callee_opt.?;
    defer callee.~init();
    if (callee.functions.items.len != 1) return null;
    const held = callee.functions.items[0];
    const known_opt = input.helpers.function(callee.file, held.definition);
    if (known_opt == null) return null;
    const known = known_opt.?;
    const is_certain = !callee.needs_guard() && callee.holds_from_the_start;
    const converts_key = switch (known.shape) { .PublicFieldWithConvertedKey => true, else => false, };
    const is_known = if (converts_key)
        known.names_locked_globals && calls_only_published_helpers(allocator, input, callee.file, held.definition)?
    else
        known.relies_on_facts;
    if (!is_certain || !is_known) return null;
    let answer: PublicFieldAnswer = .Value;
    switch (known.shape) {
        .PublicFieldAnswersValue => { answer = .Value; },
        .PublicFieldAnswersWhatDefiningAnswers => { answer = .DefinedObjectOrStoredValue; },
        .PublicFieldReturnsObject, .PublicFieldWithConvertedKey => {
            return PublicFieldCallee{ file: callee.file, answer: .Object, defines: held };
        },
        else => return null,
    }
    if (known.references.items.len != 1) return null;
    const def_ref_opt = resolve_reference(
        input,
        callee.file,
        known.references.items[0],
        ShapeFilter{ .Exact = .DefineNormalPropertyDefinesWhatIsThereAndStoresWhatIsNot },
    );
    if (def_ref_opt == null) return null;
    const def_ref = def_ref_opt.?;
    if (def_ref.needs_guard) return null;
    return PublicFieldCallee{
        file: callee.file,
        answer: answer,
        defines: def_ref.function,
    };
}

pub fn calls_only_published_helpers(allocator: std.mem.Allocator, input: *const ResolveInput, home: FileId, function: FnId,): bool! {
    const known_opt = input.helpers.function(home, function);
    if (known_opt == null) return false;
    const known = known_opt.?;
    const relies_on_facts = !known.shape.replaces_itself()
        || (known.relies_on_facts && known.is_named_only_to_be_called);
    if (!relies_on_facts) return false;
    for (kref of known.references.items) {
        switch (kref) {
            .Loaded => {
                const loaded_opt = resolve_loaded_reference(allocator, input, home, kref)?;
                if (loaded_opt == null) return false;
                const loaded = loaded_opt.?;
                if (!calls_only_published_helpers(allocator, input, loaded.file, loaded.held.definition)?) { return false; }
            },
            else => {
                const called_opt = resolve_reference(input, home, kref, .Any);
                if (called_opt == null) return false;
                const called = called_opt.?;
                if (called.needs_guard) return false;
                if (!calls_only_published_helpers(allocator, input, home, called.function.definition)?) { return false; }
            },
        }
    }
    return true;
}

pub struct LoadedRefResult { file: FileId, held: HeldFunction, }

pub fn resolve_loaded_reference(
    allocator: std.mem.Allocator,
    input: *const ResolveInput,
    file: FileId,
    reference: KnownReference,
): (LoadedRefResult?)! {
    let symbol = SymbolId.NONE;
    let expected_helper: Helper = .ExportStar;
    switch (reference) {
        .Loaded lref => {
            symbol = lref.symbol;
            expected_helper = lref.helper;
        },
        else => return null,
    }
    const hir = input.files.hir(file);
    const bound = input.files.bound(file);
    let loaded_opt: KnownCallee? = null;
    switch (bound.binding_initializer(hir, symbol)) {
        .Expression init_val => {
            let value = hir.skip_type_assertions(init_val);
            if (mk := hir.member_key(value)) {
                switch (mk.key) {
                    .Name n => { if (n.eql(KNOWN_DEFAULT)) value = hir.skip_type_assertions(mk.object); },
                    else => {},
                }
            }
            const req_opt = find_required_file(input, file, value);
            if (req_opt == null) return null;
            loaded_opt = predict_exports(allocator, input, ModuleRef{ .File = req_opt.? })?;
        },
        else => { loaded_opt = resolve_import(allocator, input, input.modules.import_binding(file, symbol))?; }, }
    if (loaded_opt == null) return null;
    let loaded = loaded_opt.?;
    defer loaded.~init();
    if (loaded.functions.items.len != 1) return null;
    const held = loaded.functions.items[0];
    const h_opt = loaded.helper(input.helpers);
    if (h_opt == null || h_opt.? != expected_helper) return null;
    return LoadedRefResult{ file: loaded.file, held: held };
}

/// The function of this file that the helper hands the descriptor to.
fn find_descriptor_function(input: *const ResolveInput, file: FileId, callee: *const KnownCallee, helper: Helper,): FnId? {
    if (callee.file.raw != file.raw) return null;
    if (callee.functions.items.len == 0) return null;
    const first = callee.functions.items[0].definition;
    const known_opt = input.helpers.function(file, first);
    if (known_opt == null) return null;
    for (kref of known_opt.?.references.items) {
        if (called := resolve_reference(input, file, kref, ShapeFilter{ .ByHelper = helper })) {
            if (!called.needs_guard) return called.function.definition;
        }
    }
    return null;
}

/// Every helper that the function names holds the published function wherever it runs.
fn calls_settled_helpers(input: *const ResolveInput, home: FileId, function: FnId): bool {
    const known_opt = input.helpers.function(home, function);
    if (known_opt == null) return false;
    for (kref of known_opt.?.references.items) {
        const called_opt = resolve_reference(input, home, kref, .Any);
        if (called_opt == null) return false;
        const called = called_opt.?;
        if (called.needs_guard || !calls_settled_helpers(input, home, called.function.definition)) { return false; }
    }
    return true;
}

pub fn resolve_private_field_call(
    allocator: std.mem.Allocator,
    input: *const ResolveInput,
    file: FileId,
    call_expr: ExprId,
): (PrivateFieldCall?)! {
    const hir = input.files.hir(file);
    const site_id = switch (hir.expr(call_expr).kind) { .Call c => c, else => return null, };
    const site = hir.call(site_id);
    if (site.chain != .No) return null;
    const raw_args = hir.raw_ids(site.args);
    for (raw_arg of raw_args) {
        switch (hir.expr(ExprId{ raw: raw_arg }).kind) {
            .Spread => return null,
            else => {},
        }
    }
    const resolved_opt = resolve_callee(allocator, input, file, site.callee)?;
    if (resolved_opt == null) return null;
    let callee = resolved_opt.?;
    const may_be_replaced = callee.file.raw != file.raw
        && (input.modules.reaches_mock(file) || input.modules.may_be_mocked(ModuleRef{ .File = callee.file }));
    if (may_be_replaced) { callee.certainty = .MayHoldOtherValues; callee.holds_from_the_start = false; }
    const helper_opt = callee.helper(input.helpers);
    if (helper_opt == null || callee.functions.items.len == 0) { callee.~init(); return null; }
    const helper = helper_opt.?;
    const first = callee.functions.items[0].definition;
    const known_opt = input.helpers.function(callee.file, first);
    if (known_opt == null) { callee.~init(); return null; }
    const shape = known_opt.?.shape;
    const is_settled = calls_settled_helpers(input, callee.file, first);
    let receiver: usize = 0;
    let state: usize = 1;
    let value: usize? = null;
    let target: PrivateTarget = PrivateTarget{ .Member = TargetMember{ kind: .Field, argument: null } };
    const argc = raw_args.len;
    let matched = true;
    switch (shape) {
        .ClassPrivateFieldGetByDescriptor => {
            if (argc != 2) { matched = false; } else if (df := find_descriptor_function(input, file, &callee, .ClassApplyDescriptorGet)) {
                target = PrivateTarget{ .DescriptorAppliedBy = df };
            } else { matched = false; }
        },
        .ClassPrivateFieldSetByDescriptor => {
            if (argc != 3) { matched = false; } else if (df := find_descriptor_function(input, file, &callee, .ClassApplyDescriptorSet)) {
                value = 2;
                target = PrivateTarget{ .DescriptorAppliedBy = df };
            } else { matched = false; }
        },
        .ClassPrivateFieldGetFromWeakMap => { if (argc != 2) matched = false; },
        .ClassPrivateFieldSetInWeakMap => { if (argc == 3) { value = 2; } else { matched = false; } },
        .ClassPrivateFieldGetByKind => {
            if (argc == 3 || argc == 4) {
                if (mkind := find_member_kind(input, file, ExprId{ raw: raw_args[2] })) {
                    target = PrivateTarget{
                        .Member = TargetMember{ kind: mkind, argument: if (argc == 4) @as(usize, 3) else null },
                    };
                } else { matched = false; }
            } else { matched = false; }
        },
        .ClassPrivateFieldSetByKind => {
            if (argc == 4 || argc == 5) {
                if (mkind := find_member_kind(input, file, ExprId{ raw: raw_args[3] })) {
                    value = 2;
                    target = PrivateTarget{
                        .Member = TargetMember{ kind: mkind, argument: if (argc == 5) @as(usize, 4) else null },
                    };
                } else { matched = false; }
            } else { matched = false; }
        },
        .ClassPrivateFieldInAsksStateOrComparesConstructor,
        .ClassPrivateFieldInAsksState,
        .ClassPrivateFieldGetOfBrandedReceiver => {
            if (argc == 2) { receiver = 1; state = 0; } else { matched = false; }
        },
        .AssertClassBrandAnswersReceiverOrMember => {
            if (argc == 2) {
                receiver = 1; state = 0;
            } else if (argc == 3) {
                receiver = 1; state = 0;
                target = PrivateTarget{ .Member = TargetMember{ kind: .Method, argument: 2 } };
            } else { matched = false; }
        },
        .ClassPrivateFieldSetOfBrandedReceiver => {
            if (argc == 3) { receiver = 1; state = 0; value = 2; } else { matched = false; }
        },
        .PrivateGetterCallOfBrandedReceiver => {
            if (argc == 3) {
                receiver = 1; state = 0;
                target = PrivateTarget{ .Member = TargetMember{ kind: .Getter, argument: 2 } };
            } else { matched = false; }
        },
        .PrivateSetterCallOfBrandedReceiver => {
            if (argc == 4) {
                receiver = 2; state = 0; value = 3;
                target = PrivateTarget{ .Member = TargetMember{ kind: .Setter, argument: 1 } };
            } else { matched = false; }
        },
        .PrivateWrapperOfAccessors => { if (argc != 2) matched = false; },
        .ClassPrivateFieldGetOrGetterCall => {
            if (argc == 2) {
            } else if (argc == 3) {
                target = PrivateTarget{ .Member = TargetMember{ kind: .Getter, argument: 2 } };
            } else { matched = false; }
        },
        .ClassPrivateFieldSetOrSetterCall => {
            if (argc == 3) {
                value = 2;
            } else if (argc == 4) {
                value = 2;
                target = PrivateTarget{ .Member = TargetMember{ kind: .Setter, argument: 3 } };
            } else { matched = false; }
        },
        .ClassPrivateMethodOfReceiver => {
            if (argc == 3) {
                target = PrivateTarget{ .Member = TargetMember{ kind: .Method, argument: 2 } };
            } else { matched = false; }
        },
        .PrivateFieldAddSetsEntry => { if (argc == 3) { value = 2; } else { matched = false; } },
        .PrivateMethodAddAddsEntry => { if (argc != 2) matched = false; },
        .PrivateElementAddAnswersCollection, .PrivateElementAddAnswersNothing => {
            if (argc == 2 || argc == 3) {
                value = if (argc == 3) @as(usize, 2) else null;
            } else { matched = false; }
        },
        else => { matched = false; },
    }
    if (!matched) { callee.~init(); return null; }
    return PrivateFieldCall{
        callee: move callee,
        helper: helper,
        shape: shape,
        is_settled: is_settled,
        receiver: receiver,
        state: state,
        value: value,
        target: target,
    };
}

fn find_constant_text(input: *const ResolveInput, file: FileId, expression: ExprId): ([]const u8)? {
    const decisions = &input.files.analysis(file).decisions;
    return switch (decisions.constant(input.files.hir(file), expression)) {
        .Constant c => switch (c) {
            .String text => input.files.atoms.bytes(text),
            else => null,
        },
        else => null,
    };
}

fn find_member_kind(input: *const ResolveInput, file: FileId, kind: ExprId): PrivateMemberKind? {
    const text_opt = find_constant_text(input, file, kind);
    if (text_opt == null) return null;
    const text = text_opt.?;
    if (std.mem.eql(u8, text, "f")) return .Field;
    if (std.mem.eql(u8, text, "m")) return .Method;
    return null;
}

fn resolve_variable(allocator: std.mem.Allocator, input: *const ResolveInput, variable: Sym): (KnownCallee?)! {
    const values_opt = input.helpers.binding(variable.file, variable.id);
    if (values_opt == null) return null;
    let res = KnownCallee.init_from_values(allocator, variable.file, values_opt.?)?;
    res.holds_from_the_start = false;
    return move res;
}

fn resolve_import(allocator: std.mem.Allocator, input: *const ResolveInput, binding: ImportBinding): (KnownCallee?)! {
    return switch (binding) {
        .Variable variable => resolve_variable(allocator, input, variable),
        .Synthetic export_id => {
            const exp = input.modules.synthetic_export(export_id);
            return predict_member(allocator, input, exp.module, exp.name);
        },
        .NamespaceRead nr => predict_member(allocator, input, nr.module, nr.name),
        .Exports module => predict_exports(allocator, input, module),
        else => null,
    };
}

fn resolve_export(allocator: std.mem.Allocator, input: *const ResolveInput, file: FileId, initial_name: Atom,): (KnownCallee?)! {
    let module = ModuleRef{ .File = file };
    let name = initial_name;
    let step: usize = 0;
    while (step < MAX_INDIRECT_EXPORTS) : (step += 1) {
        switch (input.modules.find_export(module, name, &input.files.atoms)) {
            .Found eb => {
                switch (eb) {
                    .Variable variable => return resolve_variable(allocator, input, variable),
                    .Indirect ind => {
                        module = ind.module;
                        name = ind.name;
                    },
                    .Synthetic export_id => {
                        const exp = input.modules.synthetic_export(export_id);
                        return predict_member(allocator, input, exp.module, exp.name);
                    },
                    .Namespace => return null,
                }
            },
            .Unknown => return predict_member(allocator, input, module, name),
            .Absent => return null,
        }
    }
    return null;
}

fn predict_member(allocator: std.mem.Allocator, input: *const ResolveInput, module: ModuleRef, name: Atom,): (KnownCallee?)! {
    if (name.eql(KNOWN_DEFAULT)) return predict_exports(allocator, input, module);
    const file = switch (module) { .File f => f, else => return null, };
    if (!input.helpers.is_binding_name(name)) return null;
    const bound = input.files.bound(file);
    const fh_opt = input.helpers.file(file);
    if (fh_opt == null) return null;
    for (*entry of fh_opt.?.bindings()) {
        if (bound.symbol_name(entry.key).eql(name)) {
            let kc = KnownCallee.init_from_values(allocator, file, &entry.value)?;
            return kc.predicted();
        }
    }
    return null;
}

fn predict_exports(allocator: std.mem.Allocator, input: *const ResolveInput, module: ModuleRef,): (KnownCallee?)! {
    const file = switch (module) { .File f => f, else => return null, };
    if (input.helpers.file(file) == null) return null;
    const stored_opt = input.files.module_exports_symbol(file);
    if (stored_opt == null) return null;
    const values_opt = input.helpers.binding(file, stored_opt.?);
    if (values_opt == null) return null;
    let kc = KnownCallee.init_from_values(allocator, file, values_opt.?)?;
    return kc.predicted();
}

fn find_file_required_behind_wrapper(input: *const ResolveInput, file: FileId, holder: ExprId,): FileId? {
    if (required := find_required_file(input, file, holder)) return required;
    const hir = input.files.hir(file);
    const bound = input.files.bound(file);
    const symbol = switch (bound.binding(hir.skip_type_assertions(holder))) { .Symbol s => s, else => return null, };
    const value = switch (bound.binding_initializer(hir, symbol)) { .Expression v => v, else => return null, };
    const site_id = switch (hir.expr(hir.skip_type_assertions(value)).kind) { .Call c => c, else => return null, };
    const site = hir.call(site_id);
    if (site.args.len != 1) return null;
    const only = hir.id_at_expr(site.args, 0);
    return switch (hir.expr(hir.skip_type_assertions(only)).kind) {
        .Call => find_required_file(input, file, only),
        else => null,
    };
}

fn find_required_file(input: *const ResolveInput, file: FileId, object_raw: ExprId): FileId? {
    const hir = input.files.hir(file);
    const bound = input.files.bound(file);
    const object = hir.skip_type_assertions(object_raw);
    const loaded = switch (hir.expr(object).kind) {
        .Ident => {
            const symbol = switch (bound.binding(object)) { .Symbol s => s, else => return null, };
            const value = switch (bound.binding_initializer(hir, symbol)) { .Expression v => v, else => return null, };
            hir.skip_type_assertions(value)
        },
        .Call => object,
        else => return null,
    };
    const analysis = input.files.analysis(file);
    const site_idx_opt = analysis.import_site_of_call(loaded);
    if (site_idx_opt == null) return null;
    const site = analysis.import_sites[site_idx_opt.?];
    switch (site.kind) {
        .Require => {},
        else => return null,
    }
    return switch (input.modules.site_answer(file, site.kind)) {
        .Module m => switch (m) {
            .File required => required,
            else => null,
        },
        else => null,
    };
}
