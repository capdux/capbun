// Source: bun-v1.5.0 src/aot/lower/fragment.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_gen from "../ir/generated.cp";
import ir_ids from "../ir/ids.cp";
import ir_keys from "../ir/keys.cp";
import ir_pkeys from "../ir/property_keys.cp";
import ir_strings from "../ir/strings.cp";
import ir_types from "../ir/types.cp";
import convert_mod from "./convert.cp";
import layouts_mod from "./layouts.cp";
import tables_mod from "./tables.cp";

pub const BuiltinId = builtins_id.BuiltinId;
pub const Data = ir_gen.Data;
pub const DeclaredRecord = ir_gen.DeclaredRecord;
pub const EvalScope = ir_gen.EvalScope;
pub const ExpectedResult = ir_gen.ExpectedResult;
pub const Field = ir_gen.Field;
pub const Function = ir_gen.Function;
pub const FunctionRole = ir_gen.FunctionRole;
pub const FunctionVisibility = ir_gen.FunctionVisibility;
pub const Layout = ir_gen.Layout;
pub const LayoutFlags = ir_gen.LayoutFlags;
pub const ModuleInstance = ir_gen.ModuleInstance;
pub const ModuleLink = ir_gen.ModuleLink;
pub const RuntimeFunctionEntry = ir_gen.RuntimeFunctionEntry;
pub const SourcePositions = ir_gen.SourcePositions;
pub const SourceRange = ir_gen.SourceRange;
pub const Variable = ir_gen.Variable;

pub const DataId = ir_ids.DataId;
pub const EvalScopeId = ir_ids.EvalScopeId;
pub const ExpectedResultId = ir_ids.ExpectedResultId;
pub const FunctionId = ir_ids.FunctionId;
pub const LayoutId = ir_ids.LayoutId;
pub const ModuleFailureId = ir_ids.ModuleFailureId;
pub const ModuleId = ir_ids.ModuleId;
pub const PropertyKeyId = ir_ids.PropertyKeyId;
pub const StringId = ir_ids.StringId;
pub const TypeId = ir_ids.TypeId;
pub const VariableId = ir_ids.VariableId;

pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const PropertyKeyTable = ir_pkeys.PropertyKeyTable;
pub const StringTable = ir_strings.StringTable;
pub const TypeTable = ir_types.TypeTable;

pub const FamilyFacts = convert_mod.FamilyFacts;
pub const ObjectTypeKey = layouts_mod.ObjectTypeKey;
pub const TableLengths = tables_mod.TableLengths;
pub const TaskState = tables_mod.TaskState;
pub const UnitTables = tables_mod.UnitTables;

pub const Atom = u32;
pub const CheckerTypeId = u32;
pub const FileId = u32;
pub const ModuleRef = u32;
pub const TypeIdentity = u32;

pub struct AppendedText {
    start: u32,
    call_at: u32,
}

pub struct ModuleFragment {
    body: FunctionId?,
    data: DataId?,
    positions: SourcePositions,
    throws_at_load: bool,
    appended_texts: std.array_list.Managed(AppendedText),
    files_named_without_load: std.array_list.Managed(FileId),

    static fn init(allocator: std.mem.Allocator): ModuleFragment {
        return ModuleFragment{
            body: null,
            data: null,
            positions: SourcePositions.init(allocator),
            throws_at_load: false,
            appended_texts: std.array_list.Managed(AppendedText).init(allocator),
            files_named_without_load: std.array_list.Managed(FileId).init(allocator),
        };
    }

    ~init() {
        _.files_named_without_load.deinit();
        _.appended_texts.deinit();
        _.positions.deinit();
    }
}

pub enum UnknownParentKind {
    Parameter,
    Other,
}

pub struct NameOfHeir {
    heir: LayoutId,
    parent: UnknownParentKind,
    name: PropertyKeyId,

    fn eql(other: NameOfHeir): bool {
        return _.heir.to_word() == other.heir.to_word()
            && _.parent == other.parent
            && _.name.to_word() == other.name.to_word();
    }

    fn less_than(other: NameOfHeir): bool {
        if (_.heir.to_word() != other.heir.to_word()) {
            return _.heir.to_word() < other.heir.to_word();
        }
        const a_param: u8 = if (_.parent == UnknownParentKind.Parameter) 1 else 0;
        const b_param: u8 = if (other.parent == UnknownParentKind.Parameter) 1 else 0;
        if (a_param != b_param) {
            return a_param < b_param;
        }
        return _.name.to_word() < other.name.to_word();
    }
}

pub struct FunctionEntry {
    id: FunctionId,
    function: Function,
}

pub struct LayoutEntry {
    id: LayoutId,
    layout: Layout,
}

pub struct ObjectTypeEntry {
    index: u32,
    key: ObjectTypeKey,
}

pub struct SaidKeyEntry {
    names: TypeIdentity,
    key: ObjectTypeKey,
}

pub struct VariableEntry {
    id: VariableId,
    variable: Variable,
}

pub struct EvalScopeEntry {
    id: EvalScopeId,
    scope: EvalScope,
}

pub struct DataEntry {
    id: DataId,
    data: Data,
}

pub struct ExpectedResultEntry {
    id: ExpectedResultId,
    expected: ExpectedResult,
}

