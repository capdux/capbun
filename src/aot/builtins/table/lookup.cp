// Source: bun-v1.5.0 src/aot/builtins/table/lookup.rs | Eco: standalone

import entries from "./entries.cp";
import ids from "./ids.cp";
import ir from "../../ir/mod.cp";

pub const BuiltinEntry = entries.BuiltinEntry;
pub const BuiltinFlags = entries.BuiltinFlags;
pub const BuiltinKind = entries.BuiltinKind;
pub const CallsForTexts = entries.CallsForTexts;
pub const ClassData = entries.ClassData;
pub const Dependencies = entries.Dependencies;
pub const HostRead = entries.HostRead;
pub const HostReadContext = entries.HostReadContext;
pub const ModuleData = entries.ModuleData;
pub const ModuleFlags = entries.ModuleFlags;
pub const ModuleLoad = entries.ModuleLoad;
pub const Mutability = entries.Mutability;
pub const Platforms = entries.Platforms;
pub const Prototype = entries.Prototype;
pub const QuietCall = entries.QuietCall;
pub const RuntimeFunctionData = entries.RuntimeFunctionData;
pub const Scope = entries.Scope;
pub const StartupLoad = entries.StartupLoad;
pub const BuiltinClass = ids.BuiltinClass;
pub const BuiltinId = ids.BuiltinId;
pub const BuiltinName = ids.BuiltinName;
pub const RuntimeFunction = ids.RuntimeFunction;
pub const RuntimeModule = ids.RuntimeModule;
pub const ContentsSlot = ir.ContentsSlot;
pub const WellKnownSymbol = ir.WellKnownSymbol;
pub const CODEGEN_TABLE_FILE: string = "aot_builtin_table.rs";

pub struct SymbolConstantRow { constant: BuiltinId, name: BuiltinName, symbol: WellKnownSymbol }
pub struct NumberConstantRow { constant: BuiltinId, value: f64 }
pub struct SymbolConstantPair { constant: BuiltinId, name: BuiltinName }

pub const ENTRIES: [0]BuiltinEntry = [];
pub const DEPENDENCIES: [0]Dependencies = [];
pub const CLASSES: [0]ClassData = [];
pub const MODULES: [0]ModuleData = [];
pub const BUILTINS_IN_ORDER: [0]BuiltinId = [];
pub const NAME_TEXT_BYTES: string = "";
pub const NAME_TEXT_STARTS: [1]u32 = [ 0 ];
pub const SYMBOL_NAME_TEXT_BYTES: string = "";
pub const SYMBOL_NAME_TEXT_STARTS: [1]u32 = [ 0 ];
pub const TEXT_NAME_COUNT: usize = 0;
pub const FIRST_REGISTERED_SYMBOL_NAME: usize = 0;
pub const NAMES_STORED_BY_NATIVE_CODE: [0]u8 = [];
pub const SYMBOL_CONSTANTS: [0]SymbolConstantRow = [];
pub const NUMBER_CONSTANTS: [0]NumberConstantRow = [];
pub const MODULES_BY_SPECIFIER: [0]RuntimeModule = [];
pub const RUNTIME_FUNCTIONS: [0]RuntimeFunctionData = [];
pub const HOST_READS: [0]HostRead = [];
pub const PARSERS: [0]BuiltinId = [];
pub const QUERY_FUNCTIONS: [0]BuiltinId = [];

pub const ACCESSOR_FUNCTIONS: [0]RuntimeFunction = [];
pub const ANY_HOST_OBJECT_LEADS_TO_STARTUP_LOADS: bool = false;
pub const ENTRIES_HANDING_OUT_WHAT_LIES_UNDER_KEYS: [0]BuiltinId = [];
pub const ENTRIES_LEADING_TO_STARTUP_LOADS: [0]BuiltinId = [];
pub const ENTRIES_READING_UNDER_KEYS_THEY_ARE_HANDED: [0]BuiltinId = [];
pub const ENTRIES_THAT_HAND_OUT_THE_GLOBAL_OBJECT: [0]BuiltinId = [];
pub const ENTRIES_THAT_MAKE_PROMISES: [0]BuiltinId = [];
pub const ENTRIES_THAT_MAY_ANSWER_RECEIVER: [0]BuiltinId = [];
pub const ENTRIES_THAT_MAY_HAND_OUT_ANY_HOST_OBJECT: [0]BuiltinId = [];
pub const FUNCTIONS_FOR_ANY_HOST_OBJECT: [0]RuntimeFunction = [];
pub const FUNCTIONS_FOUND_ON_ANY_OPERAND: [0]RuntimeFunction = [];
pub const FUNCTIONS_OF_OPEN_REALM: [0]RuntimeFunction = [];
pub const MEMBERS_CREATED_IN_SOME_RUNS: [0]BuiltinId = [];
pub const MODULE_LOADER_FUNCTIONS: [0]RuntimeFunction = [];
pub const NAMES_FOUND_ABOVE_PROTOTYPES_LINKED_ANEW: [0]BuiltinName = [];
pub const NAMES_OF_METHODS_CALLING_STARTUP_LOADS: [0]BuiltinName = [];
pub const OPERANDS_CALLED_WITH_RECEIVER: [0]BuiltinId = [];
pub const PROTOTYPES_THAT_COME_WITH_FIRST_PROMISE: [0]BuiltinId = [];
pub const STARTUP_FUNCTIONS: [0]RuntimeFunction = [];
pub const STARTUP_LOADS: [0]StartupLoad = [];
pub const STARTUP_MODULES: [0]RuntimeModule = [];

