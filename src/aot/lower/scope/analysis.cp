// Source: bun-v1.5.0 src/aot/lower/scope/analysis.rs | Eco: decouple

import ir_generated from "../../ir/generated.cp";
import ir_keys from "../../ir/keys.cp";

pub const FunctionFlags = ir_generated.FunctionFlags;
pub const FunctionKey = ir_keys.FunctionKey;
pub const VariableKey = ir_keys.VariableKey;

pub const ExprId = u32;
pub const FileId = u32;
pub const FnId = u32;
pub const MemberId = u32;
pub const ScopeId = u32;
pub const StmtId = u32;
pub const SymbolId = u32;

pub enum Order: i8 { Less = -1, Equal = 0, Greater = 1 }

pub struct SlotOrder {
    tag: u8,
    id: u32,

    fn compare(other: SlotOrder): Order {
        if (_.tag != other.tag) return if (_.tag < other.tag) Order.Less else Order.Greater;
        if (_.id != other.id) return if (_.id < other.id) Order.Less else Order.Greater;
        return Order.Equal;
    }

    fn eql(other: SlotOrder): bool { return _.tag == other.tag && _.id == other.id; }
}

pub struct ScopeSlotRef {
    tag: u8,
    payload_id: u32,

    fn order(): SlotOrder { return SlotOrder{ tag: _.tag, id: _.payload_id }; }
    fn compare(other: ScopeSlotRef): Order { return _.order().compare(other.order()); }
    fn eql(other: ScopeSlotRef): bool { return _.tag == other.tag && _.payload_id == other.payload_id; }
}

pub struct BindingNumberKey {
    is_slot: bool,
    primary: u32,
    slot_tag: u8,
    slot_id: u32,

    fn compare(other: BindingNumberKey): Order {
        if (_.is_slot != other.is_slot) return if (!_.is_slot) Order.Less else Order.Greater;
        if (_.primary != other.primary) return if (_.primary < other.primary) Order.Less else Order.Greater;
        if (_.slot_tag != other.slot_tag) return if (_.slot_tag < other.slot_tag) Order.Less else Order.Greater;
        if (_.slot_id != other.slot_id) return if (_.slot_id < other.slot_id) Order.Less else Order.Greater;
        return Order.Equal;
    }
}

pub struct SlotBinding { scope: ScopeId, slot: ScopeSlotRef }

pub union(enum) BindingRef {
    Symbol: SymbolId,
    Slot: SlotBinding,

    fn number_key(): BindingNumberKey {
        return switch (_.*) {
            .Symbol symbol => BindingNumberKey{ is_slot: false, primary: symbol, slot_tag: 0, slot_id: 0 },
            .Slot s => blk: {
                const ord = s.slot.order();
                break :blk BindingNumberKey{ is_slot: true, primary: s.scope, slot_tag: ord.tag, slot_id: ord.id };
            },
        };
    }

    fn compare(other: BindingRef): Order {
        return switch (_.*) {
            .Symbol a => switch (other) {
                .Symbol b => if (a < b) Order.Less else if (a > b) Order.Greater else Order.Equal,
                .Slot => Order.Less,
            },
            .Slot => _.compare_with_slot(other),
        };
    }

    fn compare_with_slot(other: BindingRef): Order {
        return switch (_.*) {
            .Symbol a => switch (other) {
                .Symbol b => if (a < b) Order.Less else if (a > b) Order.Greater else Order.Equal,
                .Slot => Order.Less,
            },
            .Slot sa => switch (other) {
                .Symbol => Order.Greater,
                .Slot sb => if (sa.scope != sb.scope)
                    if (sa.scope < sb.scope) Order.Less else Order.Greater
                else
                    sa.slot.compare(sb.slot),
            },
        };
    }

    fn eql(other: BindingRef): bool { return _.compare(other) == Order.Equal; }

    fn is_listed_in(symbols: []const SymbolId): bool {
        return switch (_.*) {
            .Symbol symbol => symbols.len > 0 && binary_search_u32(symbols, symbol) != null,
            .Slot => false,
        };
    }
}

pub struct MappedArgumentInfo { unit_tag: u8, unit_id: u32, index: u32 }

pub union(enum) BindingForm {
    NotAValue,
    Import,
    Callee: FnId,
    MappedArgument: MappedArgumentInfo,
    ContainerMember: SymbolId,
    Stored,
}