pub struct LayoutEdge {
    layout: LayoutId,
    supertype: LayoutId,
}

pub struct FunctionEdge {
    source: FunctionId,
    target: FunctionId,
}

pub struct BuiltinMemberEntry {
    function: FunctionId,
    builtin: BuiltinId,
}

pub struct OtherPartLayoutDecl {
    flags: LayoutFlags,
    constructor: FunctionId?,
}

pub struct OwnerBehindImport {
    imported: FileId,
    owner: FileId,
}

pub struct Fragment {
    file: FileId,
    is_checked: bool,
    lengths: TableLengths,
    functions: std.array_list.Managed(FunctionEntry),
    layouts: std.array_list.Managed(LayoutEntry),
    object_types: std.array_list.Managed(ObjectTypeEntry),
    said_types: std.array_list.Managed(CheckerTypeId),
    said_keys: std.array_list.Managed(SaidKeyEntry),
    layouts_named_by_code: std.array_list.Managed(LayoutId),
    allocated_layouts: std.array_list.Managed(LayoutId),
    names_of_heirs: std.array_list.Managed(NameOfHeir),
    written_keys: std.array_list.Managed(PropertyKeyId),
    read_keys: std.array_list.Managed(PropertyKeyId),
    keys_laid_by_descriptors: std.array_list.Managed(PropertyKeyId),
    keys_written_by_parsers: std.array_list.Managed(PropertyKeyId),
    variables: std.array_list.Managed(VariableEntry),
    eval_scopes: std.array_list.Managed(EvalScopeEntry),
    data: std.array_list.Managed(DataEntry),
    expected_results: std.array_list.Managed(ExpectedResultEntry),
    declared_records: std.array_list.Managed(DeclaredRecord),
    module_instances: std.array_list.Managed(ModuleInstance),
    module_links: std.array_list.Managed(ModuleLink),
    supertype_edges: std.array_list.Managed(LayoutEdge),
    function_type_edges: std.array_list.Managed(FunctionEdge),
    builtin_members: std.array_list.Managed(BuiltinMemberEntry),
    family_facts: FamilyFacts,
    runtime_functions: std.array_list.Managed(RuntimeFunctionEntry),
    module: ModuleFragment,

    ~init() {
        _.module.~init();
        _.runtime_functions.deinit();
        _.family_facts.~init();
        _.builtin_members.deinit();
        _.function_type_edges.deinit();
        _.supertype_edges.deinit();
        _.module_links.deinit();
        _.module_instances.deinit();
        _.declared_records.deinit();
        _.expected_results.deinit();
        _.data.deinit();
        _.eval_scopes.deinit();
        _.variables.deinit();
        _.keys_written_by_parsers.deinit();
        _.keys_laid_by_descriptors.deinit();
        _.read_keys.deinit();
        _.written_keys.deinit();
        _.names_of_heirs.deinit();
        _.allocated_layouts.deinit();
        _.layouts_named_by_code.deinit();
        _.said_keys.deinit();
        _.said_types.deinit();
        _.object_types.deinit();
        _.layouts.deinit();
        _.functions.deinit();
    }

    fn remap_code(*_, ids: auto) {
        const map = ids.as_map();
        for (*entry of _.functions.items) {
            if (entry.function.role != FunctionRole.Signature) {
                entry.function.remap_ids(map);
            }
        }
        for (*entry of _.layouts.items) {
            entry.layout.remap_ids(map);
        }
    }
}

pub fn KeyTable(comptime K: type): type {
    return struct {
        ids: std.AutoHashMap(K, u32),
        keys: std.array_list.Managed(K),
        named_in: std.array_list.Managed(u32),
        defined_in: std.array_list.Managed(u32),

        static fn init(allocator: std.mem.Allocator): @This() {
            return @This(){
                ids: std.AutoHashMap(K, u32).init(allocator),
                keys: std.array_list.Managed(K).init(allocator),
                named_in: std.array_list.Managed(u32).init(allocator),
                defined_in: std.array_list.Managed(u32).init(allocator),
            };
        }

        ~init() {
            _.defined_in.deinit();
            _.named_in.deinit();
            _.keys.deinit();
            _.ids.deinit();
        }

        fn with_keys(*_, move keys: std.array_list.Managed(K)) {
            std.debug.assert(_.keys.items.len == 0);
            std.debug.assert(_.ids.count() == keys.items.len);
            std.debug.assert(_.named_in.items.len == keys.items.len);
            std.debug.assert(_.defined_in.items.len == keys.items.len);
            _.keys.deinit();
            _.keys = move keys;
        }

        fn number(*_, key: K): u32 {
            if (existing := _.ids.get(key)) {
                return existing;
            }
            const id: u32 = u32(_.keys.items.len);
            _.ids.put(key, id) catch unreachable;
            _.keys.append(key) catch unreachable;
            _.named_in.append(0) catch unreachable;
            _.defined_in.append(0) catch unreachable;
            return id;
        }

        fn name(*_, idx: usize, visit: u32): bool {
            const prev = _.named_in.items[idx];
            _.named_in.items[idx] = visit;
            return prev != visit;
        }

        fn declare(*_, key: K, visit: u32): u32 {
            const id = _.number(key);
            * = _.name(usize(id), visit);
            return id;
        }

        fn is_named(idx: usize, visit: u32): bool {
            if (idx >= _.named_in.items.len) {
                return false;
            }
            return _.named_in.items[idx] == visit;
        }

        fn key_of(idx: usize): K {
            return _.keys.items[idx];
        }

        fn is_defined(idx: usize, visit: u32): bool {
            return _.defined_in.items[idx] == visit;
        }

        fn mark_defined(*_, idx: usize, visit: u32) {
            const prev = _.defined_in.items[idx];
            _.defined_in.items[idx] = visit;
            std.debug.assert(prev != visit);
        }

        fn truncate(*_, length: u32) {
            std.debug.assert(_.keys.items.len == 0);
            const target: usize = usize(length);
            if (_.named_in.items.len <= target) {
                return;
            }
            let to_remove = std.array_list.Managed(K).init(_.ids.allocator);
            defer to_remove.deinit();
            let it = _.ids.iterator();
            while (entry := it.next()) {
                if (usize(entry.value_ptr.*) >= target) {
                    to_remove.append(entry.key_ptr.*) catch unreachable;
                }
            }
            for (k of to_remove.items) {
                * = _.ids.remove(k);
            }
            _.named_in.items.len = target;
            _.defined_in.items.len = target;
        }

        fn forget_keys_from(*_, length: u32) {
            const target: usize = usize(length);
            if (target < _.keys.items.len) {
                let idx = target;
                while (idx < _.keys.items.len) : (idx += 1) {
                    * = _.ids.remove(_.keys.items[idx]);
                }
                _.keys.items.len = target;
            }
            if (target < _.named_in.items.len) {
                _.named_in.items.len = target;
            }
            if (target < _.defined_in.items.len) {
                _.defined_in.items.len = target;
            }
        }
    };
}

