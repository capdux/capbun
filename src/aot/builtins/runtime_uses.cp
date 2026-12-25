// Source: bun-v1.5.0 src/aot/builtins/runtime_uses.rs | Eco: decouple

import resolve_mod from "./resolve.cp";
import table from "./table.cp";
import ir from "../ir/mod.cp";

pub const LanguageMembers = resolve_mod.LanguageMembers;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const Origin = table.Origin;
pub const Platforms = table.Platforms;
pub const Prototype = table.Prototype;
pub const RuntimeFunction = table.RuntimeFunction;
pub const RuntimeFunctionRole = table.RuntimeFunctionRole;
pub const RuntimeModule = table.RuntimeModule;
pub const WellKnownSymbol = ir.WellKnownSymbol;

pub struct ExportRead {
    module: RuntimeModule,
    name: string,
    fn eql(other: ExportRead): bool { return _.module == other.module && std.mem.eql(u8, _.name, other.name); }
    fn less_than(other: ExportRead): bool {
        const a = _.module.to_wire();
        const b = other.module.to_wire();
        if (a != b) return a < b;
        return std.mem.order(u8, _.name, other.name) == .lt;
    }
}

pub struct NameEntryPair {
    name: BuiltinName,
    id: BuiltinId,
    fn less_than(other: NameEntryPair): bool {
        if (_.name.raw != other.name.raw) return _.name.raw < other.name.raw;
        return _.id.to_wire() < other.id.to_wire();
    }
}

pub struct SyntaxWithHelpers {
    raw: u16 = 0,
    static const DECORATOR: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 0 };
    static const DISPOSAL: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 1 };
    static const ITERATION: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 2 };
    static const GENERATOR: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 3 };
    static const PROMISE: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 4 };
    static const IMPORT_CALL: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 5 };
    static const ASYNC_DISPOSAL: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 6 };
    static const SOURCE_IMPORT_CALL: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 7 };
    static const DEFERRED_IMPORT_CALL: SyntaxWithHelpers = SyntaxWithHelpers{ raw: 1 << 8 };

    static fn empty(): SyntaxWithHelpers { return SyntaxWithHelpers{ raw: 0 }; }
    fn is_empty(): bool { return _.raw == 0; }
    fn contains(other: SyntaxWithHelpers): bool { return (_.raw & other.raw) == other.raw; }
    fn intersects(other: SyntaxWithHelpers): bool { return (_.raw & other.raw) != 0; }
    fn union_with(other: SyntaxWithHelpers): SyntaxWithHelpers { return SyntaxWithHelpers{ raw: _.raw | other.raw }; }
    fn bitor_assign(*_, other: SyntaxWithHelpers) { _.raw |= other.raw; }
    fn eql(other: SyntaxWithHelpers): bool { return _.raw == other.raw; }
}

pub struct RoadsToNamespaces {
    raw: u8 = 0,
    static const HANDS_ON_BUILTIN: RoadsToNamespaces = RoadsToNamespaces{ raw: 1 << 0 };
    static const CLIMBS_PROTOTYPES: RoadsToNamespaces = RoadsToNamespaces{ raw: 1 << 1 };
    static const ALL_BITS: u8 = (1 << 0) | (1 << 1);

    static fn empty(): RoadsToNamespaces { return RoadsToNamespaces{ raw: 0 }; }
    fn is_empty(): bool { return _.raw == 0; }
    fn is_all(): bool { return (_.raw & RoadsToNamespaces.ALL_BITS) == RoadsToNamespaces.ALL_BITS; }
    fn contains(other: RoadsToNamespaces): bool { return (_.raw & other.raw) == other.raw; }
    fn union_with(other: RoadsToNamespaces): RoadsToNamespaces { return RoadsToNamespaces{ raw: _.raw | other.raw }; }
    fn bitor_assign(*_, other: RoadsToNamespaces) { _.raw |= other.raw; }
    fn eql(other: RoadsToNamespaces): bool { return _.raw == other.raw; }
}

struct Marks {
    raw: u8 = 0,
    static const READS_MEMBER_BY_KEY: Marks = Marks{ raw: 1 << 0 };
    static const LEADS_TO_PRINTER: Marks = Marks{ raw: 1 << 1 };
    static const MAKES_PROMISE: Marks = Marks{ raw: 1 << 2 };
    static const MAY_HAND_OUT_ANY_HOST_OBJECT: Marks = Marks{ raw: 1 << 3 };
    static const HANDS_OUT_MEMBER_BY_KEY: Marks = Marks{ raw: 1 << 4 };

    static fn empty(): Marks { return Marks{ raw: 0 }; }
    fn is_empty(): bool { return _.raw == 0; }
    fn contains(other: Marks): bool { return (_.raw & other.raw) == other.raw; }
    fn intersects(other: Marks): bool { return (_.raw & other.raw) != 0; }
    fn union_with(other: Marks): Marks { return Marks{ raw: _.raw | other.raw }; }
    fn bitor_assign(*_, other: Marks) { _.raw |= other.raw; }
    fn set_flag(*_, flag: Marks, value: bool) {
        if (value) { _.raw |= flag.raw; } else { _.raw &= ~flag.raw; }
    }
}

pub struct DynamicBitSet {
    words: std.array_list.Managed(u64),
    bit_len: usize,

    static fn init_empty(allocator: std.mem.Allocator, bit_count: usize): DynamicBitSet! {
        const word_count = (bit_count + 63) / 64;
        let words = std.array_list.Managed(u64).init(allocator);
        errdefer words.deinit();
        words.appendNTimes(0, word_count)?;
        return DynamicBitSet{ words: move words, bit_len: bit_count };
    }

    ~init() { _.words.deinit(); }

    fn is_set(index: usize): bool {
        if (index >= _.bit_len) return false;
        const bit_idx: u6 = @intCast(index % 64);
        return (_.words.items[index / 64] & (@as(u64, 1) << bit_idx)) != 0;
    }

    fn set(*_, index: usize) {
        if (index >= _.bit_len) return;
        const bit_idx: u6 = @intCast(index % 64);
        _.words.items[index / 64] |= (@as(u64, 1) << bit_idx);
    }

    fn count(): usize {
        let total: usize = 0;
        for (word of _.words.items) { total += @popCount(word); }
        return total;
    }

    fn next_set(start: usize): usize? {
        let idx = start;
        while (idx < _.bit_len) {
            const word_idx = idx / 64;
            const bit_idx: u6 = @intCast(idx % 64);
            const shifted = _.words.items[word_idx] >> bit_idx;
            if (shifted != 0) {
                const found = idx + @as(usize, @ctz(shifted));
                return if (found < _.bit_len) found else null;
            }
            idx = (word_idx + 1) * 64;
        }
        return null;
    }
}