pub struct FieldStorage { scope: ScopeId, field: u32 }

pub union(enum) Storage {
    Local,
    Field: FieldStorage,
    Variable: VariableKey,
    Instance: u32,
}

pub struct Placement {
    storage: Storage = Storage.Local,
    has_local: bool = true,
    is_immutable: bool = false,
    is_shared: bool = false,

    static fn local(): Placement {
        return Placement{ storage: Storage.Local, has_local: true, is_immutable: false, is_shared: false };
    }
}

pub enum ArgumentsObject: u8 { None, Unmapped, Mapped }

pub struct ArgumentsObjects {
    file: ArgumentsObject = ArgumentsObject.None,
    functions: std.array_list.Managed(ArgumentsObject),
    fields: std.array_list.Managed(MemberId),

    static fn init(allocator: std.mem.Allocator): ArgumentsObjects {
        return ArgumentsObjects{
            file: ArgumentsObject.None,
            functions: std.array_list.Managed(ArgumentsObject).init(allocator),
            fields: std.array_list.Managed(MemberId).init(allocator),
        };
    }

    ~init() {
        _.functions.deinit();
        _.fields.deinit();
    }

    fn get_for_file(): ArgumentsObject { return _.file; }

    fn get_for_function(function: FnId): ArgumentsObject {
        const idx: usize = function;
        return if (idx < _.functions.items.len) _.functions.items[idx] else ArgumentsObject.None;
    }

    fn get_for_field(member: MemberId): ArgumentsObject {
        return if (binary_search_u32(_.fields.items, member) != null) ArgumentsObject.Unmapped else ArgumentsObject.None;
    }
}

pub struct GroupedEntry<T> { group: usize, item: T }

pub struct GroupedList<T> {
    starts: std.array_list.Managed(u32),
    items: std.array_list.Managed(T),

    static fn initEmpty(allocator: std.mem.Allocator): GroupedList<T> {
        return GroupedList<T>{
            starts: std.array_list.Managed(u32).init(allocator),
            items: std.array_list.Managed(T).init(allocator),
        };
    }

    static fn build(
        allocator: std.mem.Allocator,
        group_count: usize,
        entries: []const GroupedEntry<T>,
    ): GroupedList<T>! {
        if (entries.len == 0) return GroupedList<T>.initEmpty(allocator);
        let starts = std.array_list.Managed(u32).init(allocator);
        errdefer starts.deinit();
        let i: usize = 0;
        while (i <= group_count) : (i += 1) starts.append(0)?;
        for (entry of entries) starts.items[entry.group + 1] += 1;
        let total: u32 = 0;
        let s_idx: usize = 0;
        while (s_idx < starts.items.len) : (s_idx += 1) {
            total += starts.items[s_idx];
            starts.items[s_idx] = total;
        }
        let items = std.array_list.Managed(T).init(allocator);
        errdefer items.deinit();
        for (entry of entries) items.append(entry.item)?;
        for (entry of entries) {
            const pos: usize = starts.items[entry.group];
            items.items[pos] = entry.item;
            starts.items[entry.group] += 1;
        }
        let shift = group_count;
        while (shift > 0) : (shift -= 1) starts.items[shift] = starts.items[shift - 1];
        starts.items[0] = 0;
        return GroupedList<T>{ starts: starts, items: items };
    }

    ~init() {
        _.starts.deinit();
        _.items.deinit();
    }

    fn get(group: usize): []const T {
        if (group + 1 >= _.starts.items.len) return [];
        const start: usize = _.starts.items[group];
        const end: usize = _.starts.items[group + 1];
        return _.items.items[start..end];
    }
}

pub struct CaptureRange {
    start: u32,
    end: u32,
    fn len(): usize { return usize(_.end - _.start); }
}

pub struct FunctionSummary {
    key: FunctionKey,
    entry_flags: FunctionFlags,
    undeclared_parameters: u32,
    captures: CaptureRange,
}

pub struct LoopStores {
    statements: std.array_list.Managed(StmtId),
    stored: GroupedList<BindingRef>,

    static fn init(allocator: std.mem.Allocator): LoopStores {
        return LoopStores{
            statements: std.array_list.Managed(StmtId).init(allocator),
            stored: GroupedList<BindingRef>.initEmpty(allocator),
        };
    }