pub struct KeyFinders {
    functions: KeyTable(FunctionKey),
    layouts: KeyTable(LayoutKey),
    variables: KeyTable(VariableKey),
    modules: KeyTable(ModuleRef),
    module_failures: KeyTable(ModuleFailureId),

    static fn init(allocator: std.mem.Allocator): KeyFinders {
        return KeyFinders{
            functions: KeyTable(FunctionKey).init(allocator),
            layouts: KeyTable(LayoutKey).init(allocator),
            variables: KeyTable(VariableKey).init(allocator),
            modules: KeyTable(ModuleRef).init(allocator),
            module_failures: KeyTable(ModuleFailureId).init(allocator),
        };
    }

    ~init() {
        _.module_failures.~init();
        _.modules.~init();
        _.variables.~init();
        _.layouts.~init();
        _.functions.~init();
    }

    fn truncate(*_, lengths: TableLengths) {
        _.functions.truncate(lengths.functions);
        _.layouts.truncate(lengths.layouts);
        _.variables.truncate(lengths.variables);
        _.modules.truncate(lengths.modules);
        _.module_failures.truncate(lengths.module_failures);
    }
}

pub struct FileMarks {
    layout_allocated_in: std.array_list.Managed(u32),
    layout_written_under_dictionary_type_in: std.array_list.Managed(u32),
    key_written_in: std.array_list.Managed(u32),
    keys_read: std.array_list.Managed(u64),

    static fn init(allocator: std.mem.Allocator): FileMarks {
        return FileMarks{
            layout_allocated_in: std.array_list.Managed(u32).init(allocator),
            layout_written_under_dictionary_type_in: std.array_list.Managed(u32).init(allocator),
            key_written_in: std.array_list.Managed(u32).init(allocator),
            keys_read: std.array_list.Managed(u64).init(allocator),
        };
    }

    ~init() {
        _.keys_read.deinit();
        _.key_written_in.deinit();
        _.layout_written_under_dictionary_type_in.deinit();
        _.layout_allocated_in.deinit();
    }
}

fn set_mark(marked_in: *std.array_list.Managed(u32), idx: usize, visit: u32): bool {
    if (marked_in.items.len <= idx) {
        marked_in.appendNTimes(0, idx + 1 - marked_in.items.len) catch unreachable;
    }
    const prev = marked_in.items[idx];
    marked_in.items[idx] = visit;
    return prev != visit;
}

fn is_marked(marked_in: []const u32, idx: usize, visit: u32): bool {
    if (idx >= marked_in.len) {
        return false;
    }
    return marked_in[idx] == visit;
}

fn is_function_type(key: FunctionKey): bool {
    return switch (key) {
        .Signature, .ClassSignature => true,
        else => false,
    };
}

