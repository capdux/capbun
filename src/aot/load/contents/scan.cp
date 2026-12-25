// Source: bun-v1.5.0 src/aot/load/contents/scan.rs | Eco: decouple

pub type Atom = u32;
pub type SymbolId = u32;
pub type ExprId = u32;
pub type CallId = u32;
pub type BuiltinId = u16;

pub const KNOWN_REQUIRE: Atom = 1;
pub const KNOWN_MODULE: Atom = 2;
pub const KNOWN_CREATE_REQUIRE: Atom = 3;

pub enum PathStyle: u8 { Posix, Windows }
pub enum BinOp: u8 { Add, Other }
pub enum AssignOp: u8 { None, Other }
pub enum ExportLookup: u8 { Found, Unlisted, HeldByNamespace }

pub struct Range { start: usize, end: usize }
pub union(enum) PropKey { Name: Atom, Computed: ExprId }
pub union(enum) MemberKey { Name: Atom, Computed: ExprId }
pub struct MemberKeyPair { obj: ExprId, key: MemberKey }
pub struct PropSpan { start: u32, len: u32 }
pub struct IdList { start: u32, len: u32, fn is_empty(): bool { return _.len == 0; } }
pub struct CallNode { callee: ExprId, args: IdList }
pub struct AssignInfo { op: AssignOp, target: ExprId }
pub struct DotInfo { obj: ExprId, name: Atom }
pub struct IndexInfo { obj: ExprId, index: ExprId }
pub struct ExprNode { kind: ExprKind, pos: u32 }
pub struct DataProp { key: Atom, value_idx: usize }
pub struct WorkerStart { at: ExprId, name_node: ExprId }

pub union(enum) PathAtRunTime {
    Ok: std.array_list.Managed(u8),
    Err: Range,
    ~init() { switch (_) { .Ok buf => buf.deinit(), .Err => {} } }
}

pub union(enum) ExprKind {
    String: Atom, Template: IdList, Binary: BinOp, New: CallId, Assign: AssignInfo,
    Object: PropSpan, Call: CallId, Ident: Atom, Dot: DotInfo, Index: IndexInfo,
    Super: void, Other: void,
}

pub union(enum) Constant { String: Atom, Other: void }
pub union(enum) FoldedValue { Constant: Constant, ConstantOutsideDeadZone: Constant, Unknown: void }
pub union(enum) Decision { Data: usize, Other: void }

pub union(enum) DataValue {
    String: Atom, Array: []const usize, Object: []const DataProp,
    Undefined: void, Null: void, Boolean: bool, Number: f64, BigInt: Atom, Temporal: void,
}

pub struct Decisions {
    dead_exprs: []const bool = [],
    folded: []const FoldedValue = [],
    data_decisions: []const Decision = [],
    data_pool: []const DataValue = [],

    fn is_dead_expr(expr: ExprId): bool { return if (expr < _.dead_exprs.len) _.dead_exprs[expr] else false; }
    fn constant(expr: ExprId): FoldedValue { return if (expr < _.folded.len) _.folded[expr] else .Unknown; }
    fn decision(expr: ExprId): Decision { return if (expr < _.data_decisions.len) _.data_decisions[expr] else .Other; }
}

pub struct HirFile {
    source_len: usize = 0,
    exprs: []const ExprNode = [],
    calls: []const CallNode = [],
    template_texts_flat: []const Atom = [],
    member_keys: []const MemberKeyPair? = [],

    fn id_at(list: IdList, idx: usize): Atom {
        const pos = list.start + u32(idx);
        return if (pos < _.template_texts_flat.len) _.template_texts_flat[pos] else 0;
    }

    fn member_key(expr: ExprId): MemberKeyPair? {
        return if (expr < _.member_keys.len) _.member_keys[expr] else null;
    }
}

pub struct Analysis { decisions: Decisions = Decisions{}, import_sites_len: usize = 0 }
pub struct FinishedFile { hir: HirFile = HirFile{}, analysis: Analysis = Analysis{}, resolutions_len: usize = 0 }
pub struct BuiltinNames { worker_global: BuiltinId? = null, worker_node: BuiltinId? = null, has_fork_module: bool = false }
pub struct ResolvedBuiltins { expr_builtins: []const BuiltinId? = [] }
pub struct RuntimeModules { count: usize = 0 }

pub struct ScanInput {
    builtin_names: BuiltinNames = BuiltinNames{},
    runtime_modules: RuntimeModules = RuntimeModules{},
    runs_tests: bool = false,
    loads_code_from_disk: bool = false,
    path_style: PathStyle? = null,
}