    ~init() {
        _.statements.deinit();
        _.stored.~init();
    }
}

pub struct StoresUnderHandlers {
    statements: std.array_list.Managed(StmtId),
    stored: GroupedList<BindingRef>,

    static fn init(allocator: std.mem.Allocator): StoresUnderHandlers {
        return StoresUnderHandlers{
            statements: std.array_list.Managed(StmtId).init(allocator),
            stored: GroupedList<BindingRef>.initEmpty(allocator),
        };
    }

    ~init() {
        _.statements.deinit();
        _.stored.~init();
    }
}

pub struct ExprFnPair { expr: ExprId, function: FnId }
pub struct SymbolFnPair { symbol: SymbolId, function: FnId }
pub struct StmtSymbolPair { stmt: StmtId, symbol: SymbolId }
pub struct SlotPlacementEntry { key: SlotBinding, placement: Placement }
pub struct MemberKeyPair { member: MemberId, key: FunctionKey }
pub struct HolderEntry { function: FunctionKey, symbol: SymbolId }
pub struct RegistryEntry { scope: ScopeId, binding: BindingRef }
pub struct CaptureEntry { is_environment: bool, scope: ScopeId, binding: BindingRef }

pub struct ScopeAnalysis {
    file: FileId,
    max_captures: usize,
    forms: std.array_list.Managed(BindingForm),
    use_counts: std.array_list.Managed(u8),
    calls_by_name: std.array_list.Managed(ExprFnPair),
    made_at_first_read: std.array_list.Managed(SymbolFnPair),
    is_made_at_first_read: std.array_list.Managed(bool),
    created_at_each_read: std.array_list.Managed(SymbolId),
    functions_created_before_loops: std.array_list.Managed(StmtSymbolPair),
    functions_calling_themselves: std.array_list.Managed(FnId),
    names_called: std.array_list.Managed(SymbolId),
    symbol_placements: std.array_list.Managed(Placement),
    slot_placements: std.array_list.Managed(SlotPlacementEntry),
    symbols_declared_at_module_level: std.array_list.Managed(SymbolId),
    bindings_declared_in_front_of_scopes: std.array_list.Managed(u32),
    lexical_owners: std.array_list.Managed(ScopeId),
    bindings: GroupedList<BindingRef>,
    environment_fields: GroupedList<BindingRef>,
    hoisted_functions: GroupedList<SymbolFnPair>,
    initial_functions: std.array_list.Managed(SymbolFnPair),
    switch_scopes: std.array_list.Managed(ScopeId),
    functions: std.array_list.Managed(FunctionSummary),
    summaries_of_source_functions: std.array_list.Managed(u32),
    captures: std.array_list.Managed(CaptureEntry),
    arguments_objects: ArgumentsObjects,
    functions_that_name_arguments_once: std.array_list.Managed(FnId),
    loops: LoopStores,
    tries: StoresUnderHandlers,
    field_initializers: std.array_list.Managed(MemberKeyPair),
    initialized_holders: std.array_list.Managed(HolderEntry),
    registries: std.array_list.Managed(RegistryEntry),
    has_wrapper_params: bool = false,

    ~init() {
        _.forms.deinit();
        _.use_counts.deinit();
        _.calls_by_name.deinit();
        _.made_at_first_read.deinit();
        _.is_made_at_first_read.deinit();
        _.created_at_each_read.deinit();
        _.functions_created_before_loops.deinit();
        _.functions_calling_themselves.deinit();
        _.names_called.deinit();
        _.symbol_placements.deinit();
        _.slot_placements.deinit();
        _.symbols_declared_at_module_level.deinit();
        _.bindings_declared_in_front_of_scopes.deinit();
        _.lexical_owners.deinit();
        _.bindings.~init();
        _.environment_fields.~init();
        _.hoisted_functions.~init();
        _.initial_functions.deinit();
        _.switch_scopes.deinit();
        _.functions.deinit();
        _.summaries_of_source_functions.deinit();
        _.captures.deinit();
        _.arguments_objects.~init();
        _.functions_that_name_arguments_once.deinit();
        _.loops.~init();
        _.tries.~init();
        _.field_initializers.deinit();
        _.initialized_holders.deinit();
        _.registries.deinit();
    }