pub struct AsksOfText {
    members_read: std.array_list.Managed(BuiltinName),
    members_named: std.array_list.Managed(BuiltinId),
    escaped_objects: std.array_list.Managed(BuiltinId),
    reads_by_unknown_key: bool = false,
    syntax: SyntaxWithHelpers = SyntaxWithHelpers.empty(),
    may_hand_values_to_natives: bool = false,
    roads_to_namespaces: RoadsToNamespaces = RoadsToNamespaces.empty(),
    namespace_names_read: std.array_list.Managed(BuiltinName),

    static fn init(allocator: std.mem.Allocator): AsksOfText {
        return AsksOfText{
            members_read: std.array_list.Managed(BuiltinName).init(allocator),
            members_named: std.array_list.Managed(BuiltinId).init(allocator),
            escaped_objects: std.array_list.Managed(BuiltinId).init(allocator),
            reads_by_unknown_key: false,
            syntax: SyntaxWithHelpers.empty(),
            may_hand_values_to_natives: false,
            roads_to_namespaces: RoadsToNamespaces.empty(),
            namespace_names_read: std.array_list.Managed(BuiltinName).init(allocator),
        };
    }

    ~init() {
        _.members_read.deinit();
        _.members_named.deinit();
        _.escaped_objects.deinit();
        _.namespace_names_read.deinit();
    }

    fn asks_operands(): bool {
        return _.may_hand_values_to_natives
            || _.reads_by_unknown_key
            || _.members_read.items.len > 0
            || !_.syntax.is_empty();
    }

    fn add(*_, other: *const AsksOfText)! {
        _.members_read.appendSlice(other.members_read.items)?;
        _.members_named.appendSlice(other.members_named.items)?;
        _.escaped_objects.appendSlice(other.escaped_objects.items)?;
        _.reads_by_unknown_key = _.reads_by_unknown_key || other.reads_by_unknown_key;
        _.syntax.bitor_assign(other.syntax);
        _.may_hand_values_to_natives = _.may_hand_values_to_natives || other.may_hand_values_to_natives;
        _.roads_to_namespaces.bitor_assign(other.roads_to_namespaces);
        _.namespace_names_read.appendSlice(other.namespace_names_read.items)?;
    }

    fn names_read_off_escaped_objects(allocator: std.mem.Allocator): std.array_list.Managed(BuiltinName)! {
        let escaped = std.array_list.Managed(BuiltinId).init(allocator);
        defer escaped.deinit();
        escaped.appendSlice(_.escaped_objects.items)?;
        sort_and_dedup_ids(*escaped);

        let out = std.array_list.Managed(BuiltinName).init(allocator);
        errdefer out.deinit();
        for (member of _.members_named.items) {
            if (any_holder_in_sorted(member, escaped.items)) {
                out.append(table.entry(member).name)?;
            }
        }
        return out;
    }
}

pub struct RuntimeUses {
    modules: std.array_list.Managed(RuntimeModule),
    modules_read_whole: std.array_list.Managed(RuntimeModule),
    exports_read: std.array_list.Managed(ExportRead),
    functions: std.array_list.Managed(RuntimeFunction),
    receivers: std.array_list.Managed(BuiltinId),
    lets_in_what_nobody_names: bool = false,
    asks: AsksOfText,

    static fn init_empty(allocator: std.mem.Allocator): RuntimeUses {
        return RuntimeUses{
            modules: std.array_list.Managed(RuntimeModule).init(allocator),
            modules_read_whole: std.array_list.Managed(RuntimeModule).init(allocator),
            exports_read: std.array_list.Managed(ExportRead).init(allocator),
            functions: std.array_list.Managed(RuntimeFunction).init(allocator),
            receivers: std.array_list.Managed(BuiltinId).init(allocator),
            lets_in_what_nobody_names: false,
            asks: AsksOfText.init(allocator),
        };
    }

    ~init() {
        _.modules.deinit();
        _.modules_read_whole.deinit();
        _.exports_read.deinit();
        _.functions.deinit();
        _.receivers.deinit();
    }

    fn is_empty(): bool {
        return _.modules.items.len == 0
            && _.modules_read_whole.items.len == 0
            && _.exports_read.items.len == 0
            && _.functions.items.len == 0;
    }

    fn has_module_of_host(): bool {
        for (module of _.modules.items) {
            if (table.module_data(module).flags.contains(table.ModuleFlags.HAS_SOURCE)) {
                return true;
            }
        }
        return false;
    }

    static fn of_mentions(allocator: std.mem.Allocator, mentions: *const Mentions, platform: Platforms): RuntimeUses! {
        const col_opt = Collector.of_mentions(allocator, mentions, platform)?;
        let uses = RuntimeUses.init_empty(allocator);
        errdefer uses.~init();
        if (col := col_opt) {
            uses.~init();
            uses = col.finish()?;
        }
        uses.receivers.appendSlice(mentions.receivers)?;
        return uses;
    }

    static fn of_exposed(allocator: std.mem.Allocator, exposed: []const BuiltinId, platform: Platforms): RuntimeUses! {
        let mentions = Mentions.default();
        mentions.mentioned = exposed;
        mentions.exposed = exposed;
        return RuntimeUses.of_mentions(allocator, &mentions, platform);
    }

    static fn of_asks(allocator: std.mem.Allocator, asks: *const AsksOfText, platform: Platforms): RuntimeUses! {
        let members_read = asks.names_read_off_escaped_objects(allocator)?;
        defer members_read.deinit();
        const asks_operands = asks.asks_operands() || members_read.items.len > 0;
        members_read.appendSlice(asks.members_read.items)?;
        sort_and_dedup_names(*members_read);

        let mentions = Mentions.default();
        mentions.members_read = members_read.items;
        mentions.reads_by_unknown_key = asks.reads_by_unknown_key;
        mentions.syntax = asks.syntax;

        const col_opt = Collector.of_mentions(allocator, &mentions, platform)?;
        let collector = if (col_opt != null) col_opt.? else Collector.new(allocator, platform)?;
        if (asks_operands) {
            collector.add_functions(table.FUNCTIONS_FOUND_ON_ANY_OPERAND[0..]);
        }
        if (asks.roads_to_namespaces.is_all()) {
            collector.add_members_of_named_namespaces(asks.namespace_names_read.items)?;
        }
        return collector.finish();
    }

    static fn of_native_modules_handed_out(
        allocator: std.mem.Allocator,
        modules: []const RuntimeModule,
        platform: Platforms,
    ): RuntimeUses! {
        let exposed = std.array_list.Managed(BuiltinId).init(allocator);
        defer exposed.deinit();
        for (module of modules) {
            const data = table.module_data(module);
            if (!data.flags.contains(table.ModuleFlags.HAS_SOURCE)) {
                exposed.append(data.namespace)?;
            }
        }
        if (exposed.items.len == 0) return RuntimeUses.init_empty(allocator);
        sort_and_dedup_ids(*exposed);
        return RuntimeUses.of_exposed(allocator, exposed.items, platform);
    }