pub union(enum) MemberLookup { Unknown, Absent, Found: BuiltinId }
pub union(enum) ExportLookup { Unlisted, HeldByNamespace, Found: BuiltinId }

pub fn entry(id: BuiltinId): *const BuiltinEntry {
    if (comptime ENTRIES.len == 0) {
        * = id;
        @panic("aot builtin table ENTRIES is empty");
    }
    return &ENTRIES[id.index()];
}
pub fn has_flag(id: BuiltinId, flag: BuiltinFlags): bool { return entry(id).flags.contains(flag); }
fn entryDependencies(item: *const BuiltinEntry): *const Dependencies { return &DEPENDENCIES[usize(item.dependencies)]; }
pub fn entry_loads(item: *const BuiltinEntry): []const ModuleLoad { return entryDependencies(item).loads; }
pub fn entry_calls(item: *const BuiltinEntry): []const RuntimeFunction { return entryDependencies(item).calls; }
pub fn entry_calls_for_texts(item: *const BuiltinEntry): []const CallsForTexts { return entryDependencies(item).calls_for_texts; }
pub fn entry_calls_where_call_runs_other_code(item: *const BuiltinEntry): []const RuntimeFunction { return entryDependencies(item).calls_where_call_runs_other_code; }
pub fn entry_calls_that_run_no_other_code(item: *const BuiltinEntry): []const QuietCall { return entryDependencies(item).calls_that_run_no_other_code; }
pub fn entry_implemented_by(item: *const BuiltinEntry): []const RuntimeFunction { return entryDependencies(item).implemented_by; }
pub fn entry_guessed_functions(item: *const BuiltinEntry): []const RuntimeFunction { return entryDependencies(item).guessed; }
pub fn class_data(cls: BuiltinClass): *const ClassData { return &CLASSES[cls.index()]; }

pub fn contents_index(cls: BuiltinClass, slot: ContentsSlot): usize? {
    const items = class_data(cls).contents;
    let idx: usize = 0;
    while (idx < items.len) : (idx += 1) { if (items[idx] == slot) return idx; }
    return null;
}

pub fn module_data(module: RuntimeModule): *const ModuleData { return &MODULES[module.index()]; }
pub fn namespace_of(module: RuntimeModule): BuiltinId { return module_data(module).namespace; }

pub fn object_replacing_namespace(module: RuntimeModule): BuiltinId? {
    const data = module_data(module);
    return if (data.flags.contains(ModuleFlags.HAS_OPEN_NAMESPACE)) data.namespace else null;
}

pub fn is_es_module(module: RuntimeModule): bool { return module_data(module).flags.contains(ModuleFlags.IS_ES_MODULE); }

pub fn members(holder: BuiltinId): []const BuiltinId {
    const data = entry(holder);
    const start = usize(data.first_member);
    return BUILTINS_IN_ORDER[start .. start + usize(data.member_count)];
}

pub fn own_member(holder: BuiltinId, name: BuiltinName): BuiltinId? {
    if (holder == .GlobalThis && name.eql(entry(.GlobalThis).name)) return .GlobalThis;
    const span = members(holder);
    let low: usize = 0;
    let high: usize = span.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = entry(span[mid]).name.cmp(name);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return span[mid]; }
    }
    return null;
}

fn containsBuiltinName(haystack: []const BuiltinName, needle: BuiltinName): bool {
    for (item of haystack) { if (item.eql(needle)) return true; }
    return false;
}

pub fn find_export(module_object: BuiltinId, name: BuiltinName): ExportLookup {
    if (mod_id := entry(module_object).module) {
        const mod = module_data(mod_id);
        if (containsBuiltinName(mod.exports_held_by_namespace, name)) return .HeldByNamespace;
        if (containsBuiltinName(mod.exports_holding_module_object, name)) return ExportLookup{ Found: module_object };
    }
    if (found := own_member(canonical_id(module_object), name)) return ExportLookup{ Found: found };
    return .Unlisted;
}

