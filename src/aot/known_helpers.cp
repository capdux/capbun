// Source: bun-v1.5.0 src/aot/known_helpers.rs | Eco: decouple

import table_mod from "./builtins/table.cp";
import find_mod from "./known_helpers/find.cp";
import held_early_mod from "./known_helpers/held_early.cp";
import private_state_mod from "./known_helpers/private_state.cp";
import published_mod from "./known_helpers/published.cp";

pub const BuiltinId = table_mod.BuiltinId;
pub const Helper = published_mod.Helper;
pub const Shape = published_mod.Shape;
pub const Reference = published_mod.Reference;
pub const NamedReference = published_mod.NamedReference;
pub const Wrapper = published_mod.Wrapper;
pub const WrapperKind = published_mod.WrapperKind;
pub const WrapperArgument = published_mod.WrapperArgument;
pub const FileId = held_early_mod.FileId;
pub const LoadOrder = held_early_mod.LoadOrder;
pub const Atom = find_mod.Atom;
pub const SymbolId = find_mod.SymbolId;
pub const ExprId = find_mod.ExprId;
pub const StmtId = find_mod.StmtId;
pub const FnId = find_mod.FnId;
pub const BinOp = find_mod.BinOp;
pub const Binding = find_mod.Binding;
pub const FindParent = find_mod.FindParent;

pub enum Certainty: u8 {
    Certain,
    MayHoldOtherValues,
}

pub struct HeldFunction {
    definition: FnId,
    closure: FnId,
}

pub union(enum) KnownReference {
    Helper: SymbolId,
    Global: u32,
    Loaded: u32,
    Holder: void,
}

pub struct KnownFunction {
    shape: Shape,
    relies_on_facts: bool,
    names_locked_globals: bool,
    references: std.array_list.Managed(KnownReference),

    static fn init(allocator: std.mem.Allocator, shape: Shape): KnownFunction {
        return KnownFunction{
            shape: shape,
            relies_on_facts: true,
            names_locked_globals: true,
            references: std.array_list.Managed(KnownReference).init(allocator),
        };
    }

    ~init() { _.references.deinit(); }
}

pub struct BindingValues {
    holds_from_the_start: bool,
    certainty: Certainty,
    defined_by: StmtId?,
    functions: std.array_list.Managed(HeldFunction),

    static fn init(allocator: std.mem.Allocator): BindingValues {
        return BindingValues{
            holds_from_the_start: false,
            certainty: .MayHoldOtherValues,
            defined_by: null,
            functions: std.array_list.Managed(HeldFunction).init(allocator),
        };
    }

    ~init() { _.functions.deinit(); }
}

pub struct FnEntry {
    id: FnId,
    func: KnownFunction,

    ~init() { _.func.~init(); }
}

pub struct BindingEntry {
    symbol: SymbolId,
    values: BindingValues,

    ~init() { _.values.~init(); }
}

pub struct ImportedHelperEntry {
    symbol: SymbolId,
    defined_in: FileId,
    function: FnId,
}

pub struct FileHelpers {
    functions: std.array_list.Managed(FnEntry),
    bindings: std.array_list.Managed(BindingEntry),
    imports: std.array_list.Managed(ImportedHelperEntry),
    functions_may_run_early: bool,

    static fn init(allocator: std.mem.Allocator): FileHelpers {
        return FileHelpers{
            functions: std.array_list.Managed(FnEntry).init(allocator),
            bindings: std.array_list.Managed(BindingEntry).init(allocator),
            imports: std.array_list.Managed(ImportedHelperEntry).init(allocator),
            functions_may_run_early: false,
        };
    }

    ~init() {
        for (*f of _.functions.items) f.~init();
        _.functions.deinit();
        for (*b of _.bindings.items) b.~init();
        _.bindings.deinit();
        _.imports.deinit();
    }

    fn hasImports(): bool { return _.imports.items.len > 0; }