    static fn of_unseen_code(allocator: std.mem.Allocator, platform: Platforms): RuntimeUses! {
        let collector = Collector.new(allocator, platform)?;
        collector.add_what_unseen_code_finds()?;
        return collector.finish();
    }
}

pub struct Mentions {
    mentioned: []const BuiltinId = EMPTY_IDS[0..0],
    called_with_other_texts: []const BuiltinId = EMPTY_IDS[0..0],
    called_without_other_code: []const BuiltinId = EMPTY_IDS[0..0],
    exposed: []const BuiltinId = EMPTY_IDS[0..0],
    linked_functions: []const RuntimeFunction = EMPTY_FUNCS[0..0],
    members_read: []const BuiltinName = EMPTY_NAMES[0..0],
    escaped_objects: []const BuiltinId = EMPTY_IDS[0..0],
    reads_by_unknown_key: bool = false,
    may_call_evaluator: bool = false,
    global_object_may_be_looked_through: bool = false,
    aliases_global_object: bool = false,
    syntax: SyntaxWithHelpers = SyntaxWithHelpers.empty(),
    may_hand_values_to_natives: bool = false,
    roads_to_namespaces: RoadsToNamespaces = RoadsToNamespaces.empty(),
    namespace_names_read: []const BuiltinName = EMPTY_NAMES[0..0],
    called: []const BuiltinId = EMPTY_IDS[0..0],
    receivers: []const BuiltinId = EMPTY_IDS[0..0],
    dialect: SourceDialect = .Program,
    language_members: LanguageMembers = .Collected,

    static fn default(): Mentions { return Mentions{}; }
}

const EMPTY_IDS: [0]BuiltinId = undefined;
const EMPTY_NAMES: [0]BuiltinName = undefined;
const EMPTY_FUNCS: [0]RuntimeFunction = undefined;

fn flags_intersect(a: BuiltinFlags, b: BuiltinFlags): bool {
    return (a.bits() & b.bits()) != 0;
}

const UNKNOWN_MODULE_LOADERS: BuiltinFlags =
    BuiltinFlags.LOADS_MODULE_BY_NAME.union_with(BuiltinFlags.RUNS_UNSEEN_CODE);
const EVALUATORS: BuiltinFlags =
    BuiltinFlags.EVALUATES_TEXT.union_with(BuiltinFlags.RUNS_UNSEEN_CODE);

pub struct WrittenInPlaceEntry {
    replaced: BuiltinId,
    helpers: []const BuiltinId,
}

const ARRAY_REPLACEMENT_HELPERS: [5]BuiltinId = [ .CompilerHelpersCheckedArrayLength, .CompilerHelpersArrayOfUndefined, .CompilerHelpersArrayFromLength, .CompilerHelpersFilledArray, .CompilerHelpersMappedFilledArray ];
const ARRAY_FROM_REPLACEMENT_HELPERS: [3]BuiltinId = [ .CompilerHelpersArrayOfUndefined, .CompilerHelpersArrayFromLength, .CompilerHelpersArrayFromList ];
const CREATE_REQUIRE_REPLACEMENT_HELPERS: [1]BuiltinId = [ .PrivateGlobalsCreateCommonJSModule ];
const MATCH_ALL_REPLACEMENT_HELPERS: [2]BuiltinId = [ .CompilerHelpersWayToStepMatches, .CompilerHelpersStepMatchesInWay ];

const WRITTEN_IN_PLACE_OF: [4]WrittenInPlaceEntry = [
    WrittenInPlaceEntry{ replaced: .Array, helpers: ARRAY_REPLACEMENT_HELPERS[0..] },
    WrittenInPlaceEntry{ replaced: .ArrayFrom, helpers: ARRAY_FROM_REPLACEMENT_HELPERS[0..] },
    WrittenInPlaceEntry{ replaced: .NodeModuleCreateRequire, helpers: CREATE_REQUIRE_REPLACEMENT_HELPERS[0..] },
    WrittenInPlaceEntry{ replaced: .StringPrototypeMatchAll, helpers: MATCH_ALL_REPLACEMENT_HELPERS[0..] },
];

const DECORATOR_HELPERS: [19]BuiltinId = [
    .CompilerHelpersApplyAccessorDecorators, .CompilerHelpersApplyClassDecorators, .CompilerHelpersApplyFieldDecorators,
    .CompilerHelpersApplyMethodDecorators, .CompilerHelpersApplyPrivateAccessorDecorators, .CompilerHelpersApplyPrivateFieldDecorators,
    .CompilerHelpersApplyPrivateMethodDecorators, .CompilerHelpersCreateDecoratorMetadata, .CompilerHelpersCreateElement,
    .CompilerHelpersCreatePrivateStorage, .CompilerHelpersDecorateClass, .CompilerHelpersDecorateMethod,
    .CompilerHelpersDecorateParameter, .CompilerHelpersDecorateProperty, .CompilerHelpersDefineMetadata,
    .CompilerHelpersKeepInitializerLists, .CompilerHelpersRunInitializers, .CompilerHelpersRunValueInitializers,
    .CompilerHelpersSetDecoratorMetadata,
];

const ITERATION_HELPERS: [13]BuiltinId = [
    .CompilerHelpersOpenIterator, .CompilerHelpersOpenWrappedIterator, .CompilerHelpersStepIterator,
    .CompilerHelpersStepIteratorForPattern, .CompilerHelpersWayToStepIterator, .CompilerHelpersStepIteratorInWay,
    .CompilerHelpersCloseIterator, .CompilerHelpersCloseIteratorAfterThrow, .CompilerHelpersAppendGenerator,
    .CompilerHelpersAppendIterable, .CompilerHelpersSplitIterable, .CompilerHelpersTakeFromIterable,
    .CompilerHelpersNextOfStepsOverText,
];

const METHODS_OF_GENERATORS: [3]BuiltinId = [ .GeneratorPrototypeNext, .GeneratorPrototypeReturn, .GeneratorPrototypeThrow ];
const DISPOSAL_HELPERS: [1]BuiltinId = [ .CompilerHelpersGetDisposeMethod ];
const ASYNC_DISPOSAL_HELPERS: [1]BuiltinId = [ .CompilerHelpersGetAsyncDisposeMethod ];
const PROMISE_HELPERS: [1]BuiltinId = [ .Promise ];
const IMPORT_CALL_HELPERS: [1]BuiltinId = [ .CompilerHelpersImportRejectedByLoader ];
const SOURCE_IMPORT_CALL_HELPERS: [1]BuiltinId = [ .CompilerHelpersImportSourceByName ];
const DEFERRED_IMPORT_CALL_HELPERS: [1]BuiltinId = [ .CompilerHelpersImportDeferredByName ];

