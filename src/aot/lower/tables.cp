// Source: bun-v1.5.0 src/aot/lower/tables.rs | Eco: decouple

import builtins_mod from "../builtins/mod.cp";
import ir_builder from "../ir/builder.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_strings from "../ir/strings.cp";
import ir_types from "../ir/types.cp";
import modules_mod from "../modules/mod.cp";
import layouts_obj from "./layouts/object_types.cp";
import types_mod from "./types.cp";

pub const SourceDialect = builtins_mod.SourceDialect;
pub const BuilderScratch = ir_builder.BuilderScratch;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const PropertyKeyTable = ir_pkeys.PropertyKeyTable;
pub const StringTable = ir_strings.StringTable;
pub const TypeTable = ir_types.TypeTable;
pub const KnownOrders = layouts_obj.KnownOrders;
pub const TypeMemo = types_mod.TypeMemo;

pub const Atom = u32;
pub const FileId = u32;
pub const ModuleRef = u64;
pub const ModuleFailureId = u32;

const TOO_MANY_PLACES: string = "the tasks of a thread give out fewer than 2^32 places in all";

pub struct TableLengths {
    strings: u32 = 0,
    property_keys: u32 = 0,
    types: u32 = 0,
    functions: u32 = 0,
    layouts: u32 = 0,
    variables: u32 = 0,
    modules: u32 = 0,
    module_failures: u32 = 0,
    eval_scopes: u32 = 0,
    data: u32 = 0,
    expected_results: u32 = 0,

    fn max(other: TableLengths): TableLengths {
        return TableLengths{
            strings: @max(_.strings, other.strings),
            property_keys: @max(_.property_keys, other.property_keys),
            types: @max(_.types, other.types),
            functions: @max(_.functions, other.functions),
            layouts: @max(_.layouts, other.layouts),
            variables: @max(_.variables, other.variables),
            modules: @max(_.modules, other.modules),
            module_failures: @max(_.module_failures, other.module_failures),
            eval_scopes: @max(_.eval_scopes, other.eval_scopes),
            data: @max(_.data, other.data),
            expected_results: @max(_.expected_results, other.expected_results),
        };
    }

    fn eql(other: TableLengths): bool {
        return _.strings == other.strings
            && _.property_keys == other.property_keys
            && _.types == other.types
            && _.functions == other.functions
            && _.layouts == other.layouts
            && _.variables == other.variables
            && _.modules == other.modules
            && _.module_failures == other.module_failures
            && _.eval_scopes == other.eval_scopes
            && _.data == other.data
            && _.expected_results == other.expected_results;
    }
}

pub struct UnitTables {
    strings: StringTable,
    property_keys: PropertyKeyTable,
    types: TypeTable,
    function_keys: std.array_list.Managed(FunctionKey),
    layout_keys: std.array_list.Managed(LayoutKey),
    variable_keys: std.array_list.Managed(VariableKey),
    module_keys: std.array_list.Managed(ModuleRef),
    module_failure_keys: std.array_list.Managed(ModuleFailureId),
    eval_scope_count: u32,
    data_count: u32,
    expected_result_count: u32,

    static fn init(allocator: std.mem.Allocator): UnitTables! {
        return UnitTables{
            strings: StringTable.init(allocator),
            property_keys: PropertyKeyTable.init(allocator),
            types: TypeTable.init(allocator)?,
            function_keys: std.array_list.Managed(FunctionKey).init(allocator),
            layout_keys: std.array_list.Managed(LayoutKey).init(allocator),
            variable_keys: std.array_list.Managed(VariableKey).init(allocator),
            module_keys: std.array_list.Managed(ModuleRef).init(allocator),
            module_failure_keys: std.array_list.Managed(ModuleFailureId).init(allocator),
            eval_scope_count: 0,
            data_count: 0,
            expected_result_count: 0,
        };
    }

    ~init() {
        _.function_keys.deinit();
        _.layout_keys.deinit();
        _.variable_keys.deinit();
        _.module_keys.deinit();
        _.module_failure_keys.deinit();
    }

    fn lengths(): TableLengths {
        return TableLengths{
            strings: @as(u32, @intCast(_.strings.len())),
            property_keys: @as(u32, @intCast(_.property_keys.len())),
            types: @as(u32, @intCast(_.types.len())),
            functions: @as(u32, @intCast(_.function_keys.items.len)),
            layouts: @as(u32, @intCast(_.layout_keys.items.len)),
            variables: @as(u32, @intCast(_.variable_keys.items.len)),
            modules: @as(u32, @intCast(_.module_keys.items.len)),
            module_failures: @as(u32, @intCast(_.module_failure_keys.items.len)),
            eval_scopes: _.eval_scope_count,
            data: _.data_count,
            expected_results: _.expected_result_count,
        };
    }