fn sort_layout_ids(items: []LayoutId) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].to_word() > key.to_word()) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn dedup_layout_ids(list: *std.array_list.Managed(LayoutId)) {
    if (list.items.len <= 1) {
        return;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (list.items[read].to_word() != list.items[write - 1].to_word()) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

fn sort_property_key_ids(items: []PropertyKeyId) {
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].to_word() > key.to_word()) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn dedup_property_key_ids(list: *std.array_list.Managed(PropertyKeyId)) {
    if (list.items.len <= 1) {
        return;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < list.items.len) : (read += 1) {
        if (list.items[read].to_word() != list.items[write - 1].to_word()) {
            list.items[write] = list.items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

fn sort_and_dedup_names_of_heirs(list: *std.array_list.Managed(NameOfHeir)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && key.less_than(items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
    if (items.len <= 1) {
        return;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < items.len) : (read += 1) {
        if (!items[read].eql(items[write - 1])) {
            items[write] = items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

fn sort_and_dedup_layout_edges(list: *std.array_list.Managed(LayoutEdge)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_gt = prev.layout.to_word() > key.layout.to_word()
                || (prev.layout.to_word() == key.layout.to_word()
                    && prev.supertype.to_word() > key.supertype.to_word());
            if (!prev_gt) {
                break;
            }
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
    if (items.len <= 1) {
        return;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < items.len) : (read += 1) {
        const cur = items[read];
        const prev = items[write - 1];
        if (cur.layout.to_word() != prev.layout.to_word()
            || cur.supertype.to_word() != prev.supertype.to_word())
        {
            items[write] = cur;
            write += 1;
        }
    }
    list.items.len = write;
}

fn sort_and_dedup_function_edges(list: *std.array_list.Managed(FunctionEdge)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j: usize = i;
        while (j > 0) {
            const prev = items[j - 1];
            const prev_gt = prev.source.to_word() > key.source.to_word()
                || (prev.source.to_word() == key.source.to_word()
                    && prev.target.to_word() > key.target.to_word());
            if (!prev_gt) {
                break;
            }
            items[j] = prev;
            j -= 1;
        }
        items[j] = key;
    }
    if (items.len <= 1) {
        return;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < items.len) : (read += 1) {
        const cur = items[read];
        const prev = items[write - 1];
        if (cur.source.to_word() != prev.source.to_word()
            || cur.target.to_word() != prev.target.to_word())
        {
            items[write] = cur;
            write += 1;
        }
    }
    list.items.len = write;
}

pub struct FragmentBuilder {
    allocator: std.mem.Allocator,
    strings: StringTable,
    property_keys: PropertyKeyTable,
    types: TypeTable,
    family_facts: FamilyFacts,
    is_checked: bool,
    file: FileId,
    visit: u32,
    atoms_first_met: std.array_list.Managed(Atom),
    function_keys: KeyTable(FunctionKey),
    layout_keys: KeyTable(LayoutKey),
    layouts_named_in_file: std.array_list.Managed(LayoutId),
    layouts_named_in_parts: std.array_list.Managed(LayoutId),
    declared_by_other_parts: std.AutoHashMap(LayoutId, OtherPartLayoutDecl),
    code_layout_count: usize?,
    variable_keys: KeyTable(VariableKey),
    module_keys: KeyTable(ModuleRef),
    module_of_file: ModuleId?,
    module_failure_keys: KeyTable(ModuleFailureId),
    functions: std.array_list.Managed(FunctionEntry),
    layouts: std.array_list.Managed(LayoutEntry),
    object_types: std.array_list.Managed(ObjectTypeEntry),
    said_types: std.array_list.Managed(CheckerTypeId),
    said_keys: std.array_list.Managed(SaidKeyEntry),
    marks: FileMarks,
    allocated_layouts: std.array_list.Managed(LayoutId),
    names_of_heirs: std.array_list.Managed(NameOfHeir),
    written_keys: std.array_list.Managed(PropertyKeyId),
    read_keys: std.array_list.Managed(PropertyKeyId),
    keys_laid_by_descriptors: std.array_list.Managed(PropertyKeyId),
    keys_written_by_parsers: std.array_list.Managed(PropertyKeyId),
    variables: std.array_list.Managed(VariableEntry),
    eval_scope_count: u32,
    eval_scopes: std.array_list.Managed(EvalScopeEntry),
    data_count: u32,
    data: std.array_list.Managed(DataEntry),
    expected_result_count: u32,
    expected_results: std.array_list.Managed(ExpectedResultEntry),
    declared_records: std.array_list.Managed(DeclaredRecord),
    module_instances: std.array_list.Managed(ModuleInstance),
    module_links: std.array_list.Managed(ModuleLink),
    supertype_edges: std.array_list.Managed(LayoutEdge),
    function_type_edges: std.array_list.Managed(FunctionEdge),
    runtime_functions: std.array_list.Managed(RuntimeFunctionEntry),

    static fn init(allocator: std.mem.Allocator, file: FileId, visit: u32): FragmentBuilder {
        return FragmentBuilder{
            allocator: allocator,
            strings: StringTable.init(allocator),
            property_keys: PropertyKeyTable.init(allocator),
            types: TypeTable.init(allocator),
            family_facts: FamilyFacts.init(allocator),
            is_checked: false,
            file: file,
            visit: visit,
            atoms_first_met: std.array_list.Managed(Atom).init(allocator),
            function_keys: KeyTable(FunctionKey).init(allocator),
            layout_keys: KeyTable(LayoutKey).init(allocator),
            layouts_named_in_file: std.array_list.Managed(LayoutId).init(allocator),
            layouts_named_in_parts: std.array_list.Managed(LayoutId).init(allocator),
            declared_by_other_parts: std.AutoHashMap(LayoutId, OtherPartLayoutDecl).init(allocator),
            code_layout_count: null,
            variable_keys: KeyTable(VariableKey).init(allocator),
            module_keys: KeyTable(ModuleRef).init(allocator),
            module_of_file: null,
            module_failure_keys: KeyTable(ModuleFailureId).init(allocator),
            functions: std.array_list.Managed(FunctionEntry).init(allocator),
            layouts: std.array_list.Managed(LayoutEntry).init(allocator),
            object_types: std.array_list.Managed(ObjectTypeEntry).init(allocator),
            said_types: std.array_list.Managed(CheckerTypeId).init(allocator),
            said_keys: std.array_list.Managed(SaidKeyEntry).init(allocator),
            marks: FileMarks.init(allocator),
            allocated_layouts: std.array_list.Managed(LayoutId).init(allocator),
            names_of_heirs: std.array_list.Managed(NameOfHeir).init(allocator),
            written_keys: std.array_list.Managed(PropertyKeyId).init(allocator),
            read_keys: std.array_list.Managed(PropertyKeyId).init(allocator),
            keys_laid_by_descriptors: std.array_list.Managed(PropertyKeyId).init(allocator),
            keys_written_by_parsers: std.array_list.Managed(PropertyKeyId).init(allocator),
            variables: std.array_list.Managed(VariableEntry).init(allocator),
            eval_scope_count: 0,
            eval_scopes: std.array_list.Managed(EvalScopeEntry).init(allocator),
            data_count: 0,
            data: std.array_list.Managed(DataEntry).init(allocator),
            expected_result_count: 0,
            expected_results: std.array_list.Managed(ExpectedResultEntry).init(allocator),
            declared_records: std.array_list.Managed(DeclaredRecord).init(allocator),
            module_instances: std.array_list.Managed(ModuleInstance).init(allocator),
            module_links: std.array_list.Managed(ModuleLink).init(allocator),
            supertype_edges: std.array_list.Managed(LayoutEdge).init(allocator),
            function_type_edges: std.array_list.Managed(FunctionEdge).init(allocator),
            runtime_functions: std.array_list.Managed(RuntimeFunctionEntry).init(allocator),
        };
    }

    ~init() {
        _.runtime_functions.deinit();
        _.function_type_edges.deinit();
        _.supertype_edges.deinit();
        _.module_links.deinit();
        _.module_instances.deinit();
        _.declared_records.deinit();
        _.expected_results.deinit();
        _.data.deinit();
        _.eval_scopes.deinit();
        _.variables.deinit();
        _.keys_written_by_parsers.deinit();
        _.keys_laid_by_descriptors.deinit();
        _.read_keys.deinit();
        _.written_keys.deinit();
        _.names_of_heirs.deinit();
        _.allocated_layouts.deinit();
        _.marks.~init();
        _.said_keys.deinit();
        _.said_types.deinit();
        _.object_types.deinit();
        _.layouts.deinit();
        _.functions.deinit();
        _.module_failure_keys.~init();
        _.module_keys.~init();
        _.variable_keys.~init();
        _.declared_by_other_parts.deinit();
        _.layouts_named_in_parts.deinit();
        _.layouts_named_in_file.deinit();
        _.layout_keys.~init();
        _.function_keys.~init();
        _.atoms_first_met.deinit();
        _.family_facts.~init();
        _.types.~init();
        _.property_keys.~init();
        _.strings.~init();
    }

    fn note_atom_first_met(*_, atom: Atom) {
        _.atoms_first_met.append(atom) catch unreachable;
    }

    fn declare_function(*_, key: FunctionKey): FunctionId {
        return FunctionId.from_word(_.function_keys.declare(key, _.visit));
    }

    fn declare_layout(*_, key: LayoutKey): LayoutId {
        const layout = _.number_layout(key);
        _.name_layout(layout);
        return layout;
    }

    fn number_layout(*_, key: LayoutKey): LayoutId {
        return LayoutId.from_word(_.layout_keys.number(key));
    }

    fn name_layout(*_, layout: LayoutId) {
        if (_.layout_keys.name(usize(layout.to_word()), _.visit)) {
            _.layouts_named_in_file.append(layout) catch unreachable;
        }
    }

    fn declare_variable(*_, key: VariableKey): VariableId {
        return VariableId.from_word(_.variable_keys.declare(key, _.visit));
    }

    fn declare_module(*_, module_ref: ModuleRef): ModuleId {
        if (own_mod := _.module_of_file) {
            if (module_ref == _.file) {
                return own_mod;
            }
        }
        return _.declare_module_in_table(module_ref);
    }

    fn declare_module_in_table(*_, module_ref: ModuleRef): ModuleId {
        const id = ModuleId.from_word(_.module_keys.declare(module_ref, _.visit));
        if (module_ref == _.file) {
            _.module_of_file = id;
        }
        return id;
    }

    fn module_ref_of(module_id: ModuleId): ModuleRef {
        return _.module_keys.key_of(usize(module_id.to_word()));
    }

    fn declare_module_failure(*_, failure: ModuleFailureId): ModuleFailureId {
        return ModuleFailureId.from_word(_.module_failure_keys.declare(failure, _.visit));
    }

    fn function_key(function_id: FunctionId): FunctionKey {
        return _.function_keys.key_of(usize(function_id.to_word()));
    }

    fn layout_key(layout_id: LayoutId): LayoutKey {
        return _.layout_keys.key_of(usize(layout_id.to_word()));
    }

    fn layouts_named(): []const LayoutId {
        return _.layouts_named_in_file.items;
    }

    fn end_layouts_of_code(*_): usize {
        std.debug.assert(_.code_layout_count == null);
        const count = _.layouts_named_in_file.items.len;
        _.code_layout_count = count;
        return count;
    }

    fn is_layout_defined(layout: LayoutId): bool {
        return _.layout_keys.is_defined(usize(layout.to_word()), _.visit);
    }

    fn is_variable_defined(variable: VariableId): bool {
        return _.variable_keys.is_defined(usize(variable.to_word()), _.visit);
    }

    fn define_function(*_, id: FunctionId, function: Function) {
        _.function_keys.mark_defined(usize(id.to_word()), _.visit);
        _.functions.append(FunctionEntry{ id: id, function: function }) catch unreachable;
    }

    fn define_layout(*_, id: LayoutId, layout: Layout) {
        _.layout_keys.mark_defined(usize(id.to_word()), _.visit);
        _.layouts.append(LayoutEntry{ id: id, layout: layout }) catch unreachable;
    }

    fn define_object_type(*_, id: LayoutId, layout: Layout, ty: ObjectTypeKey?): u32 {
        _.layout_keys.defined_in.items[usize(id.to_word())] = _.visit;
        const index: u32 = u32(_.layouts.items.len);
        if (key := ty) {
            _.object_types.append(ObjectTypeEntry{ index: index, key: key }) catch unreachable;
        }
        _.layouts.append(LayoutEntry{ id: id, layout: layout }) catch unreachable;
        return index;
    }

    fn note_said_type(*_, ty: CheckerTypeId) {
        _.said_types.append(ty) catch unreachable;
    }

    fn note_said_key(*_, names: TypeIdentity, key: ObjectTypeKey) {
        _.said_keys.append(SaidKeyEntry{ names: names, key: key }) catch unreachable;
    }

    fn define_object_type_anew(*_, index: u32, layout: Layout) {
        _.layouts.items[usize(index)].layout = layout;
    }

    fn define_variable(*_, id: VariableId, variable: Variable) {
        _.variable_keys.mark_defined(usize(id.to_word()), _.visit);
        _.variables.append(VariableEntry{ id: id, variable: variable }) catch unreachable;
    }

    fn note_allocation(*_, layout: LayoutId) {
        if (set_mark(*_.marks.layout_allocated_in, usize(layout.to_word()), _.visit)) {
            _.allocated_layouts.append(layout) catch unreachable;
        }
    }

    fn note_name_of_heir(*_, name: NameOfHeir) {
        _.names_of_heirs.append(name) catch unreachable;
    }

    fn allocated_layouts_slice(): []const LayoutId {
        return _.allocated_layouts.items;
    }

    fn note_literal_under_dictionary_type(*_, layout: LayoutId) {
        * = set_mark(
            *_.marks.layout_written_under_dictionary_type_in,
            usize(layout.to_word()),
            _.visit,
        );
    }

    fn note_write(*_, key: PropertyKeyId) {
        if (set_mark(*_.marks.key_written_in, usize(key.to_word()), _.visit)) {
            _.written_keys.append(key) catch unreachable;
        }
    }

    fn note_key_laid_by_descriptor(*_, key: PropertyKeyId) {
        _.keys_laid_by_descriptors.append(key) catch unreachable;
    }

    fn note_key_written_by_parser(*_, key: PropertyKeyId) {
        _.keys_written_by_parsers.append(key) catch unreachable;
    }

    fn note_read(*_, key: PropertyKeyId) {
        const idx: usize = usize(key.to_word());
        const word = idx / 64;
        const bit_shift: u6 = u6(idx % 64);
        const bit: u64 = (@as(u64, 1)) << bit_shift;
        if (_.marks.keys_read.items.len <= word) {
            _.marks.keys_read.appendNTimes(0, word + 1 - _.marks.keys_read.items.len) catch unreachable;
        }
        if ((_.marks.keys_read.items[word] & bit) == 0) {
            _.marks.keys_read.items[word] |= bit;
            _.read_keys.append(key) catch unreachable;
        }
    }

    fn add_eval_scope(*_, scope: EvalScope): EvalScopeId {
        const id = EvalScopeId.from_word(_.eval_scope_count);
        _.eval_scope_count += 1;
        _.eval_scopes.append(EvalScopeEntry{ id: id, scope: scope }) catch unreachable;
        return id;
    }

    fn add_data(*_, data: Data): DataId {
        const id = DataId.from_word(_.data_count);
        _.data_count += 1;
        _.data.append(DataEntry{ id: id, data: data }) catch unreachable;
        return id;
    }

    fn add_declared_record(*_, declared: DeclaredRecord) {
        _.declared_records.append(declared) catch unreachable;
    }

    fn add_module_instance(*_, instance: ModuleInstance) {
        _.module_instances.append(instance) catch unreachable;
    }

    fn add_module_link(*_, link: ModuleLink) {
        _.module_links.append(link) catch unreachable;
    }

    fn add_layout_field(*_, layout: LayoutId, field: Field): u32 {
        let idx = _.layouts.items.len;
        while (idx > 0) {
            idx -= 1;
            if (_.layouts.items[idx].id.to_word() == layout.to_word()) {
                _.layouts.items[idx].layout.fields.append(field) catch unreachable;
                return u32(_.layouts.items[idx].layout.fields.items.len - 1);
            }
        }
        unreachable;
    }

    fn add_described_result(*_, expected: ExpectedResult): ExpectedResultId {
        const id = ExpectedResultId.from_word(_.expected_result_count);
        _.expected_result_count += 1;
        _.expected_results.append(ExpectedResultEntry{ id: id, expected: expected }) catch unreachable;
        return id;
    }

    fn add_supertype(*_, layout: LayoutId, supertype: LayoutId) {
        std.debug.assert(_.layout_keys.is_named(usize(layout.to_word()), _.visit));
        std.debug.assert(_.layout_keys.is_named(usize(supertype.to_word()), _.visit));
        if (layout.to_word() != supertype.to_word()) {
            _.supertype_edges.append(LayoutEdge{
                layout: layout,
                supertype: supertype,
            }) catch unreachable;
        }
    }

    fn supertype_edges_slice(): []const LayoutEdge {
        return _.supertype_edges.items;
    }

    fn add_function_type_edge(*_, source: FunctionId, target: FunctionId) {
        std.debug.assert(_.function_keys.is_named(usize(source.to_word()), _.visit));
        std.debug.assert(is_function_type(_.function_key(target)));
        if (source.to_word() != target.to_word()) {
            _.function_type_edges.append(FunctionEdge{
                source: source,
                target: target,
            }) catch unreachable;
        }
    }

    fn add_runtime_function(*_, entry: RuntimeFunctionEntry) {
        std.debug.assert(_.function_keys.is_named(usize(entry.function.to_word()), _.visit));
        _.runtime_functions.append(entry) catch unreachable;
    }

    fn lists_functions_inside(function_id: FunctionId): bool {
        for (entry of _.runtime_functions.items) {
            if (entry.function.to_word() == function_id.to_word()
                && entry.visibility == FunctionVisibility.Private)
            {
                return true;
            }
        }
        return false;
    }

    fn is_function_named(key: FunctionKey): bool {
        if (id := _.function_keys.ids.get(key)) {
            return _.function_keys.named_in.items[usize(id)] == _.visit;
        }
        return false;
    }

    fn is_function_defined(key: FunctionKey): bool {
        if (id := _.function_keys.ids.get(key)) {
            return _.function_keys.defined_in.items[usize(id)] == _.visit;
        }
        return false;
    }

    fn finalize_layout_flags_and_sorting(*_) {
        for (*entry of _.layouts.items) {
            if (_.declared_by_other_parts.count() > 0) {
                if (said := _.declared_by_other_parts.get(entry.id)) {
                    entry.layout.flags.bits |= said.flags.bits;
                    if (entry.layout.constructor == null) {
                        entry.layout.constructor = said.constructor;
                    }
                }
            }
            if (is_marked(
                _.marks.layout_written_under_dictionary_type_in.items,
                usize(entry.id.to_word()),
                _.visit,
            )) {
                entry.layout.flags.bits |= LayoutFlags.IS_WRITTEN_UNDER_DICTIONARY_TYPE;
            }
        }
        if (count := _.code_layout_count) {
            if (count < _.layouts_named_in_file.items.len) {
                _.layouts_named_in_file.items.len = count;
            }
        }
        if (_.layouts_named_in_parts.items.len > 0) {
            _.layouts_named_in_file.appendSlice(_.layouts_named_in_parts.items) catch unreachable;
            _.layouts_named_in_parts.clearRetainingCapacity();
            sort_layout_ids(_.layouts_named_in_file.items);
            dedup_layout_ids(*_.layouts_named_in_file);
        }
        sort_layout_ids(_.layouts_named_in_file.items);
        sort_layout_ids(_.allocated_layouts.items);
        sort_and_dedup_names_of_heirs(*_.names_of_heirs);
        sort_property_key_ids(_.written_keys.items);
        for (key of _.read_keys.items) {
            const word = usize(key.to_word()) / 64;
            if (word < _.marks.keys_read.items.len) {
                _.marks.keys_read.items[word] = 0;
            }
        }
        sort_property_key_ids(_.keys_laid_by_descriptors.items);
        dedup_property_key_ids(*_.keys_laid_by_descriptors);
        sort_property_key_ids(_.keys_written_by_parsers.items);
        dedup_property_key_ids(*_.keys_written_by_parsers);
        sort_and_dedup_layout_edges(*_.supertype_edges);
        sort_and_dedup_function_edges(*_.function_type_edges);
    }

    fn abandon_keys(*_, lengths: TableLengths) {
        _.function_keys.forget_keys_from(lengths.functions);
        _.layout_keys.forget_keys_from(lengths.layouts);
        _.variable_keys.forget_keys_from(lengths.variables);
        _.module_keys.forget_keys_from(lengths.modules);
        _.module_failure_keys.forget_keys_from(lengths.module_failures);
    }
}

pub fn absorb_part_into_builder(
    builder: *FragmentBuilder,
    move part: Fragment,
    ids: auto,
) {
    defer part.~init();
    const map = ids.as_map();
    for (entry of part.functions.items) {
        const mapped_id = ids.functions[usize(entry.id.to_word())].?;
        if (builder.function_keys.is_defined(usize(mapped_id.to_word()), builder.visit)) {
            continue;
        }
        let func = entry.function;
        if (func.role == FunctionRole.Signature) {
            func.remap_ids(map);
        }
        builder.define_function(mapped_id, func);
    }

    let obj_cursor: usize = 0;
    let idx: u32 = 0;
    while (idx < u32(part.layouts.items.len)) : (idx += 1) {
        const entry = part.layouts.items[usize(idx)];
        const mapped_id = ids.layouts[usize(entry.id.to_word())].?;
        let obj_key_opt: ObjectTypeKey? = null;
        if (obj_cursor < part.object_types.items.len
            && part.object_types.items[obj_cursor].index == idx)
        {
            obj_key_opt = part.object_types.items[obj_cursor].key;
            obj_cursor += 1;
        }
        let is_object_type = false;
        switch (builder.layout_key(mapped_id)) {
            .ObjectType => {
                is_object_type = true;
            },
            else => {},
        }
        if (is_object_type) {
            * = builder.define_object_type(mapped_id, entry.layout, obj_key_opt);
            continue;
        }
        std.debug.assert(obj_key_opt == null);
        if (!builder.is_layout_defined(mapped_id)) {
            builder.define_layout(mapped_id, entry.layout);
        } else {
            let prev = builder.declared_by_other_parts.get(mapped_id)
                ?? OtherPartLayoutDecl{ flags: LayoutFlags{ bits: 0 }, constructor: null };
            prev.flags.bits |= entry.layout.flags.bits;
            if (prev.constructor == null) {
                prev.constructor = entry.layout.constructor;
            }
            builder.declared_by_other_parts.put(mapped_id, prev) catch unreachable;
        }
    }

    for (layout of part.layouts_named_by_code.items) {
        const mapped = ids.layouts[usize(layout.to_word())].?;
        builder.layouts_named_in_parts.append(mapped) catch unreachable;
    }
    for (layout of part.allocated_layouts.items) {
        builder.note_allocation(ids.layouts[usize(layout.to_word())].?);
    }
    for (name of part.names_of_heirs.items) {
        builder.note_name_of_heir(NameOfHeir{
            heir: ids.layouts[usize(name.heir.to_word())].?,
            parent: name.parent,
            name: ids.property_keys[usize(name.name.to_word())].?,
        });
    }
    for (key of part.written_keys.items) {
        builder.note_write(ids.property_keys[usize(key.to_word())].?);
    }
    for (key of part.read_keys.items) {
        builder.note_read(ids.property_keys[usize(key.to_word())].?);
    }
    for (key of part.keys_laid_by_descriptors.items) {
        builder.note_key_laid_by_descriptor(ids.property_keys[usize(key.to_word())].?);
    }
    for (key of part.keys_written_by_parsers.items) {
        builder.note_key_written_by_parser(ids.property_keys[usize(key.to_word())].?);
    }
    for (entry of part.variables.items) {
        const mapped_id = ids.variables[usize(entry.id.to_word())].?;
        if (!builder.is_variable_defined(mapped_id)) {
            let v = entry.variable;
            v.remap_ids(map);
            builder.define_variable(mapped_id, v);
        }
    }
    for (entry of part.eval_scopes.items) {
        let sc = entry.scope;
        sc.remap_ids(map);
        const mapped_id = ids.eval_scopes[usize(entry.id.to_word())].?;
        builder.eval_scopes.append(EvalScopeEntry{ id: mapped_id, scope: sc }) catch unreachable;
    }
    for (entry of part.data.items) {
        let d = entry.data;
        d.remap_ids(map);
        const mapped_id = ids.data[usize(entry.id.to_word())].?;
        builder.data.append(DataEntry{ id: mapped_id, data: d }) catch unreachable;
    }
    for (entry of part.expected_results.items) {
        let exp = entry.expected;
        exp.remap_ids(map);
        const mapped_id = ids.expected_results[usize(entry.id.to_word())].?;
        builder.expected_results.append(ExpectedResultEntry{ id: mapped_id, expected: exp }) catch unreachable;
    }
    for (entry of part.declared_records.items) {
        let rec = entry;
        rec.module = ids.modules[usize(rec.module.to_word())].?;
        for (*name of rec.names.items) {
            name.* = ids.property_keys[usize(name.*.to_word())].?;
        }
        builder.declared_records.append(rec) catch unreachable;
    }
    std.debug.assert(part.module_instances.items.len == 0 && part.module_links.items.len == 0);
    std.debug.assert(part.runtime_functions.items.len == 0);
    for (edge of part.supertype_edges.items) {
        builder.add_supertype(
            ids.layouts[usize(edge.layout.to_word())].?,
            ids.layouts[usize(edge.supertype.to_word())].?,
        );
    }
    for (edge of part.function_type_edges.items) {
        builder.add_function_type_edge(
            ids.functions[usize(edge.source.to_word())].?,
            ids.functions[usize(edge.target.to_word())].?,
        );
    }
    builder.said_types.appendSlice(part.said_types.items) catch unreachable;
    builder.said_keys.appendSlice(part.said_keys.items) catch unreachable;
}