pub struct SyntaxHelperEntry { flag: SyntaxWithHelpers, helpers: []const BuiltinId }

const HELPERS_OF_SYNTAX: [9]SyntaxHelperEntry = [
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.DECORATOR, helpers: DECORATOR_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.DISPOSAL, helpers: DISPOSAL_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.ASYNC_DISPOSAL, helpers: ASYNC_DISPOSAL_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.ITERATION, helpers: ITERATION_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.GENERATOR, helpers: METHODS_OF_GENERATORS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.PROMISE, helpers: PROMISE_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.IMPORT_CALL, helpers: IMPORT_CALL_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.SOURCE_IMPORT_CALL, helpers: SOURCE_IMPORT_CALL_HELPERS[0..] },
    SyntaxHelperEntry{ flag: SyntaxWithHelpers.DEFERRED_IMPORT_CALL, helpers: DEFERRED_IMPORT_CALL_HELPERS[0..] },
];

const HAND_OUT_PROTOTYPES: [2]BuiltinId = [ .ObjectGetPrototypeOf, .ObjectPrototype__proto__ ];

/// These bring the module loader along, so they do not come with the rest of the language.
const HELPERS_THAT_CALL_LOADER: [4]BuiltinId = [
    .CompilerHelpersImportDeferredByName, .CompilerHelpersImportSourceByName,
    .CompilerHelpersLoadModuleSource, .CompilerHelpersThrowWithoutModuleSource,
];

pub const ENTRIES_LEADING_TO_HOOK_OF_INSTANCEOF: [6]BuiltinId = [
    .SymbolHasInstance, .Proxy, .ProxyRevocable,
    .ObjectGetOwnPropertySymbols, .ObjectGetOwnPropertyDescriptors, .ReflectOwnKeys,
];

fn contains_id(slice: []const BuiltinId, target: BuiltinId): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}

fn contains_name(slice: []const BuiltinName, target: BuiltinName): bool {
    for (item of slice) { if (item.eql(target)) return true; }
    return false;
}

fn binary_search_id(sorted: []const BuiltinId, target: BuiltinId): bool {
    const needle = target.to_wire();
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = sorted[mid].to_wire();
        if (val == needle) return true;
        if (val < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn sort_and_dedup_ids(list: *std.array_list.Managed(BuiltinId)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].to_wire() > key.to_wire()) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
    let write: usize = 1;
    let read: usize = 1;
    while (read < items.len) : (read += 1) {
        if (items[read] != items[write - 1]) {
            items[write] = items[read];
            write += 1;
        }
    }
    list.items.len = write;
}

fn sort_and_dedup_names(list: *std.array_list.Managed(BuiltinName)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].raw > key.raw) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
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

fn sort_and_dedup_exports(list: *std.array_list.Managed(ExportRead)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && key.less_than(items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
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

fn sort_name_entry_pairs(list: *std.array_list.Managed(NameEntryPair)) {
    let items = list.items;
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && key.less_than(items[j - 1])) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
    }
}

fn any_holder_in_sorted(member: BuiltinId, escaped_sorted: []const BuiltinId): bool {
    let cur = table.entry(member).holder;
    while (object := cur) {
        if (binary_search_id(escaped_sorted, table.canonical_id(object))) return true;
        cur = table.entry(object).holder;
    }
    return false;
}

pub fn holds_name_of_member_with_code(object: BuiltinId): bool {
    const target = table.canonical_id(object);
    for (member of BuiltinId.ALL) {
        if (is_name_of_language_member_with_code(table.entry(member).name)) {
            let cur = table.entry(member).holder;
            while (holder := cur) {
                if (table.canonical_id(holder) == target) return true;
                cur = table.entry(holder).holder;
            }
        }
    }
    return false;
}

pub fn is_name_of_prototype_property(name: BuiltinName): bool {
    for (id of HAND_OUT_PROTOTYPES) {
        if (table.entry(id).name.eql(name)) return true;
    }
    return false;
}

fn reads_member_under_key_it_is_handed(id: BuiltinId): bool {
    return contains_id(table.ENTRIES_READING_UNDER_KEYS_THEY_ARE_HANDED[0..], id);
}

fn is_called_without_a_name(role: RuntimeFunctionRole): bool {
    return role == .CompilerFunction || role == .Model;
}

fn is_of_language(id: BuiltinId): bool {
    const ent = table.entry(id);
    if (ent.origin == .Engine) return true;
    return ent.flags.contains(BuiltinFlags.IS_COMPILER_HELPER)
        && !contains_id(HELPERS_THAT_CALL_LOADER[0..], id);
}

fn class_objects_of(id: BuiltinId): [2](BuiltinId?) {
    let out: [2](BuiltinId?) = [ null, null ];
    if (cls := table.entry(id).@"class") {
        const data = table.class_data(cls);
        out[0] = data.constructor;
        out[1] = data.prototype;
    }
    return out;
}

fn has_code_of_library(id: BuiltinId): bool {
    const ent = table.entry(table.canonical_id(id));
    const direct_empty = table.entry_loads(ent).len == 0
        && table.entry_calls(ent).len == 0
        && table.entry_calls_for_texts(ent).len == 0
        && table.entry_calls_where_call_runs_other_code(ent).len == 0
        && table.entry_implemented_by(ent).len == 0
        && table.entry_guessed_functions(ent).len == 0;
    if (!direct_empty) return true;
    for (opt_obj of class_objects_of(id)) {
        if (obj := opt_obj) {
            if (table.entry_calls(table.entry(obj)).len > 0) return true;
        }
    }
    return false;
}

fn is_language_entry_with_code(id: BuiltinId): bool {
    if (!is_of_language(id)) return false;
    return has_code_of_library(id) || reads_member_under_key_it_is_handed(id) || id == .SymbolFor;
}

fn marks_of(id: BuiltinId): Marks {
    let m = Marks.empty();
    m.set_flag(Marks.READS_MEMBER_BY_KEY, reads_member_under_key_it_is_handed(id));
    if (contains_id(table.ENTRIES_THAT_MAKE_PROMISES[0..], id)) m.bitor_assign(Marks.MAKES_PROMISE);
    if (contains_id(table.ENTRIES_LEADING_TO_STARTUP_LOADS[0..], id) || id == .BunInspectCustom) {
        m.bitor_assign(Marks.LEADS_TO_PRINTER);
    }
    if (contains_id(table.ENTRIES_THAT_MAY_HAND_OUT_ANY_HOST_OBJECT[0..], id)) {
        m.bitor_assign(Marks.MAY_HAND_OUT_ANY_HOST_OBJECT);
        if (table.ANY_HOST_OBJECT_LEADS_TO_STARTUP_LOADS) m.bitor_assign(Marks.LEADS_TO_PRINTER);
    }
    if (contains_id(table.ENTRIES_HANDING_OUT_WHAT_LIES_UNDER_KEYS[0..], id)) {
        m.bitor_assign(Marks.HANDS_OUT_MEMBER_BY_KEY);
    }
    return m;
}