    fn form(symbol: SymbolId): BindingForm {
        const idx: usize = symbol;
        return if (idx < _.forms.items.len) _.forms.items[idx] else BindingForm.NotAValue;
    }

    fn is_named_once(symbol: SymbolId): bool {
        const idx: usize = symbol;
        return idx < _.use_counts.items.len && _.use_counts.items[idx] == 1 && binary_search_u32(_.names_called.items, symbol) == null;
    }

    fn is_never_named(symbol: SymbolId): bool {
        const idx: usize = symbol;
        return idx < _.use_counts.items.len && _.use_counts.items[idx] == 0;
    }

    /// The function that the name is declared as, where its function object is made by whoever reads the name first.
    fn is_created_at_each_read(symbol: SymbolId): bool {
        return binary_search_u32(_.created_at_each_read.items, symbol) != null;
    }

    fn function_made_at_first_read(symbol: SymbolId): FnId? {
        const idx: usize = symbol;
        if (idx >= _.is_made_at_first_read.items.len || !_.is_made_at_first_read.items[idx]) return null;
        return find_symbol_fn(_.made_at_first_read.items, symbol);
    }

    fn functions_created_before_loop(statement: StmtId): []const StmtSymbolPair {
        const list = _.functions_created_before_loops.items;
        let first: usize = 0;
        while (first < list.len && list[first].stmt < statement) : (first += 1) {}
        let end = first;
        while (end < list.len && list[end].stmt <= statement) : (end += 1) {}
        return list[first..end];
    }

    fn calls_itself(function: FnId): bool {
        return binary_search_u32(_.functions_calling_themselves.items, function) != null;
    }

    fn function_called_by_name(call: ExprId): FnId? {
        const calls = _.calls_by_name.items;
        let lo: usize = 0;
        let hi: usize = calls.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (calls[mid].expr == call) return calls[mid].function;
            if (calls[mid].expr < call) { lo = mid + 1; } else { hi = mid; }
        }
        return null;
    }

    fn placement(binding: BindingRef): Placement? {
        return switch (binding) {
            .Symbol symbol => blk: {
                const idx: usize = symbol;
                if (idx >= _.forms.items.len) break :blk null;
                break :blk switch (_.forms.items[idx]) {
                    .Stored => _.symbol_placements.items[idx],
                    else => null,
                };
            },
            .Slot s => find_slot_placement(_.slot_placements.items, s),
        };
    }

    fn scope_bindings(scope: ScopeId): []const BindingRef { return _.bindings.get(scope); }
    fn scope_environment_fields(scope: ScopeId): []const BindingRef { return _.environment_fields.get(scope); }
    fn bindings_declared_in_front_of(scope: ScopeId): u32 { return _.bindings_declared_in_front_of_scopes.items[scope]; }
    fn number_of_symbols_at_module_level(): u32 { return u32(_.symbols_declared_at_module_level.items.len); }
    fn has_environment(scope: ScopeId): bool { return _.scope_environment_fields(scope).len > 0; }
    fn scope_hoisted_functions(scope: ScopeId): []const SymbolFnPair { return _.hoisted_functions.get(scope); }
    fn initial_function(symbol: SymbolId): FnId? { return find_symbol_fn(_.initial_functions.items, symbol); }
    fn list_registries(): []const RegistryEntry { return _.registries.items; }
    fn has_wrapper_parameters(): bool { return _.has_wrapper_params; }

    fn place_at_module_level(symbol: SymbolId): u32? {
        if (idx := binary_search_u32(_.symbols_declared_at_module_level.items, symbol)) return u32(idx);
        return null;
    }

    fn is_switch_scope(scope: ScopeId): bool {
        return _.switch_scopes.items.len > 0 && binary_search_u32(_.switch_scopes.items, scope) != null;
    }

    fn function_captures(key: FunctionKey): []const CaptureEntry {
        const func = _.find_function(key) ?? return [];
        return _.captures.items[func.captures.start..func.captures.end];
    }

    fn packed_captures(key: FunctionKey): u32? {
        const func = _.find_function(key) ?? return null;
        return if (func.captures.len() > _.max_captures) func.captures.start else null;
    }

    fn entry_flags(key: FunctionKey): FunctionFlags {
        if (func := _.find_function(key)) return func.entry_flags;
        return FunctionFlags.empty();
    }

    fn undeclared_parameters(key: FunctionKey): u32 {
        if (func := _.find_function(key)) return func.undeclared_parameters;
        return 0;
    }

    fn names_arguments_once(function: FnId): bool {
        return binary_search_u32(_.functions_that_name_arguments_once.items, function) != null;
    }

    fn stored_in_loop(statement: StmtId): []const BindingRef {
        return _.loops.stored.get(binary_search_u32(_.loops.statements.items, statement).?);
    }

    fn stored_under_handlers(statement: StmtId): []const BindingRef {
        if (idx := binary_search_u32(_.tries.statements.items, statement)) return _.tries.stored.get(idx);
        return [];
    }

    fn lexical_owner(scope: ScopeId): ScopeId {
        const idx: usize = scope;
        return if (idx < _.lexical_owners.items.len) _.lexical_owners.items[idx] else scope;
    }

    fn find_function(key: FunctionKey): FunctionSummary? {
        switch (key) {
            .Source source => {
                if (source.file == _.file) {
                    const fn_idx: usize = source.function;
                    if (fn_idx >= _.summaries_of_source_functions.items.len) return null;
                    const summary_idx: usize = _.summaries_of_source_functions.items[fn_idx];
                    return if (summary_idx < _.functions.items.len) _.functions.items[summary_idx] else null;
                }
            }
            else => {},
        }
        if (_.functions.items.len > 0 && _.functions.items[0].key.eql(key)) return _.functions.items[0];
        return _.find_function_by_key(key);
    }

    fn find_function_by_key(key: FunctionKey): FunctionSummary? {
        for (summary of _.functions.items) {
            if (summary.key.eql(key)) return summary;
        }
        return null;
    }
}

