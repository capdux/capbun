// Source: bun-v1.5.0 src/aot/lower/fragment/tests.rs | Eco: decouple

pub const FILE: u32 = 0;
pub const OTHER_FILE: u32 = 1;
pub const WELL_KNOWN_TYPE_COUNT: usize = 24;

pub struct FunctionKey {
    file: u32,
    ordinal: u32,

    fn eql(other: FunctionKey): bool {
        return _.file == other.file && _.ordinal == other.ordinal;
    }
}

pub struct LayoutKey {
    file: u32,
    ordinal: u32,

    fn eql(other: LayoutKey): bool {
        return _.file == other.file && _.ordinal == other.ordinal;
    }
}

pub struct VariableKey {
    file: u32,
    ordinal: u32,

    fn eql(other: VariableKey): bool {
        return _.file == other.file && _.ordinal == other.ordinal;
    }
}

pub struct ModuleRef {
    file: u32,

    fn eql(other: ModuleRef): bool {
        return _.file == other.file;
    }
}

pub struct ModuleFailureId {
    raw: u32,

    fn eql(other: ModuleFailureId): bool {
        return _.raw == other.raw;
    }
}

pub struct SupertypeEdge {
    layout: usize,
    supertype: usize,
}

pub struct RuntimeFunctionEntry {
    id: u32,
    function: usize,
    is_private: bool,
}

pub struct LayoutRecord {
    id: usize,
    written_under_dictionary_type: bool,
    supertype_count: usize,
}

pub struct ModuleFragment {
    body: usize?,
    data: usize?,
    has_erased_type_ranges: bool,

    static fn empty(): ModuleFragment {
        return ModuleFragment{
            body: null,
            data: null,
            has_erased_type_ranges: false,
        };
    }
}

pub struct FragmentLengths {
    functions: u32,
    layouts: u32,
    variables: u32,
    modules: u32,
    module_failures: u32,
    eval_scopes: u32,
    data: u32,
    strings: u32,
}

pub struct SharedTables {
    allocator: std.mem.Allocator,
    type_count: usize,
    strings: std.array_list.Managed([]const u8),
    property_keys: std.array_list.Managed(usize),
    function_keys: std.array_list.Managed(FunctionKey),
    layout_keys: std.array_list.Managed(LayoutKey),
    variable_keys: std.array_list.Managed(VariableKey),
    module_keys: std.array_list.Managed(ModuleRef),
    module_failure_keys: std.array_list.Managed(ModuleFailureId),
    eval_scope_count: u32,
    data_count: u32,

    static fn init(allocator: std.mem.Allocator): SharedTables {
        return SharedTables{
            allocator: allocator,
            type_count: WELL_KNOWN_TYPE_COUNT,
            strings: std.array_list.Managed([]const u8).init(allocator),
            property_keys: std.array_list.Managed(usize).init(allocator),
            function_keys: std.array_list.Managed(FunctionKey).init(allocator),
            layout_keys: std.array_list.Managed(LayoutKey).init(allocator),
            variable_keys: std.array_list.Managed(VariableKey).init(allocator),
            module_keys: std.array_list.Managed(ModuleRef).init(allocator),
            module_failure_keys: std.array_list.Managed(ModuleFailureId).init(allocator),
            eval_scope_count: 0,
            data_count: 0,
        };
    }

    ~init() {
        _.strings.deinit();
        _.property_keys.deinit();
        _.function_keys.deinit();
        _.layout_keys.deinit();
        _.variable_keys.deinit();
        _.module_keys.deinit();
        _.module_failure_keys.deinit();
    }

    fn internString(*_, text: []const u8): usize! {
        let idx: usize = 0;
        while (idx < _.strings.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.strings.items[idx], text)) return idx;
        }
        const id = _.strings.items.len;
        _.strings.append(text)?;
        return id;
    }

    fn findString(text: []const u8): usize? {
        let idx: usize = 0;
        while (idx < _.strings.items.len) : (idx += 1) {
            if (std.mem.eql(u8, _.strings.items[idx], text)) return idx;
        }
        return null;
    }
}

pub struct Snapshot {
    functions: usize,
    layouts: usize,
    variables: usize,
    modules: usize,
    module_failures: usize,
    strings: usize,
    eval_scopes: u32,
    data: u32,
}

pub struct WorkerState {
    tables: SharedTables,
    last_file: u32?,
    last_snapshot: Snapshot,

    static fn init(allocator: std.mem.Allocator): WorkerState {
        return WorkerState{
            tables: SharedTables.init(allocator),
            last_file: null,
            last_snapshot: Snapshot{
                functions: 0,
                layouts: 0,
                variables: 0,
                modules: 0,
                module_failures: 0,
                strings: 0,
                eval_scopes: 0,
                data: 0,
            },
        };
    }