fn collect_holders_that_come_with_first_promise(allocator: std.mem.Allocator): std.array_list.Managed(BuiltinId)! {
    let holders = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer holders.deinit();
    for (id of BuiltinId.ALL) {
        if (is_of_language(id) && marks_of(id).contains(Marks.MAKES_PROMISE)) {
            if (raw_holder := table.entry(id).holder) {
                const holder = table.canonical_id(raw_holder);
                if (marks_of(holder).contains(Marks.MAKES_PROMISE) || table.entry(holder).kind == .Prototype) {
                    holders.append(holder)?;
                }
            }
        }
    }
    holders.appendSlice(table.PROTOTYPES_THAT_COME_WITH_FIRST_PROMISE[0..])?;
    sort_and_dedup_ids(*holders);
    return holders;
}

fn is_holder_coming_with_first_promise(holder: BuiltinId): bool {
    if (contains_id(table.PROTOTYPES_THAT_COME_WITH_FIRST_PROMISE[0..], holder)) return true;
    for (id of BuiltinId.ALL) {
        if (is_of_language(id) && marks_of(id).contains(Marks.MAKES_PROMISE)) {
            if (raw_holder := table.entry(id).holder) {
                const canon = table.canonical_id(raw_holder);
                if (canon == holder && (marks_of(canon).contains(Marks.MAKES_PROMISE) || table.entry(canon).kind == .Prototype)) {
                    return true;
                }
            }
        }
    }
    return false;
}

fn has_members_found_by_name_alone(holder: BuiltinId): bool {
    return is_of_language(holder)
        && table.entry(holder).kind != .Namespace
        && !is_holder_coming_with_first_promise(holder);
}

fn is_found_by_name_alone(id: BuiltinId): bool {
    const kind = table.entry(table.canonical_id(id)).kind;
    if (!(kind == .Function || kind == .Method || kind == .Accessor)) return false;
    if (raw_holder := table.entry(id).holder) {
        return has_members_found_by_name_alone(table.canonical_id(raw_holder));
    }
    return false;
}

fn collect_language_members_with_code(allocator: std.mem.Allocator): std.array_list.Managed(NameEntryPair)! {
    let members = std.array_list.Managed(NameEntryPair).init(allocator);
    errdefer members.deinit();
    for (id of BuiltinId.ALL) {
        if (is_language_entry_with_code(id) && is_found_by_name_alone(id)) {
            members.append(NameEntryPair{ name: table.entry(id).name, id: id })?;
        }
    }
    sort_name_entry_pairs(*members);
    return members;
}

fn finds_what_lets_in_what_nobody_names(name: BuiltinName): bool {
    for (id of BuiltinId.ALL) {
        if (is_language_entry_with_code(id) && is_found_by_name_alone(id) && table.entry(id).name.eql(name)) {
            if (id == .SymbolFor || marks_of(id).contains(Marks.HANDS_OUT_MEMBER_BY_KEY)) return true;
        }
    }
    return false;
}

fn is_name_of_what_promises_can_do(name: BuiltinName): bool {
    for (opt_holder of class_objects_of(.Promise)) {
        if (holder := opt_holder) {
            for (member of table.members(holder)) {
                const ent = table.entry(member);
                if (!ent.name.eql(name)) continue;
                const kind = table.entry(table.canonical_id(member)).kind;
                if ((kind == .Constructor || kind == .Function || kind == .Method) && !table.is_symbol_name(ent.name)) {
                    return true;
                }
            }
        }
    }
    return false;
}

pub fn is_name_under_which_evaluator_hangs(name: BuiltinName): bool {
    for (id of BuiltinId.ALL) {
        const ent = table.entry(id);
        if (!ent.name.eql(name)) continue;
        if (ent.holder != null && flags_intersect(table.entry(table.canonical_id(id)).flags, EVALUATORS)) {
            return true;
        }
    }
    return false;
}

fn is_namespace_member_with_code(id: BuiltinId): bool {
    if (!is_language_entry_with_code(id)) return false;
    if (raw_holder := table.entry(id).holder) {
        const holder = table.canonical_id(raw_holder);
        return is_of_language(holder) && table.entry(holder).kind == .Namespace;
    }
    return false;
}

pub fn is_name_of_namespace_member_with_code(name: BuiltinName): bool {
    for (id of BuiltinId.ALL) {
        if (is_namespace_member_with_code(id) && table.entry(id).name.eql(name)) return true;
    }
    return false;
}

pub fn is_name_of_language_member_with_code(name: BuiltinName): bool {
    if (is_name_of_what_promises_can_do(name)) return true;
    if (table.entry(.StringPrototypeMatchAll).name.eql(name)) return true;
    for (id of BuiltinId.ALL) {
        if (is_language_entry_with_code(id) && is_found_by_name_alone(id) && table.entry(id).name.eql(name)) {
            return true;
        }
    }
    return false;
}

fn list_modules(allocator: std.mem.Allocator, set: *const DynamicBitSet): std.array_list.Managed(RuntimeModule)! {
    let out = std.array_list.Managed(RuntimeModule).init(allocator);
    errdefer out.deinit();
    let cursor: usize = 0;
    while (bit := set.next_set(cursor)) {
        if (mod := RuntimeModule.from_wire(@intCast(bit))) { out.append(mod)?; }
        cursor = bit + 1;
    }
    return out;
}

struct Collected {
    allocator: std.mem.Allocator,
    modules: DynamicBitSet,
    modules_read_whole: DynamicBitSet,
    exports_read: std.array_list.Managed(ExportRead),
    functions: DynamicBitSet,

    static fn new(allocator: std.mem.Allocator): Collected! {
        let modules = DynamicBitSet.init_empty(allocator, usize(RuntimeModule.COUNT))?;
        errdefer modules.~init();
        let modules_read_whole = DynamicBitSet.init_empty(allocator, usize(RuntimeModule.COUNT))?;
        errdefer modules_read_whole.~init();
        let functions = DynamicBitSet.init_empty(allocator, table.runtime_functions().len)?;
        return Collected{
            allocator: allocator,
            modules: move modules,
            modules_read_whole: move modules_read_whole,
            exports_read: std.array_list.Managed(ExportRead).init(allocator),
            functions: move functions,
        };
    }

    ~init() { _.exports_read.deinit(); }