    fn setImports(*_, move imports: std.array_list.Managed(ImportedHelperEntry), may_run_early: bool) {
        _.imports.deinit();
        _.imports = move imports;
        _.functions_may_run_early = may_run_early;
    }

    fn function(target: FnId): (*const KnownFunction!)? {
        let lo: usize = 0;
        let hi: usize = _.functions.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.functions.items[mid].id.raw;
            if (cur == target.raw) return unsafe { &_.functions.items[mid].func };
            if (cur < target.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn binding(symbol: SymbolId): (*const BindingValues!)? {
        let lo: usize = 0;
        let hi: usize = _.bindings.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = _.bindings.items[mid].symbol.raw;
            if (cur == symbol.raw) return unsafe { &_.bindings.items[mid].values };
            if (cur < symbol.raw) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    fn importedFunction(symbol: SymbolId): ImportedHelperEntry? {
        for (imp of _.imports.items) {
            if (imp.symbol.raw == symbol.raw) return imp;
        }
        return null;
    }

    fn leaveReplaceableVariables(*_, is_replaceable: *const fn (SymbolId): bool) {
        let write_idx: usize = 0;
        for (read_idx of 0.._.bindings.items.len) {
            if (is_replaceable(_.bindings.items[read_idx].symbol)) {
                _.bindings.items[read_idx].~init();
                continue;
            }
            if (write_idx != read_idx) _.bindings.items[write_idx] = _.bindings.items[read_idx];
            write_idx += 1;
        }
        _.bindings.shrinkRetainingCapacity(write_idx);
    }
}

pub struct FilePrivateStates {
    initialized: bool,
    owner_count: usize,

    static fn empty(): FilePrivateStates {
        return FilePrivateStates{ initialized: false, owner_count: 0 };
    }
}

pub struct PublishedFunction {
    signature_hash: u64,
    shape: Shape,
    text: []const u8,
    references: []const NamedReference,
    origin: []const u8,
}

pub struct StmtSpan {
    id: StmtId,
    start: u32,
    end: u32,
    is_var_or_expr: bool,
    may_run_earlier: bool,
}

pub fn isMadeBehind(statements: []const StmtSpan, defined: StmtId, position: u32): bool {
    let defined_idx: usize? = null;
    for (i of 0..statements.len) {
        if (statements[i].id.raw == defined.raw) {
            defined_idx = i;
            break;
        }
    }
    const before = defined_idx ?? return false;
    const def_stmt = statements[before];
    if (!def_stmt.is_var_or_expr) return false;

    let lo: usize = 0;
    let hi: usize = statements.len;
    while (lo < hi) {
        const mid = (lo + hi) / 2;
        if (statements[mid].start <= position) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    if (lo == 0) return false;
    const behind = lo - 1;
    const around = statements[behind];
    return before < behind
        && position >= around.start
        && position < around.end
        && def_stmt.end <= around.start
        && !around.may_run_earlier;
}

pub fn readsPrivateState(helper: Helper): bool {
    return switch (helper) {
        .ClassPrivateFieldGet,
        .ClassPrivateFieldSet,
        .ClassPrivateFieldIn,
        .AssertClassBrand,
        .PrivateElementAdd => true,
        else => false,
    };
}

pub struct CallQuery {
    callee_symbol: SymbolId?,
    visible_to_eval: bool,
    callee_pos: u32,
    defined_ahead_same_body: bool,
    statements: []const StmtSpan,
}

pub struct KnownHelpers {
    allocator: std.mem.Allocator,
    files: std.array_list.Managed(FileHelpers),
    private_states: std.array_list.Managed(FilePrivateStates),
    binding_names: std.AutoHashMap(u32, void),

    static fn init(allocator: std.mem.Allocator): KnownHelpers {
        return KnownHelpers{
            allocator: allocator,
            files: std.array_list.Managed(FileHelpers).init(allocator),
            private_states: std.array_list.Managed(FilePrivateStates).init(allocator),
            binding_names: std.AutoHashMap(u32, void).init(allocator),
        };
    }

    ~init() {
        for (*f of _.files.items) f.~init();
        _.files.deinit();
        _.private_states.deinit();
        _.binding_names.deinit();
    }

    fn resizeFiles(*_, file_count: usize)! {
        while (_.files.items.len < file_count) {
            _.files.append(FileHelpers.init(_.allocator))?;
        }
    }

    fn keepPrivateStatesInCollections(*_, replaced: []const u32) {
        if (replacesCollectionMethod(replaced)) {
            _.private_states.clearRetainingCapacity();
        }
    }

    fn recordBindingName(*_, name: Atom)! {
        _.binding_names.put(name.raw, {})?;
    }

    fn enablePrivateStates(*_, file_count: usize)! {
        _.private_states.clearRetainingCapacity();
        let i: usize = 0;
        while (i < file_count) : (i += 1) {
            _.private_states.append(FilePrivateStates.empty())?;
        }
    }

    fn leaveReplaceableVariables(*_, is_replaceable: *const fn (FileId, SymbolId): bool) {
        for (index of 0.._.files.items.len) {
            const file_id = FileId{ raw: u32(index) };
            let helpers = &_.files.items[index];
            let write_idx: usize = 0;
            for (read_idx of 0..helpers.bindings.items.len) {
                if (is_replaceable(file_id, helpers.bindings.items[read_idx].symbol)) {
                    helpers.bindings.items[read_idx].~init();
                    continue;
                }
                if (write_idx != read_idx) helpers.bindings.items[write_idx] = helpers.bindings.items[read_idx];
                write_idx += 1;
            }
            helpers.bindings.shrinkRetainingCapacity(write_idx);
        }
    }

    fn hasBindings(): bool { return _.binding_names.count() > 0; }

    fn isBindingName(name: Atom): bool { return _.binding_names.contains(name.raw); }

    fn file(file_id: FileId): (*const FileHelpers!)? {
        const idx = file_id.idx();
        if (idx >= _.files.items.len) return null;
        return unsafe { &_.files.items[idx] };
    }

    fn hasFunctions(file_id: FileId): bool {
        const h = _.file(file_id) ?? return false;
        return unsafe { h.functions.items.len > 0 };
    }

    /// Whether the file has helpers or imports helpers of another file.
    fn mayCallHelpers(file_id: FileId): bool {
        if (_.hasFunctions(file_id)) return true;
        const h = _.file(file_id) ?? return false;
        return unsafe { h.hasImports() };
    }

    fn function(file_id: FileId, fn_id: FnId): (*const KnownFunction!)? {
        const h = _.file(file_id) ?? return null;
        return unsafe { h.function(fn_id) };
    }

    fn binding(file_id: FileId, symbol: SymbolId): (*const BindingValues!)? {
        const h = _.file(file_id) ?? return null;
        return unsafe { h.binding(symbol) };
    }

    fn privateStates(file_id: FileId): (*const FilePrivateStates!)? {
        const idx = file_id.idx();
        if (idx >= _.private_states.items.len) return null;
        return unsafe { &_.private_states.items[idx] };
    }

    fn holdsAtCall(values: *const BindingValues!, query: CallQuery): bool {
        if (unsafe { values.holds_from_the_start }) return true;
        if (unsafe { values.certainty } == .MayHoldOtherValues) return false;
        const def = unsafe { values.defined_by } ?? return false;
        return isMadeBehind(query.statements, def, query.callee_pos);
    }

    fn certainCallee(file_id: FileId, query: CallQuery): (*const KnownFunction!)? {
        const symbol = query.callee_symbol ?? return null;
        const values = _.binding(file_id, symbol) ?? return null;
        if (unsafe { values.functions.items.len } != 1) return null;
        const held = unsafe { values.functions.items[0] };
        const known = _.function(file_id, held.definition) ?? return null;
        if (unsafe { values.holds_from_the_start && known.relies_on_facts }) return known;
        return null;
    }

    /// Like `certainCallee`, where the helper may be one of another file.
    fn knownCalleeInAnyFile(file_id: FileId, query: CallQuery): (*const KnownFunction!)? {
        if (found := _.certainCallee(file_id, query)) return found;
        const symbol = query.callee_symbol ?? return null;
        const h = _.file(file_id) ?? return null;
        const imp = unsafe { h.importedFunction(symbol) } ?? return null;
        return _.function(imp.defined_in, imp.function);
    }

    /// The function that `name` holds for good once its file has run, if all that it calls is known by then.
    fn calleeAfterLoad(file_id: FileId, query: CallQuery): (*const KnownFunction!)? {
        if (query.visible_to_eval) return null;
        const symbol = query.callee_symbol ?? return null;
        const values = _.binding(file_id, symbol) ?? return null;
        if (unsafe { values.certainty } == .MayHoldOtherValues) return null;
        if (unsafe { values.functions.items.len } != 1) return null;
        const held = unsafe { values.functions.items[0] };
        const known = _.function(file_id, held.definition) ?? return null;
        if (!unsafe { known.names_locked_globals }) return null;
        for (kr of unsafe { known.references.items }) {
            switch (kr) {
                .Helper => |helper_sym| {
                    const sub_vals = _.binding(file_id, helper_sym) ?? return null;
                    if (unsafe { sub_vals.certainty } == .MayHoldOtherValues) return null;
                    if (unsafe { sub_vals.functions.items.len } == 0) return null;
                    for (sub_held of unsafe { sub_vals.functions.items }) {
                        const called = _.function(file_id, sub_held.definition) ?? return null;
                        if (!unsafe { called.names_locked_globals && called.references.items.len == 0 }) {
                            return null;
                        }
                    }
                },
                .Global, .Loaded, .Holder => return null,
            }
        }
        return known;
    }

    /// The only function that `callee` ever holds. A call before its initialization throws.
    fn onlyCallee(file_id: FileId, query: CallQuery): (*const KnownFunction!)? {
        if (query.visible_to_eval) return null;
        const symbol = query.callee_symbol ?? return null;
        const values = _.binding(file_id, symbol) ?? return null;
        if (unsafe { values.functions.items.len } != 1) return null;
        const held = unsafe { values.functions.items[0] };
        const known = _.function(file_id, held.definition) ?? return null;
        const is_only = unsafe { values.certainty } != .MayHoldOtherValues
            && held.closure.raw == held.definition.raw;
        if (is_only && unsafe { known.relies_on_facts }) return known;
        return null;
    }

    /// A helper that a statement ahead of the call defines, both of them statements of one body.
    fn calleeDefinedAhead(file_id: FileId, query: CallQuery): (*const KnownFunction!)? {
        if (!query.defined_ahead_same_body) return null;
        const symbol = query.callee_symbol ?? return null;
        const values = _.binding(file_id, symbol) ?? return null;
        if (unsafe { values.functions.items.len } != 1) return null;
        const held = unsafe { values.functions.items[0] };
        const known = _.function(file_id, held.definition) ?? return null;
        if (unsafe { values.certainty } != .MayHoldOtherValues && unsafe { known.relies_on_facts }) {
            return known;
        }
        return null;
    }

    /// A helper that answers a value with a marker before it asks anything else.
    fn calleeReturningMarkedValue(file_id: FileId, query: CallQuery): (*const KnownFunction!)? {
        const symbol = query.callee_symbol ?? return null;
        const values = _.binding(file_id, symbol) ?? return null;
        if (unsafe { values.functions.items.len } != 1) return null;
        const held = unsafe { values.functions.items[0] };
        const known = _.function(file_id, held.definition) ?? return null;
        const tests_marker_first = unsafe { known.shape } == .ImportStarMarkedOrCopied;
        if (unsafe { values.holds_from_the_start } && (unsafe { known.relies_on_facts } || tests_marker_first)) {
            return known;
        }
        return null;
    }
}

fn replacesCollectionMethod(replaced: []const u32): bool {
    * = private_state_mod;
    return replaced.len > 0;
}