    fn captureSnapshot(): Snapshot {
        return Snapshot{
            functions: _.tables.function_keys.items.len,
            layouts: _.tables.layout_keys.items.len,
            variables: _.tables.variable_keys.items.len,
            modules: _.tables.module_keys.items.len,
            module_failures: _.tables.module_failure_keys.items.len,
            strings: _.tables.strings.items.len,
            eval_scopes: _.tables.eval_scope_count,
            data: _.tables.data_count,
        };
    }

    fn rollback(*_, snap: Snapshot) {
        _.tables.function_keys.shrinkRetainingCapacity(snap.functions);
        _.tables.layout_keys.shrinkRetainingCapacity(snap.layouts);
        _.tables.variable_keys.shrinkRetainingCapacity(snap.variables);
        _.tables.module_keys.shrinkRetainingCapacity(snap.modules);
        _.tables.module_failure_keys.shrinkRetainingCapacity(snap.module_failures);
        _.tables.strings.shrinkRetainingCapacity(snap.strings);
        _.tables.eval_scope_count = snap.eval_scopes;
        _.tables.data_count = snap.data;
    }
}

pub struct Fragment {
    file: u32,
    module: ModuleFragment,
    lengths: FragmentLengths,
    functions: std.array_list.Managed(usize),
    layouts: std.array_list.Managed(LayoutRecord),
    variables: std.array_list.Managed(usize),
    eval_scopes: std.array_list.Managed(usize),
    data: std.array_list.Managed(usize),
    layouts_named_by_code: std.array_list.Managed(usize),
    supertype_edges: std.array_list.Managed(SupertypeEdge),
    runtime_functions: std.array_list.Managed(RuntimeFunctionEntry),
    allocated_layouts: std.array_list.Managed(usize),
    written_keys: std.array_list.Managed(usize),

    ~init() {
        _.functions.deinit();
        _.layouts.deinit();
        _.variables.deinit();
        _.eval_scopes.deinit();
        _.data.deinit();
        _.layouts_named_by_code.deinit();
        _.supertype_edges.deinit();
        _.runtime_functions.deinit();
        _.allocated_layouts.deinit();
        _.written_keys.deinit();
    }

    fn keyCounts(): [5]u32 {
        const res: [5]u32 = [
            _.lengths.functions,
            _.lengths.layouts,
            _.lengths.variables,
            _.lengths.modules,
            _.lengths.module_failures,
        ];
        return res;
    }

    fn isWrittenUnderDictionaryType(): bool {
        if (_.layouts.items.len == 0) return false;
        return _.layouts.items[0].written_under_dictionary_type;
    }
}

pub struct FragmentBuilder {
    allocator: std.mem.Allocator,
    file: u32,
    start_snapshot: Snapshot,
    code_layout_limit: usize?,
    layouts_in_file: std.array_list.Managed(usize),
    functions: std.array_list.Managed(usize),
    layouts: std.array_list.Managed(LayoutRecord),
    variables: std.array_list.Managed(usize),
    eval_scopes: std.array_list.Managed(usize),
    data: std.array_list.Managed(usize),
    supertype_edges: std.array_list.Managed(SupertypeEdge),
    runtime_functions: std.array_list.Managed(RuntimeFunctionEntry),
    allocated_layouts: std.array_list.Managed(usize),
    written_keys: std.array_list.Managed(usize),
    dict_layouts: std.array_list.Managed(usize),

    static fn init(allocator: std.mem.Allocator, file: u32, state: *WorkerState): FragmentBuilder {
        if (last := state.last_file) {
            if (last == file) {
                state.rollback(state.last_snapshot);
            }
        }
        const snap = state.captureSnapshot();
        state.last_file = file;
        state.last_snapshot = snap;
        return FragmentBuilder{
            allocator: allocator,
            file: file,
            start_snapshot: snap,
            code_layout_limit: null,
            layouts_in_file: std.array_list.Managed(usize).init(allocator),
            functions: std.array_list.Managed(usize).init(allocator),
            layouts: std.array_list.Managed(LayoutRecord).init(allocator),
            variables: std.array_list.Managed(usize).init(allocator),
            eval_scopes: std.array_list.Managed(usize).init(allocator),
            data: std.array_list.Managed(usize).init(allocator),
            supertype_edges: std.array_list.Managed(SupertypeEdge).init(allocator),
            runtime_functions: std.array_list.Managed(RuntimeFunctionEntry).init(allocator),
            allocated_layouts: std.array_list.Managed(usize).init(allocator),
            written_keys: std.array_list.Managed(usize).init(allocator),
            dict_layouts: std.array_list.Managed(usize).init(allocator),
        };
    }