    fn finish(move _, platform: Platforms): RuntimeUses! {
        let filtered_exports = std.array_list.Managed(ExportRead).init(_.allocator);
        errdefer filtered_exports.deinit();
        for (exp of _.exports_read.items) {
            if (!_.modules_read_whole.is_set(usize(exp.module.to_wire()))) {
                filtered_exports.append(exp)?;
            }
        }
        sort_and_dedup_exports(*filtered_exports);

        const rows = table.runtime_functions();
        let funcs = std.array_list.Managed(RuntimeFunction).init(_.allocator);
        errdefer funcs.deinit();
        let cursor: usize = 0;
        while (row := _.functions.next_set(cursor)) {
            const data = rows[row];
            if (data.platforms.contains(platform)) funcs.append(data.function)?;
            cursor = row + 1;
        }

        let out_modules = list_modules(_.allocator, &_.modules)?;
        errdefer out_modules.deinit();
        let out_whole = list_modules(_.allocator, &_.modules_read_whole)?;
        errdefer out_whole.deinit();

        return RuntimeUses{
            modules: move out_modules,
            modules_read_whole: move out_whole,
            exports_read: move filtered_exports,
            functions: move funcs,
            receivers: std.array_list.Managed(BuiltinId).init(_.allocator),
            lets_in_what_nobody_names: false,
            asks: AsksOfText.init(_.allocator),
        };
    }
}

struct Reached {
    modules: std.array_list.Managed(RuntimeModule),
    modules_read_whole: std.array_list.Managed(RuntimeModule),
    exports_read: std.array_list.Managed(ExportRead),
    functions: std.array_list.Managed(u32),
    has_unknown_module_loader: bool,
    marks_met: Marks,

    ~init() {
        _.modules.deinit();
        _.modules_read_whole.deinit();
        _.exports_read.deinit();
        _.functions.deinit();
    }
}

fn compute_reached_from(
    allocator: std.mem.Allocator,
    id: BuiltinId,
    platform: Platforms,
    finds_language_by_names: bool,
): Reached! {
    let collector = Collector.new(allocator, platform)?;
    collector.finds_language_by_names = finds_language_by_names;
    collector.work_stack.append(id)?;
    collector.walk_reachable_entries()?;

    let exports_copy = std.array_list.Managed(ExportRead).init(allocator);
    errdefer exports_copy.deinit();
    exports_copy.appendSlice(collector.collected.exports_read.items)?;
    sort_and_dedup_exports(*exports_copy);

    let funcs = std.array_list.Managed(u32).init(allocator);
    errdefer funcs.deinit();
    const row_count = table.runtime_functions().len;
    let row: usize = 0;
    while (row < row_count) : (row += 1) {
        if (collector.collected.functions.is_set(row)) funcs.append(@intCast(row))?;
    }

    let mods = list_modules(allocator, &collector.collected.modules)?;
    errdefer mods.deinit();
    let mods_whole = list_modules(allocator, &collector.collected.modules_read_whole)?;
    errdefer mods_whole.deinit();

    return Reached{
        modules: move mods,
        modules_read_whole: move mods_whole,
        exports_read: move exports_copy,
        functions: move funcs,
        has_unknown_module_loader: collector.has_unknown_module_loader,
        marks_met: collector.marks_met,
    };
}

struct Collector {
    allocator: std.mem.Allocator,
    platform: Platforms,
    visited: DynamicBitSet,
    work_stack: std.array_list.Managed(BuiltinId),
    collected: Collected,
    has_unknown_module_loader: bool = false,
    marks_met: Marks = Marks.empty(),
    lets_in_what_nobody_names: bool = false,
    finds_language_by_names: bool = false,
    holds_functions_for_any_host_object: bool = false,
    asks: AsksOfText,

    static fn new(allocator: std.mem.Allocator, platform: Platforms): Collector! {
        let visited = DynamicBitSet.init_empty(allocator, usize(BuiltinId.COUNT))?;
        errdefer visited.~init();
        let collected = Collected.new(allocator)?;
        return Collector{
            allocator: allocator,
            platform: platform,
            visited: move visited,
            work_stack: std.array_list.Managed(BuiltinId).init(allocator),
            collected: move collected,
            has_unknown_module_loader: false,
            marks_met: Marks.empty(),
            lets_in_what_nobody_names: false,
            finds_language_by_names: false,
            holds_functions_for_any_host_object: false,
            asks: AsksOfText.init(allocator),
        };
    }

    ~init() { _.work_stack.deinit(); }

    fn add_module(*_, module: RuntimeModule) {
        _.collected.modules.set(usize(module.to_wire()));
    }

    fn add_load(*_, module: RuntimeModule, exports_read: ([]const string)?)! {
        _.add_module(module);
        if (names := exports_read) {
            for (name of names) {
                _.collected.exports_read.append(ExportRead{ module: module, name: name })?;
            }
        } else {
            _.collected.modules_read_whole.set(usize(module.to_wire()));
        }
    }