pub fn global(name: BuiltinName): BuiltinId? { return own_member(.GlobalThis, name); }

pub fn member(holder: BuiltinId, name: BuiltinName): MemberLookup {
    let object = canonical_id(holder);
    while (true) {
        if (found := own_member(object, name)) return MemberLookup{ Found: found };
        const data = entry(object);
        if (!data.flags.contains(BuiltinFlags.LISTS_ALL_MEMBERS)) return .Unknown;
        switch (data.prototype) {
            .Unknown => return .Unknown,
            .Null => return .Absent,
            .Builtin parent => { object = canonical_id(parent); },
        }
    }
}

pub fn canonical_id(id: BuiltinId): BuiltinId { return entry(id).same_object_as ?? id; }

pub fn resets_modules(id: BuiltinId): bool {
    return switch (canonical_id(id)) {
        .BunTestJestResetModules, .BunTestViResetModules, .BunTestVitestViResetModules => true,
        else => false,
    };
}

pub fn mocks_modules(object: BuiltinId): bool {
    if (object == canonical_id(.BunTestMock)) return true;
    for (m of members(object)) { if (resets_modules(m)) return true; }
    return false;
}

pub fn fakes_timers(id: BuiltinId): bool {
    return switch (canonical_id(id)) {
        .BunTestJestUseFakeTimers, .BunTestViUseFakeTimers, .BunTestVitestViUseFakeTimers => true,
        else => false,
    };
}

pub fn stubs_global(id: BuiltinId): bool {
    return switch (canonical_id(id)) {
        .BunTestViStubGlobal, .BunTestVitestViStubGlobal => true,
        else => false,
    };
}

pub const HOLDERS_OF_MATCHERS: [3]BuiltinId = [ .Expect, .ExpectPrototype, .ExpectStaticPrototype ];

pub fn is_locked(id: BuiltinId): bool {
    let next: BuiltinId? = id;
    while (place := next) {
        const data = entry(place);
        if (data.mutability != .AlwaysLocked) return false;
        next = data.holder;
    }
    return true;
}

pub fn root_of(id: BuiltinId): BuiltinId {
    let root = id;
    while (holder := entry(root).holder) {
        if (holder == .GlobalThis) break;
        root = holder;
    }
    return root;
}

pub fn exists_on(id: BuiltinId, platform: Platforms): bool { return entry(id).platforms.contains(platform); }

fn push_component(text: *std.array_list.Managed(u8), name: BuiltinName)! {
    const component = text_of_name(name);
    if (usize(name.raw) >= FIRST_REGISTERED_SYMBOL_NAME) {
        text.appendSlice("[Symbol.for(\"")?;
        text.appendSlice(component)?;
        text.appendSlice("\")]")?;
    } else if (is_symbol_name(name)) {
        text.appendSlice("[Symbol.")?;
        text.appendSlice(component)?;
        text.append(']')?;
    } else {
        if (text.items.len > 0) text.append('.')?;
        text.appendSlice(component)?;
    }
}

fn push_text_of(text: *std.array_list.Managed(u8), id: BuiltinId)! {
    const data = entry(id);
    if (holder := data.holder) {
        if (holder != .GlobalThis) push_text_of(text, holder)?;
    }
    push_component(text, data.name)?;
}

pub fn text_of(allocator: std.mem.Allocator, id: BuiltinId): std.array_list.Managed(u8)! {
    let text = std.array_list.Managed(u8).init(allocator);
    errdefer text.deinit();
    push_text_of(&text, id)?;
    return text;
}

pub fn specifier_of(module: RuntimeModule): []const u8 { return module_data(module).specifier; }

pub fn name_without_node_prefix(module: RuntimeModule): ([]const u8)? {
    const spec = specifier_of(module);
    return if (std.mem.startsWith(u8, spec, "node:")) spec[5..] else null;
}

fn text_of_text_name(index: usize): []const u8 {
    return NAME_TEXT_BYTES[usize(NAME_TEXT_STARTS[index])..usize(NAME_TEXT_STARTS[index + 1])];
}

pub fn text_of_name(name: BuiltinName): []const u8 {
    const index = usize(name.raw);
    if (index < TEXT_NAME_COUNT) return text_of_text_name(index);
    const sym_idx = index - TEXT_NAME_COUNT;
    return SYMBOL_NAME_TEXT_BYTES[usize(SYMBOL_NAME_TEXT_STARTS[sym_idx])..usize(SYMBOL_NAME_TEXT_STARTS[sym_idx + 1])];
}

pub fn is_stored_by_native_code(name: BuiltinName): bool {
    const index = usize(name.raw);
    const shift: u3 = @intCast(index % 8);
    return ((NAMES_STORED_BY_NATIVE_CODE[index / 8] >> shift) & 1) != 0;
}