    ~init() {
        _.layouts_in_file.deinit();
        _.functions.deinit();
        _.layouts.deinit();
        _.variables.deinit();
        _.eval_scopes.deinit();
        _.data.deinit();
        _.supertype_edges.deinit();
        _.runtime_functions.deinit();
        _.allocated_layouts.deinit();
        _.written_keys.deinit();
        _.dict_layouts.deinit();
    }

    fn declareFunction(*_, state: *WorkerState, key: FunctionKey): usize! {
        let idx: usize = 0;
        while (idx < state.tables.function_keys.items.len) : (idx += 1) {
            if (state.tables.function_keys.items[idx].eql(key)) return idx;
        }
        const id = state.tables.function_keys.items.len;
        state.tables.function_keys.append(key)?;
        return id;
    }

    fn declareLayout(*_, state: *WorkerState, key: LayoutKey): usize! {
        let found: usize? = null;
        let idx: usize = 0;
        while (idx < state.tables.layout_keys.items.len) : (idx += 1) {
            if (state.tables.layout_keys.items[idx].eql(key)) {
                found = idx;
                break;
            }
        }
        const id = found ?? state.tables.layout_keys.items.len;
        if (found == null) {
            state.tables.layout_keys.append(key)?;
        }
        let seen = false;
        for (item of _.layouts_in_file.items) {
            if (item == id) seen = true;
        }
        if (!seen) {
            _.layouts_in_file.append(id)?;
        }
        return id;
    }

    fn declareVariable(*_, state: *WorkerState, key: VariableKey): usize! {
        let idx: usize = 0;
        while (idx < state.tables.variable_keys.items.len) : (idx += 1) {
            if (state.tables.variable_keys.items[idx].eql(key)) return idx;
        }
        const id = state.tables.variable_keys.items.len;
        state.tables.variable_keys.append(key)?;
        return id;
    }

    fn declareModule(*_, state: *WorkerState, mod_ref: ModuleRef): usize! {
        let idx: usize = 0;
        while (idx < state.tables.module_keys.items.len) : (idx += 1) {
            if (state.tables.module_keys.items[idx].eql(mod_ref)) return idx;
        }
        const id = state.tables.module_keys.items.len;
        state.tables.module_keys.append(mod_ref)?;
        return id;
    }

    fn declareModuleFailure(*_, state: *WorkerState, failure: ModuleFailureId): usize! {
        let idx: usize = 0;
        while (idx < state.tables.module_failure_keys.items.len) : (idx += 1) {
            if (state.tables.module_failure_keys.items[idx].eql(failure)) return idx;
        }
        const id = state.tables.module_failure_keys.items.len;
        state.tables.module_failure_keys.append(failure)?;
        return id;
    }

    fn endLayoutsOfCode(*_): usize {
        _.code_layout_limit = _.layouts_in_file.items.len;
        return _.layouts_in_file.items.len;
    }

    fn isLayoutDefined(id: usize): bool {
        for (rec of _.layouts.items) {
            if (rec.id == id) return true;
        }
        return false;
    }

    fn isVariableDefined(id: usize): bool {
        for (rec of _.variables.items) {
            if (rec == id) return true;
        }
        return false;
    }

    fn defineFunction(*_, state: *WorkerState, id: usize)! {
        if (state.tables.function_keys.items[id].file != _.file) return error.WrongFile;
        _.functions.append(id)?;
    }

    fn defineLayout(*_, id: usize, supertype_count: usize)! {
        if (supertype_count > 0) return error.SupertypesAreEdgesUntilLink;
        if (_.isLayoutDefined(id)) return error.DuplicateDefinition;
        let under_dict = false;
        for (d of _.dict_layouts.items) {
            if (d == id) under_dict = true;
        }
        _.layouts.append(LayoutRecord{ id: id, written_under_dictionary_type: under_dict, supertype_count: 0 })?;
    }

    fn defineVariable(*_, id: usize)! {
        if (_.isVariableDefined(id)) return error.DuplicateDefinition;
        _.variables.append(id)?;
    }

    fn addEvalScope(*_, state: *WorkerState): usize! {
        const id: usize = state.tables.eval_scope_count;
        state.tables.eval_scope_count += 1;
        _.eval_scopes.append(id)?;
        return id;
    }

    fn addData(*_, state: *WorkerState): usize! {
        const id: usize = state.tables.data_count;
        state.tables.data_count += 1;
        _.data.append(id)?;
        return id;
    }

    fn addSupertype(*_, layout: usize, supertype: usize)! {
        if (layout == supertype) return;
        for (edge of _.supertype_edges.items) {
            if (edge.layout == layout && edge.supertype == supertype) return;
        }
        _.supertype_edges.append(SupertypeEdge{ layout: layout, supertype: supertype })?;
    }

    fn noteAllocation(*_, layout: usize)! {
        for (item of _.allocated_layouts.items) {
            if (item == layout) return;
        }
        _.allocated_layouts.append(layout)?;
    }