pub struct FoundNames {
    written_as_values: std.array_list.Managed(Atom),
    written_as_keys: std.array_list.Managed(Atom),

    static fn init(allocator: std.mem.Allocator): FoundNames {
        return FoundNames{
            written_as_values: std.array_list.Managed(Atom).init(allocator),
            written_as_keys: std.array_list.Managed(Atom).init(allocator),
        };
    }

    ~init() { _.written_as_values.deinit(); _.written_as_keys.deinit(); }
}

pub struct FileContents {
    names: FoundNames,
    worker_starts: std.array_list.Managed(WorkerStart),

    static fn init(allocator: std.mem.Allocator): FileContents {
        return FileContents{
            names: FoundNames.init(allocator),
            worker_starts: std.array_list.Managed(WorkerStart).init(allocator),
        };
    }

    ~init() { _.names.~init(); _.worker_starts.deinit(); }
}

pub struct WorkerConstructors {
    global: BuiltinId? = null,
    of_node: BuiltinId? = null,

    static fn find(names: BuiltinNames): WorkerConstructors {
        return WorkerConstructors{ global: names.worker_global, of_node: names.worker_node };
    }

    fn has(builtin: BuiltinId): bool {
        if (g := _.global) { if (g == builtin) return true; }
        if (n := _.of_node) { if (n == builtin) return true; }
        return false;
    }
}

fn is_made_from_data(hir: HirFile): bool { return hir.source_len == 0; }

pub struct ContentsScan {
    allocator: std.mem.Allocator, request: FinishedFile, builtins: ResolvedBuiltins, input: ScanInput,
    found: FileContents, holders_of_own_file: std.array_list.Managed(SymbolId),
    levels_above_root: usize? = null, has_module_that_forks: bool = false,
    mentions_of_require: std.array_list.Managed(ExprId), reads_create_require: bool = false,