pub fn binary_search_u32(slice: []const u32, target: u32): usize? {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (slice[mid] == target) return mid;
        if (slice[mid] < target) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn find_symbol_fn(entries: []const SymbolFnPair, symbol: SymbolId): FnId? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (entries[mid].symbol == symbol) return entries[mid].function;
        if (entries[mid].symbol < symbol) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn find_slot_placement(entries: []const SlotPlacementEntry, target: SlotBinding): Placement? {
    let lo: usize = 0;
    let hi: usize = entries.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = entries[mid].key;
        const cmp = if (entry.scope != target.scope)
            if (entry.scope < target.scope) Order.Less else Order.Greater
        else
            entry.slot.compare(target.slot);
        if (cmp == Order.Equal) return entries[mid].placement;
        if (cmp == Order.Less) { lo = mid + 1; } else { hi = mid; }
    }
    return null;
}

fn compare_u32(ctx: void, a: u32, b: u32): bool {
    * = ctx;
    return a < b;
}

pub fn sort_unique_u32(list: *std.array_list.Managed(u32)) {
    if (list.items.len <= 1) return;
    const empty_ctx: void = undefined;
    std.mem.sort(u32, list.items, empty_ctx, compare_u32);
    let write_idx: usize = 1;
    let read_idx: usize = 1;
    while (read_idx < list.items.len) : (read_idx += 1) {
        if (list.items[read_idx] != list.items[write_idx - 1]) {
            list.items[write_idx] = list.items[read_idx];
            write_idx += 1;
        }
    }
    list.items.len = write_idx;
}

pub fn sort_unique_and_list_unrepeated_u32(
    allocator: std.mem.Allocator,
    list: *std.array_list.Managed(u32),
): std.array_list.Managed(u32)! {
    let unrepeated = std.array_list.Managed(u32).init(allocator);
    errdefer unrepeated.deinit();
    if (list.items.len == 0) return unrepeated;
    const empty_ctx: void = undefined;
    std.mem.sort(u32, list.items, empty_ctx, compare_u32);
    let write_idx: usize = 0;
    let i: usize = 0;
    while (i < list.items.len) {
        const val = list.items[i];
        let j = i + 1;
        while (j < list.items.len && list.items[j] == val) : (j += 1) {}
        if (j - i == 1) unrepeated.append(val)?;
        list.items[write_idx] = val;
        write_idx += 1;
        i = j;
    }
    list.items.len = write_idx;
    return unrepeated;
}