    fn truncate(*_, target: TableLengths) {
        _.strings.truncate(@as(usize, target.strings));
        _.property_keys.truncate(@as(usize, target.property_keys));
        _.types.truncate(@as(usize, target.types));
        _.function_keys.shrinkRetainingCapacity(@as(usize, target.functions));
        _.layout_keys.shrinkRetainingCapacity(@as(usize, target.layouts));
        _.variable_keys.shrinkRetainingCapacity(@as(usize, target.variables));
        _.module_keys.shrinkRetainingCapacity(@as(usize, target.modules));
        _.module_failure_keys.shrinkRetainingCapacity(@as(usize, target.module_failures));
        _.eval_scope_count = @min(_.eval_scope_count, target.eval_scopes);
        _.data_count = @min(_.data_count, target.data);
        _.expected_result_count = @min(_.expected_result_count, target.expected_results);
    }
}

pub struct CommitRecord {
    lengths: TableLengths,
    count: u32,
}

pub struct SharedTables {
    tables_mutex: std.Thread.Mutex,
    tables: UnitTables?,
    commits_mutex: std.Thread.Mutex,
    commits: CommitRecord?,

    static fn init(move unit: UnitTables): SharedTables {
        return SharedTables{
            tables_mutex: std.Thread.Mutex{},
            tables: move unit,
            commits_mutex: std.Thread.Mutex{},
            commits: null,
        };
    }

    ~init() {
        if (_.tables != null) {
            _.tables.?.~init();
            _.tables = null;
        }
    }

    fn take(*_): UnitTables {
        _.tables_mutex.lock();
        defer _.tables_mutex.unlock();
        const taken = _.tables;
        _.tables = null;
        if (taken == null) {
            @panic("the tables are out: a visit has not given them back, or the link has them");
        }
        return taken.?;
    }

    fn put_back(*_, move unit: UnitTables) {
        _.tables_mutex.lock();
        defer _.tables_mutex.unlock();
        std.debug.assert(_.tables == null);
        _.tables = move unit;
    }

    fn note_commit(*_, lengths: TableLengths) {
        _.commits_mutex.lock();
        defer _.commits_mutex.unlock();
        const count: u32 = if (rec := _.commits) rec.count else 0;
        _.commits = CommitRecord{
            lengths: lengths,
            count: count + 1,
        };
    }

    fn count_noted_commits(*_): u32? {
        _.commits_mutex.lock();
        defer _.commits_mutex.unlock();
        if (rec := _.commits) {
            return rec.count;
        }
        return null;
    }

    fn committed_lengths(*_): TableLengths? {
        _.commits_mutex.lock();
        defer _.commits_mutex.unlock();
        if (rec := _.commits) {
            return rec.lengths;
        }
        return null;
    }
}

pub struct Places {
    entries: std.array_list.Managed(u32),
    first: u32,
    count: u32,

    static fn init(allocator: std.mem.Allocator): Places {
        return Places{
            entries: std.array_list.Managed(u32).init(allocator),
            first: 1,
            count: 0,
        };
    }

    ~init() {
        _.entries.deinit();
    }

    fn begin_file(*_) {
        const next_first = std.math.add(u32, _.first, _.count) catch @panic(TOO_MANY_PLACES);
        _.first = next_first;
        _.count = 0;
    }

    fn place(*_, index: usize): usize! {
        if (_.entries.items.len <= index) {
            _.add_entries_up_to(index)?;
        }
        let entry = _.entries.items[index];
        if (entry < _.first) {
            entry = std.math.add(u32, _.first, _.count) catch @panic(TOO_MANY_PLACES);
            _.entries.items[index] = entry;
            _.count += 1;
        }
        return @as(usize, entry - _.first);
    }

    fn add_entries_up_to(*_, index: usize)! {
        const min_len = index + 1;
        const doubled = _.entries.items.len * 2;
        const new_len = @max(min_len, doubled);
        const old_len = _.entries.items.len;
        _.entries.resize(new_len)?;
        @memset(_.entries.items[old_len..new_len], 0);
    }

    fn find(index: usize): usize? {
        if (index >= _.entries.items.len) {
            return null;
        }
        const entry = _.entries.items[index];
        if (entry < _.first) {
            return null;
        }
        return @as(usize, entry - _.first);
    }
}

pub struct LastVisit {
    file: FileId,
    lengths: TableLengths,
}

pub struct TaskState {
    allocator: std.mem.Allocator,
    tables: SharedTables,
    layout_places: Places,
    function_places: Places,
    memo: TypeMemo,
    orders: KnownOrders,
    scratch: BuilderScratch?,
    memo_dialect: SourceDialect?,
    atoms: std.AutoHashMap(Atom, StringId),
    atom_keys: std.AutoHashMap(Atom, PropertyKeyId),
    visit: u32,
    last_visit: LastVisit?,