pub fn is_symbol_name(name: BuiltinName): bool { return usize(name.raw) >= TEXT_NAME_COUNT; }

pub fn find_name(text: []const u8): BuiltinName? {
    let low: usize = 0;
    let high: usize = TEXT_NAME_COUNT;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const name = BuiltinName{ raw: u32(mid) };
        const ord = std.mem.order(u8, text_of_name(name), text);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return name; }
    }
    return null;
}

pub fn well_known_symbol(id: BuiltinId): WellKnownSymbol? {
    let low: usize = 0;
    let high: usize = SYMBOL_CONSTANTS.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = std.math.order(SYMBOL_CONSTANTS[mid].constant.to_wire(), id.to_wire());
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return SYMBOL_CONSTANTS[mid].symbol; }
    }
    return null;
}

pub fn number_constant(id: BuiltinId): f64? {
    let low: usize = 0;
    let high: usize = NUMBER_CONSTANTS.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = std.math.order(NUMBER_CONSTANTS[mid].constant.to_wire(), id.to_wire());
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return NUMBER_CONSTANTS[mid].value; }
    }
    return null;
}

pub fn is_callable(id: BuiltinId): bool {
    return switch (entry(id).kind) {
        .Constructor, .Function, .Method => true,
        .Prototype => canonical_id(id) == .FunctionPrototype,
        .Namespace, .Accessor, .DataProperty, .Constant, .NativeBinding => false,
    };
}

pub fn is_legal_builtin_constant(id: BuiltinId): bool {
    const data = entry(id);
    return switch (data.kind) {
        .Constant => well_known_symbol(id) != null,
        .DataProperty => data.scope == .Module,
        .Accessor, .NativeBinding => false,
        else => true,
    };
}

fn find_symbol_constant(symbol: WellKnownSymbol): SymbolConstantPair {
    for (row of SYMBOL_CONSTANTS) {
        if (row.symbol == symbol) return SymbolConstantPair{ constant: row.constant, name: row.name };
    }
    @panic("the generator checks that every well-known symbol has a constant");
}

pub fn symbol_constant(symbol: WellKnownSymbol): BuiltinId { return find_symbol_constant(symbol).constant; }
pub fn name_of_symbol(symbol: WellKnownSymbol): BuiltinName { return find_symbol_constant(symbol).name; }

pub fn module_by_specifier(specifier: []const u8): RuntimeModule? {
    const mods: []const RuntimeModule = MODULES_BY_SPECIFIER[0..];
    if (mods.len == 0) return null;
    if (std.mem.order(u8, specifier, module_data(mods[0]).specifier) == .lt) return null;
    let low: usize = 0;
    let high: usize = mods.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = std.mem.order(u8, module_data(mods[mid]).specifier, specifier);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return mods[mid]; }
    }
    return null;
}

pub fn runtime_functions(): []const RuntimeFunctionData { return RUNTIME_FUNCTIONS[0..]; }

pub fn runtime_function(function: RuntimeFunction): (*const RuntimeFunctionData)? {
    let low: usize = 0;
    let high: usize = RUNTIME_FUNCTIONS.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = RUNTIME_FUNCTIONS[mid].function.cmp(function);
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return &RUNTIME_FUNCTIONS[mid]; }
    }
    return null;
}

pub struct HostReadIter {
    context: HostReadContext,
    index: usize = 0,

    fn next(*_): (*const HostRead)? {
        while (_.index < HOST_READS.len) {
            const idx = _.index;
            _.index += 1;
            if (HOST_READS[idx].context == _.context) return &HOST_READS[idx];
        }
        return null;
    }
}

pub fn host_reads(context: HostReadContext): HostReadIter { return HostReadIter{ context: context, index: 0 }; }

fn binarySearchBuiltinId(sorted: []const BuiltinId, target: BuiltinId): bool {
    let low: usize = 0;
    let high: usize = sorted.len;
    while (low < high) {
        const mid = low + (high - low) / 2;
        const ord = std.math.order(sorted[mid].to_wire(), target.to_wire());
        if (ord == .lt) { low = mid + 1; } else if (ord == .gt) { high = mid; } else { return true; }
    }
    return false;
}

pub fn is_parser(builtin: BuiltinId): bool { return binarySearchBuiltinId(PARSERS[0..], builtin); }
pub fn is_name_of_parser(name: BuiltinName): bool {
    for (parser of PARSERS) { if (entry(parser).name.eql(name)) return true; }
    return false;
}
pub fn answers_query(builtin: BuiltinId): bool { return binarySearchBuiltinId(QUERY_FUNCTIONS[0..], builtin); }