    static fn init(allocator: std.mem.Allocator, request: FinishedFile, builtins: ResolvedBuiltins, input: ScanInput): ContentsScan {
        return ContentsScan{
            allocator: allocator, request: request, builtins: builtins, input: input,
            found: FileContents.init(allocator),
            holders_of_own_file: std.array_list.Managed(SymbolId).init(allocator),
            mentions_of_require: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    ~init() { _.found.~init(); _.holders_of_own_file.deinit(); _.mentions_of_require.deinit(); }

    fn look_at_text(*_, expr: ExprId, text: Atom)! { * = expr; _.found.names.written_as_values.append(text)?; }
    fn look_at_text_in_data(*_, text: Atom)! { _.found.names.written_as_values.append(text)?; }
    fn look_at_key(*_, key: PropKey)! {
        switch (key) { .Name name => _.found.names.written_as_keys.append(name)?, .Computed => {} }
    }

    fn look_at_folded_text(*_, expression: ExprId)! {
        const folded = _.request.analysis.decisions.constant(expression);
        switch (folded) {
            .Constant c => switch (c) { .String text => _.look_at_text(expression, text)?, .Other => {} },
            .ConstantOutsideDeadZone c => switch (c) { .String text => _.look_at_text(expression, text)?, .Other => {} },
            .Unknown => {},
        }
    }

    fn look_at_folded_data(*_, expression: ExprId)! {
        let root_idx: usize = 0;
        switch (_.request.analysis.decisions.decision(expression)) {
            .Data idx => { root_idx = idx; }
            .Other => { return; }
        }
        let pending = std.array_list.Managed(usize).init(_.allocator);
        defer pending.deinit();
        pending.append(root_idx)?;
        while (pending.items.len > 0) {
            const idx = pending.pop() ?? break;
            if (idx >= _.request.analysis.decisions.data_pool.len) continue;
            switch (_.request.analysis.decisions.data_pool[idx]) {
                .String text => _.look_at_text_in_data(text)?,
                .Array items => { for (item of items) pending.append(item)?; }
                .Object properties => {
                    for (prop of properties) {
                        _.look_at_key(PropKey{ Name: prop.key })?;
                        pending.append(prop.value_idx)?;
                    }
                }
                else => {},
            }
        }
    }

    fn note_mention_of_require(*_, expression: ExprId, kind: ExprKind)! {
        switch (kind) {
            .Ident name => {
                if (name == KNOWN_REQUIRE || name == KNOWN_MODULE) _.mentions_of_require.append(expression)?;
            }
            .Dot d => {
                if (d.name == KNOWN_REQUIRE) _.mentions_of_require.append(expression)?;
                else if (d.name == KNOWN_CREATE_REQUIRE) _.reads_create_require = true;
            }
            .Index => {
                if (pair := _.request.hir.member_key(expression)) {
                    switch (pair.key) {
                        .Name n => {
                            if (n == KNOWN_REQUIRE) _.mentions_of_require.append(expression)?;
                            else if (n == KNOWN_CREATE_REQUIRE) _.reads_create_require = true;
                        }
                        .Computed => {},
                    }
                }
            }
            else => {},
        }
    }

    fn find_builtin_that_may_be_named(expression: ExprId): BuiltinId? {
        return if (expression < _.builtins.expr_builtins.len) _.builtins.expr_builtins[expression] else null;
    }

    fn look_at_expression(*_, expression: ExprId, kind: ExprKind, constructors: WorkerConstructors)! {
        const hir = _.request.hir;
        switch (kind) {
            .String text => _.look_at_text(expression, text)?,
            .Template exprs => {
                const begins_with = hir.id_at(exprs, 0);
                _.look_at_text(expression, begins_with)?;
                if (!exprs.is_empty()) _.look_at_folded_text(expression)?;
            }
            .Binary op => { if (op == .Add) _.look_at_folded_text(expression)?; }
            .New => _.found.worker_starts.append(WorkerStart{ at: expression, name_node: expression })?,
            .Assign, .Object => {},
            .Call call => {
                _.look_at_folded_text(expression)?;
                _.look_at_folded_data(expression)?;
                if (call < hir.calls.len) {
                    const callee = hir.calls[call].callee;
                    if (callee < hir.exprs.len) {
                        switch (hir.exprs[callee].kind) {
                            .Super => _.found.worker_starts.append(WorkerStart{ at: expression, name_node: expression })?,
                            else => {},
                        }
                    }
                }
            }
            .Ident, .Dot, .Index => {
                _.note_mention_of_require(expression, kind)?;
                _.look_at_folded_text(expression)?;
                if (builtin := _.find_builtin_that_may_be_named(expression)) {
                    if (constructors.has(builtin)) {
                        _.found.worker_starts.append(WorkerStart{ at: expression, name_node: expression })?;
                    }
                }
            }
            else => {},
        }
    }
}

fn worker_start_less(hir: HirFile, a: WorkerStart, b: WorkerStart): bool {
    const pos_a: u32 = if (a.at < hir.exprs.len) hir.exprs[a.at].pos else 0;
    const pos_b: u32 = if (b.at < hir.exprs.len) hir.exprs[b.at].pos else 0;
    if (pos_a != pos_b) return pos_a < pos_b;
    if (a.at != b.at) return a.at < b.at;
    return a.name_node < b.name_node;
}

fn sort_and_dedup_worker_starts(hir: HirFile, starts: *std.array_list.Managed(WorkerStart)) {
    let items = starts.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && worker_start_less(hir, key, items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
    if (items.len <= 1) return;
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < items.len) : (read_idx += 1) {
        const prev = items[write_idx - 1];
        const curr = items[read_idx];
        if (prev.at != curr.at || prev.name_node != curr.name_node) {
            items[write_idx] = curr;
            write_idx += 1;
        }
    }
    starts.shrinkRetainingCapacity(write_idx);
}

pub fn scan_file(
    allocator: std.mem.Allocator,
    request: FinishedFile,
    builtins: ResolvedBuiltins,
    input: ScanInput,
): FileContents! {
    const hir = request.hir;
    if (is_made_from_data(hir)) return FileContents.init(allocator);
    let scan = ContentsScan.init(allocator, request, builtins, input);
    scan.has_module_that_forks = input.builtin_names.has_fork_module;
    const constructors = WorkerConstructors.find(input.builtin_names);
    let expr_idx: usize = 0;
    while (expr_idx < hir.exprs.len) : (expr_idx += 1) {
        const expr_id = u32(expr_idx);
        if (!request.analysis.decisions.is_dead_expr(expr_id)) {
            scan.look_at_expression(expr_id, hir.exprs[expr_idx].kind, constructors)?;
        }
    }
    sort_and_dedup_worker_starts(hir, &scan.found.worker_starts);
    let result = FileContents.init(allocator);
    errdefer result.~init();
    result.names.written_as_values.appendSlice(scan.found.names.written_as_values.items)?;
    result.names.written_as_keys.appendSlice(scan.found.names.written_as_keys.items)?;
    result.worker_starts.appendSlice(scan.found.worker_starts.items)?;
    return result;
}