    static fn init(allocator: std.mem.Allocator): TaskState! {
        const unit = UnitTables.init(allocator)?;
        return TaskState{
            allocator: allocator,
            tables: SharedTables.init(move unit),
            layout_places: Places.init(allocator),
            function_places: Places.init(allocator),
            memo: TypeMemo.init(allocator),
            orders: KnownOrders.init(allocator),
            scratch: null,
            memo_dialect: null,
            atoms: std.AutoHashMap(Atom, StringId).init(allocator),
            atom_keys: std.AutoHashMap(Atom, PropertyKeyId).init(allocator),
            visit: 0,
            last_visit: null,
        };
    }

    ~init() {
        _.atoms.deinit();
        _.atom_keys.deinit();
    }

    fn begin_file_of(*_, dialect: SourceDialect) {
        const prev = _.memo_dialect;
        _.memo_dialect = dialect;
        if (filled_by := prev) {
            if (filled_by != dialect) {
                _.memo = TypeMemo.init(_.allocator);
            }
        }
    }

    fn roll_back(*_, target: TableLengths, finders: auto) {
        let unit = _.tables.take();
        const cur_len = unit.lengths();
        std.debug.assert(cur_len.max(target).eql(cur_len));
        unit.truncate(target);
        _.tables.put_back(move unit);
        finders.truncate(target);

        let drop_atoms = std.array_list.Managed(Atom).init(_.allocator);
        defer drop_atoms.deinit();
        let a_it = _.atoms.iterator();
        while (entry := a_it.next()) {
            if (entry.value_ptr.*.to_word() >= target.strings) {
                drop_atoms.append(entry.key_ptr.*) catch unreachable;
            }
        }
        for (k of drop_atoms.items) {
            * = _.atoms.remove(k);
        }

        let drop_keys = std.array_list.Managed(Atom).init(_.allocator);
        defer drop_keys.deinit();
        let k_it = _.atom_keys.iterator();
        while (entry := k_it.next()) {
            if (entry.value_ptr.*.to_word() >= target.property_keys) {
                drop_keys.append(entry.key_ptr.*) catch unreachable;
            }
        }
        for (k of drop_keys.items) {
            * = _.atom_keys.remove(k);
        }

        _.memo.forget_types_from(target.types);
    }

    fn hand_on(move _, finders: auto): TaskState? {
        const committed_opt = _.tables.committed_lengths();
        if (committed_opt == null) {
            return null;
        }
        const committed = committed_opt.?;
        let next = TaskState{
            allocator: _.allocator,
            tables: move _.tables,
            layout_places: move _.layout_places,
            function_places: move _.function_places,
            memo: _.memo.hand_on(),
            orders: _.orders.hand_on(),
            scratch: _.scratch,
            memo_dialect: null,
            atoms: _.atoms,
            atom_keys: _.atom_keys,
            visit: _.visit,
            last_visit: null,
        };
        const unit = next.tables.take();
        const ends_with_lost_visit = !unit.lengths().eql(committed);
        next.tables.put_back(move unit);
        if (ends_with_lost_visit) {
            next.roll_back(committed, finders);
        }
        return next;
    }
}

pub fn take_task_state(allocator: std.mem.Allocator, checker: auto): TaskState {
    if (kept := checker.take_lowering_state(TaskState)) {
        return kept;
    }
    if (last := checker.take_last_task_lowering_state(TaskState)) {
        return last;
    }
    return TaskState.init(allocator) catch unreachable;
}

pub fn put_back_task_state(checker: auto, move state: TaskState) {
    checker.put_lowering_state(move state);
}

pub fn verify_places_behavior(allocator: std.mem.Allocator): bool! {
    let places = Places.init(allocator);
    places.begin_file();
    if (places.find(7) != null) {
        return false;
    }
    const p0 = places.place(7)?;
    const p1 = places.place(2)?;
    const p2 = places.place(7)?;
    if (p0 != 0 || p1 != 1 || p2 != 0) {
        return false;
    }
    if (places.find(7) != 0 || places.find(2) != 1) {
        return false;
    }
    if (places.find(3) != null || places.find(8) != null) {
        return false;
    }
    places.begin_file();
    if (places.find(7) != null || places.find(2) != null) {
        return false;
    }
    const q0 = places.place(2)?;
    const q1 = places.place(7)?;
    if (q0 != 0 || q1 != 1) {
        return false;
    }
    places.begin_file();
    places.begin_file();
    if (places.find(2) != null) {
        return false;
    }
    return (places.place(9)?) == 0;
}

pub fn verify_table_lengths_max(): bool {
    const first = TableLengths{ strings: 3, types: 20 };
    const second = TableLengths{ strings: 5, types: 17, data: 1 };
    const expected = TableLengths{ strings: 5, types: 20, data: 1 };
    return first.max(second).eql(expected) && second.max(first).eql(expected);
}