    fn add_functions(*_, functions: []const RuntimeFunction) {
        const rows = table.runtime_functions();
        for (function of functions) {
            let lo: usize = 0;
            let hi: usize = rows.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                const ord = rows[mid].function.cmp(function);
                if (ord == .lt) { lo = mid + 1; } else if (ord == .gt) { hi = mid; } else {
                    _.collected.functions.set(mid);
                    break;
                }
            }
        }
    }

    fn add_language(*_)! {
        for (id of BuiltinId.ALL) {
            if (is_language_entry_with_code(id)) _.add_entry(id)?;
        }
    }

    fn add_language_members_named(*_, name: BuiltinName)! {
        if (is_name_of_what_promises_can_do(name)) {
            let promise_holders = collect_holders_that_come_with_first_promise(_.allocator)?;
            defer promise_holders.deinit();
            _.work_stack.appendSlice(promise_holders.items)?;
        }
        if (name.eql(table.entry(.StringPrototypeMatchAll).name)) {
            _.add_what_is_written_in_place_of(.StringPrototypeMatchAll)?;
        }
        let members = collect_language_members_with_code(_.allocator)?;
        defer members.deinit();
        let lo: usize = 0;
        let hi: usize = members.items.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (members.items[mid].name.raw < name.raw) { lo = mid + 1; } else { hi = mid; }
        }
        let idx = lo;
        while (idx < members.items.len && members.items[idx].name.eql(name)) : (idx += 1) {
            const id = members.items[idx].id;
            _.add_entry(id)?;
            for (opt_obj of class_objects_of(id)) {
                if (obj := opt_obj) _.add_functions(table.entry_calls(table.entry(obj)));
            }
        }
    }

    fn add_members_of_namespaces(*_)! {
        for (id of BuiltinId.ALL) {
            if (is_namespace_member_with_code(id)) _.add_entry_called_without_other_code(id)?;
        }
    }

    fn add_members_of_named_namespaces(*_, names: []const BuiltinName)! {
        for (id of BuiltinId.ALL) {
            if (is_namespace_member_with_code(id) && contains_name(names, table.entry(id).name)) {
                _.add_entry_called_without_other_code(id)?;
                if (reads_member_under_key_it_is_handed(id)) _.add_language()?;
            }
        }
    }

    fn add_what_is_written_in_place_of(*_, id: BuiltinId)! {
        const canon = table.canonical_id(id);
        for (pair of WRITTEN_IN_PLACE_OF) {
            if (pair.replaced == canon) {
                for (helper of pair.helpers) { _.add_entry(helper)?; }
                break;
            }
        }
    }

    fn add_helpers_of(*_, syntax: SyntaxWithHelpers)! {
        for (pair of HELPERS_OF_SYNTAX) {
            if (syntax.contains(pair.flag)) {
                for (helper of pair.helpers) { _.add_entry(helper)?; }
            }
        }
        if (syntax.intersects(SyntaxWithHelpers.ITERATION)) {
            for (method of METHODS_OF_GENERATORS) {
                _.add_language_members_named(table.entry(method).name)?;
            }
        }
        if (syntax.intersects(SyntaxWithHelpers.DISPOSAL)) {
            _.add_language_members_named(table.name_of_symbol(.Dispose))?;
        }
        if (syntax.intersects(SyntaxWithHelpers.ASYNC_DISPOSAL)) {
            _.add_language_members_named(table.name_of_symbol(.AsyncDispose))?;
        }
    }

    fn add_what_unseen_code_finds(*_)! {
        for (load of table.STARTUP_LOADS) { _.add_load(load.module, load.exports_read)?; }
        for (module of table.STARTUP_MODULES) { _.add_module(module); }
        _.add_functions(table.STARTUP_FUNCTIONS[0..]);
        _.add_entry(.UndeclaredNativeCode)?;
        _.add_language()?;
        _.add_functions(table.ACCESSOR_FUNCTIONS[0..]);
        _.add_functions(table.MODULE_LOADER_FUNCTIONS[0..]);
        _.add_functions(table.FUNCTIONS_FOR_ANY_HOST_OBJECT[0..]);
        _.add_functions(table.FUNCTIONS_OF_OPEN_REALM[0..]);
        for (data of table.runtime_functions()) {
            if (is_called_without_a_name(data.role)) {
                const single: [1]RuntimeFunction = [ data.function ];
                _.add_functions(single[0..]);
            }
        }
    }

    fn visit(*_, id: BuiltinId): bool {
        const index = usize(id.to_wire());
        const is_first_visit = !_.visited.is_set(index);
        _.visited.set(index);
        return is_first_visit;
    }

    fn add_entry(*_, id: BuiltinId)! {
        _.add_entry_called_with_other_texts(id)?;
        const canon = table.canonical_id(id);
        if (!table.exists_on(canon, _.platform)) return;
        for (listed of table.entry_calls_for_texts(table.entry(canon))) {
            _.add_functions(listed.calls);
        }
    }

    fn add_entry_called_with_other_texts(*_, id: BuiltinId)! {
        const canon = table.canonical_id(id);
        if (!table.exists_on(canon, _.platform)) return;
        const ent = table.entry(canon);
        const marks = marks_of(canon);
        if (!marks.is_empty()) {
            _.marks_met.bitor_assign(marks);
            if (marks.contains(Marks.MAKES_PROMISE)) {
                let promise_holders = collect_holders_that_come_with_first_promise(_.allocator)?;
                defer promise_holders.deinit();
                _.work_stack.appendSlice(promise_holders.items)?;
            }
            if (marks.contains(Marks.MAY_HAND_OUT_ANY_HOST_OBJECT) && !_.holds_functions_for_any_host_object) {
                _.holds_functions_for_any_host_object = true;
                _.add_functions(table.FUNCTIONS_FOR_ANY_HOST_OBJECT[0..]);
            }
        }
        _.add_functions(table.entry_calls_where_call_runs_other_code(ent));
        _.add_entry_called_without_other_code(canon)?;
    }

    fn add_entry_called_without_other_code(*_, id: BuiltinId)! {
        const canon = table.canonical_id(id);
        if (!table.exists_on(canon, _.platform)) return;
        const ent = table.entry(canon);
        _.has_unknown_module_loader = _.has_unknown_module_loader
            || flags_intersect(ent.flags, UNKNOWN_MODULE_LOADERS);
        for (load of table.entry_loads(ent)) { _.add_load(load.module, load.exports_read)?; }
        _.add_functions(table.entry_calls(ent));
        _.add_functions(table.entry_implemented_by(ent));
        _.add_functions(table.entry_guessed_functions(ent));
    }

    fn expose_class_of(*_, id: BuiltinId)! {
        if (cls := table.entry(id).@"class") {
            const data = table.class_data(cls);
            if (ctor := data.constructor) _.work_stack.append(ctor)?;
            if (proto := data.prototype) _.work_stack.append(proto)?;
        }
    }

    fn add_reachable_entries(*_)! {
        while (raw_id := _.work_stack.pop()) {
            const id = table.canonical_id(raw_id);
            if (!_.visit(id)) continue;
            const reached = compute_reached_from(_.allocator, id, _.platform, _.finds_language_by_names)?;
            for (module of reached.modules.items) { _.collected.modules.set(usize(module.to_wire())); }
            for (module of reached.modules_read_whole.items) { _.collected.modules_read_whole.set(usize(module.to_wire())); }
            _.collected.exports_read.appendSlice(reached.exports_read.items)?;
            for (row of reached.functions.items) { _.collected.functions.set(usize(row)); }
            _.has_unknown_module_loader = _.has_unknown_module_loader || reached.has_unknown_module_loader;
            _.marks_met.bitor_assign(reached.marks_met);
        }
    }

    fn walk_reachable_entries(*_)! {
        while (raw_id := _.work_stack.pop()) {
            const id = table.canonical_id(raw_id);
            if (!_.visit(id)) continue;
            _.add_entry(id)?;
            const ent = table.entry(id);
            if (!(_.finds_language_by_names && has_members_found_by_name_alone(id))) {
                _.work_stack.appendSlice(table.members(id))?;
            }
            switch (ent.prototype) {
                .Builtin parent => {
                    if (!(_.finds_language_by_names && is_of_language(parent))) {
                        _.work_stack.append(parent)?;
                    }
                },
                .Unknown, .Null => {},
            }
            _.expose_class_of(id)?;
        }
    }

    fn finish(move _): RuntimeUses! {
        let uses = _.collected.finish(_.platform)?;
        uses.lets_in_what_nobody_names = _.lets_in_what_nobody_names;
        uses.asks.add(&_.asks)?;
        return uses;
    }

    static fn of_mentions(allocator: std.mem.Allocator, mentions: *const Mentions, platform: Platforms): (Collector?)! {
        const holds_language = mentions.language_members == .Held;
        let all_held = true;
        for (id of mentions.mentioned) {
            if (!(holds_language && is_of_language(table.canonical_id(id)))) {
                all_held = false;
                break;
            }
        }
        const names_nothing = all_held
            && mentions.exposed.len == 0
            && mentions.linked_functions.len == 0
            && mentions.members_read.len == 0
            && mentions.syntax.is_empty()
            && !mentions.reads_by_unknown_key
            && !mentions.may_call_evaluator
            && !mentions.global_object_may_be_looked_through
            && !mentions.aliases_global_object
            && !mentions.may_hand_values_to_natives
            && mentions.roads_to_namespaces.is_empty()
            && mentions.namespace_names_read.len == 0;
        if (names_nothing) return null;

        let collector = Collector.new(allocator, platform)?;
        collector.finds_language_by_names = true;
        collector.holds_functions_for_any_host_object = holds_language;

        for (id of mentions.mentioned) {
            if (holds_language && is_of_language(table.canonical_id(id))) continue;
            if (binary_search_id(mentions.called_without_other_code, id)) {
                collector.add_entry_called_without_other_code(id)?;
            } else {
                if (binary_search_id(mentions.called_with_other_texts, id)) {
                    collector.add_entry_called_with_other_texts(id)?;
                } else {
                    collector.add_entry(id)?;
                }
                collector.expose_class_of(id)?;
            }
            collector.add_what_is_written_in_place_of(id)?;
        }

        if (mentions.dialect == .Runtime) {
            for (name of mentions.members_read) { collector.add_language_members_named(name)?; }
            collector.add_helpers_of(mentions.syntax)?;
        }

        collector.add_functions(mentions.linked_functions);
        collector.work_stack.appendSlice(mentions.exposed)?;
        collector.add_reachable_entries()?;

        const holder_of_registry = table.entry(.SymbolFor).holder;
        let any_holds_what_hands_out = false;
        for (id of mentions.mentioned) {
            const canon = table.canonical_id(id);
            if (table.entry(canon).kind == .Namespace) {
                for (member of table.members(canon)) {
                    if (marks_of(table.canonical_id(member)).contains(Marks.HANDS_OUT_MEMBER_BY_KEY)) {
                        any_holds_what_hands_out = true;
                        break;
                    }
                }
            }
            if (any_holds_what_hands_out) break;
        }

        let any_name_lets_in = false;
        for (name of mentions.members_read) {
            if (finds_what_lets_in_what_nobody_names(name)) {
                any_name_lets_in = true;
                break;
            }
        }

        let any_handed_on_registry = false;
        if (reg_holder := holder_of_registry) {
            for (id of mentions.exposed) {
                if (table.canonical_id(id) == reg_holder) {
                    any_handed_on_registry = true;
                    break;
                }
            }
        }

        let any_called_eval_or_sym = false;
        for (id of mentions.called) {
            const canon = table.canonical_id(id);
            if (flags_intersect(table.entry(canon).flags, EVALUATORS) || canon == .SymbolFor) {
                any_called_eval_or_sym = true;
                break;
            }
        }

        const lets_in_what_nobody_names = mentions.may_call_evaluator
            || mentions.global_object_may_be_looked_through
            || mentions.reads_by_unknown_key
            || any_holds_what_hands_out
            || any_name_lets_in
            || any_handed_on_registry
            || any_called_eval_or_sym;

        const printer_or_hands = Marks.LEADS_TO_PRINTER.union_with(Marks.HANDS_OUT_MEMBER_BY_KEY);
        const finds_code_without_names = collector.marks_met.intersects(printer_or_hands);
        collector.lets_in_what_nobody_names = mentions.dialect == .Program
            && (lets_in_what_nobody_names || finds_code_without_names);

        const reads_by_unknown_key = mentions.reads_by_unknown_key
            || collector.marks_met.contains(Marks.READS_MEMBER_BY_KEY);

        if (collector.lets_in_what_nobody_names) return collector;

        let roads_to_namespaces = mentions.roads_to_namespaces;
        if (mentions.dialect == .Program) {
            for (id of mentions.mentioned) {
                if (contains_id(HAND_OUT_PROTOTYPES[0..], table.canonical_id(id))) {
                    roads_to_namespaces.bitor_assign(RoadsToNamespaces.CLIMBS_PROTOTYPES);
                    break;
                }
            }
            if (!reads_by_unknown_key) {
                collector.asks.members_read.appendSlice(mentions.members_read)?;
            }
            for (id of mentions.mentioned) {
                const canon = table.canonical_id(id);
                if (is_name_of_language_member_with_code(table.entry(canon).name)) {
                    collector.asks.members_named.append(canon)?;
                }
            }
            collector.asks.escaped_objects.appendSlice(mentions.escaped_objects)?;
            collector.asks.reads_by_unknown_key = reads_by_unknown_key;
            collector.asks.syntax = mentions.syntax;
            collector.asks.may_hand_values_to_natives = mentions.may_hand_values_to_natives
                || mentions.exposed.len > 0
                || collector.collected.functions.count() > 0
                || collector.collected.modules.count() > 0;
            collector.asks.roads_to_namespaces = roads_to_namespaces;
            collector.asks.namespace_names_read.appendSlice(mentions.namespace_names_read)?;
        } else if (reads_by_unknown_key) {
            collector.add_language()?;
        }

        if (mentions.aliases_global_object) collector.add_members_of_namespaces()?;
        return collector;
    }
}