    fn noteWrite(*_, key: usize)! {
        for (item of _.written_keys.items) {
            if (item == key) return;
        }
        _.written_keys.append(key)?;
    }

    fn noteLiteralUnderDictionaryType(*_, layout: usize)! {
        _.dict_layouts.append(layout)?;
    }

    fn abandon(*_, state: *WorkerState) {
        state.rollback(_.start_snapshot);
        state.last_file = null;
    }
}

fn declareKeysOf(builder: *FragmentBuilder, state: *WorkerState, file: u32): [5]usize! {
    const f = builder.declareFunction(state, FunctionKey{ file: file, ordinal: 0 })?;
    const l = builder.declareLayout(state, LayoutKey{ file: file, ordinal: 0 })?;
    const v = builder.declareVariable(state, VariableKey{ file: file, ordinal: 0 })?;
    const m = builder.declareModule(state, ModuleRef{ file: file })?;
    const fail = builder.declareModuleFailure(state, ModuleFailureId{ raw: file })?;
    const res: [5]usize = [ f, l, v, m, fail ];
    return res;
}

pub fn testRepeatedKeysAndDefinitions(allocator: std.mem.Allocator)! {
    let state = WorkerState.init(allocator);
    let builder = FragmentBuilder.init(allocator, FILE, &state);
    const f0 = builder.declareFunction(&state, FunctionKey{ file: 0, ordinal: 0 })?;
    const f1 = builder.declareFunction(&state, FunctionKey{ file: 0, ordinal: 1 })?;
    std.testing.expectEqual(@as(usize, 0), f0)?;
    std.testing.expectEqual(@as(usize, 1), f1)?;
    std.testing.expectEqual(f0, builder.declareFunction(&state, FunctionKey{ file: 0, ordinal: 0 })?)?;

    const l0 = builder.declareLayout(&state, LayoutKey{ file: 0, ordinal: 0 })?;
    const l1 = builder.declareLayout(&state, LayoutKey{ file: 0, ordinal: 1 })?;
    std.testing.expectEqual(@as(usize, 2), builder.endLayoutsOfCode())?;
    * = builder.declareLayout(&state, LayoutKey{ file: 0, ordinal: 2 })?;
    std.testing.expectEqual(@as(usize, 3), builder.layouts_in_file.items.len)?;

    std.testing.expect(!builder.isLayoutDefined(l0))?;
    builder.defineLayout(l1, 0)?;
    std.testing.expect(builder.isLayoutDefined(l1))?;
    std.testing.expect(!builder.isLayoutDefined(l0))?;

    builder.addSupertype(l1, l0)?;
    builder.addSupertype(l0, l1)?;
    builder.addSupertype(l1, l0)?;
    builder.addSupertype(l0, l0)?;
    std.testing.expectEqual(@as(usize, 2), builder.supertype_edges.items.len)?;
}

pub fn testAbandonAndRollback(allocator: std.mem.Allocator)! {
    let state = WorkerState.init(allocator);
    let first = FragmentBuilder.init(allocator, FILE, &state);
    const k0 = declareKeysOf(&first, &state, 0)?;
    std.testing.expectEqual(@as(usize, 0), k0[0])?;
    * = first.addData(&state)?;

    let second = FragmentBuilder.init(allocator, OTHER_FILE, &state);
    const k1 = declareKeysOf(&second, &state, 1)?;
    std.testing.expectEqual(@as(usize, 1), k1[0])?;
    * = state.tables.internString("thrown away")?;
    * = second.addData(&state)?;
    second.abandon(&state);

    std.testing.expect(state.tables.findString("thrown away") == null)?;
    let third = FragmentBuilder.init(allocator, OTHER_FILE, &state);
    const k2 = declareKeysOf(&third, &state, 2)?;
    std.testing.expectEqual(@as(usize, 1), k2[0])?;
    std.testing.expectEqual(@as(usize, 1), third.addData(&state)?)?;
}

pub fn testRejectsInvalidDefinitions(allocator: std.mem.Allocator)! {
    let state = WorkerState.init(allocator);
    let builder = FragmentBuilder.init(allocator, FILE, &state);
    const v0 = builder.declareVariable(&state, VariableKey{ file: 0, ordinal: 0 })?;
    builder.defineVariable(v0)?;
    std.testing.expectError(error.DuplicateDefinition, builder.defineVariable(v0))?;
    const foreign_fn = builder.declareFunction(&state, FunctionKey{ file: 1, ordinal: 0 })?;
    std.testing.expectError(error.WrongFile, builder.defineFunction(&state, foreign_fn))?;
    const l0 = builder.declareLayout(&state, LayoutKey{ file: 0, ordinal: 0 })?;
    std.testing.expectError(error.SupertypesAreEdgesUntilLink, builder.defineLayout(l0, 1))?;
}