pub fn is_evaluator(id: BuiltinId): bool {
    return flags_intersect(table.entry(id).flags, EVALUATORS);
}

pub fn is_unknown_module_loader(id: BuiltinId): bool {
    return flags_intersect(table.entry(id).flags, UNKNOWN_MODULE_LOADERS);
}

pub fn reaches_unknown_module_loader(
    allocator: std.mem.Allocator,
    loaded: []const BuiltinId,
    called: []const BuiltinId,
    exposed: []const BuiltinId,
    platform: Platforms,
): bool! {
    for (id of loaded) {
        const canon = table.canonical_id(id);
        if (table.exists_on(canon, platform) && flags_intersect(table.entry(canon).flags, UNKNOWN_MODULE_LOADERS)) {
            return true;
        }
    }
    for (id of called) {
        const canon = table.canonical_id(id);
        if (table.exists_on(canon, platform) && flags_intersect(table.entry(canon).flags, UNKNOWN_MODULE_LOADERS)) {
            return true;
        }
        if (canon == .ModuleObjectParent || canon == .ModuleObjectChildren) return true;
        if (cls := table.entry(id).@"class") {
            const data = table.class_data(cls);
            if (ctor := data.constructor) {
                const reached = compute_reached_from(allocator, table.canonical_id(ctor), platform, false)?;
                if (reached.has_unknown_module_loader) return true;
            }
            if (proto := data.prototype) {
                const reached = compute_reached_from(allocator, table.canonical_id(proto), platform, false)?;
                if (reached.has_unknown_module_loader) return true;
            }
        }
    }
    for (id of exposed) {
        const reached = compute_reached_from(allocator, table.canonical_id(id), platform, false)?;
        if (reached.has_unknown_module_loader) return true;
    }
    return false;
}
