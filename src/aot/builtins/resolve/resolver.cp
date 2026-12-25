// Source: bun-v1.5.0 src/aot/builtins/resolve/resolver.rs | Eco: decouple

import aliases_mod from "./aliases.cp";
import evaluated_text from "./evaluated_text.cp";
import imports_mod from "./imports.cp";
import mentions from "./mentions.cp";
import module_cache from "./module_cache.cp";
import module_objects from "./module_objects.cp";
import module_values from "./module_values.cp";
import paths_mod from "./paths.cp";
import unnamed_uses from "./unnamed_uses.cp";
import written_members from "./written_members.cp";
import resolve_mod from "../resolve.cp";
import runtime_uses from "../runtime_uses.cp";
import table from "../table.cp";
import names_mod from "../names.cp";
import ir from "../../ir/mod.cp";

pub const WhoseThis = mentions.WhoseThis;
pub const SyntaxOutsideExpressions = unnamed_uses.SyntaxOutsideExpressions;
pub const BuiltinPath = resolve_mod.BuiltinPath; pub const CommonJsBuiltins = resolve_mod.CommonJsBuiltins;
pub const EvaluatedText = resolve_mod.EvaluatedText; pub const ExposedReceivers = resolve_mod.ExposedReceivers;
pub const KeyOfModuleCache = module_cache.KeyOfModuleCache; pub const LanguageMembers = resolve_mod.LanguageMembers;
pub const ModuleObjectMention = resolve_mod.ModuleObjectMention; pub const ResolveInput = resolve_mod.ResolveInput;
pub const Resolved = resolve_mod.Resolved; pub const ResolvedBuiltins = resolve_mod.ResolvedBuiltins;
pub const SourceDialect = resolve_mod.SourceDialect; pub const SpyCall = resolve_mod.SpyCall;
pub const UnknownLoads = resolve_mod.UnknownLoads; pub const WhereMoreIsHandedOn = resolve_mod.WhereMoreIsHandedOn;
pub const WhereTestsLayNamesAbove = resolve_mod.WhereTestsLayNamesAbove; pub const ByteRange = resolve_mod.ByteRange;
pub const Mentions = runtime_uses.Mentions; pub const RoadsToNamespaces = runtime_uses.RoadsToNamespaces;
pub const RuntimeUses = runtime_uses.RuntimeUses; pub const SyntaxWithHelpers = runtime_uses.SyntaxWithHelpers;
pub const BuiltinId = table.BuiltinId; pub const BuiltinName = table.BuiltinName;
pub const Intrinsic = table.Intrinsic; pub const Mutability = table.Mutability;
pub const Platforms = table.Platforms; pub const RuntimeFunction = table.RuntimeFunction;
pub const RuntimeModule = table.RuntimeModule; pub const WellKnownSymbol = ir.WellKnownSymbol;
pub const Atom = names_mod.Atom; pub const Binding = resolve_mod.Binding;
pub const BindingInitializer = resolve_mod.BindingInitializer; pub const CommonJsVariable = resolve_mod.CommonJsVariable;
pub const Decl = resolve_mod.Decl; pub const InitialState = resolve_mod.InitialState;
pub const Parent = resolve_mod.Parent; pub const SymbolId = resolve_mod.SymbolId;
pub const Constant = resolve_mod.Constant; pub const Decision = resolve_mod.Decision;
pub const KnownSets = resolve_mod.KnownSets; pub const HirFile = resolve_mod.HirFile;
pub const BinOp = resolve_mod.BinOp; pub const Chain = resolve_mod.Chain;
pub const ExprId = resolve_mod.ExprId; pub const ExprKind = resolve_mod.ExprKind;
pub const Flags = resolve_mod.Flags; pub const FnId = resolve_mod.FnId;
pub const MemberKey = resolve_mod.MemberKey; pub const UnOp = resolve_mod.UnOp;

pub enum HolderKind: u8 {
    ModuleNamespace,
    Object,
}

pub struct ResolvedValue {
    path: BuiltinPath,
    kind: HolderKind,
    has_side_effects: bool,

    static fn object(path: BuiltinPath): ResolvedValue {
        return ResolvedValue{ path: path, kind: .Object, has_side_effects: false };
    }

    fn predicted(): ResolvedValue {
        let out = _;
        out.path.mutability = out.path.mutability.min(.ConstantUnlessWritten);
        return out;
    }

    fn with_side_effects(): ResolvedValue {
        let out = _;
        out.has_side_effects = true;
        return out.predicted();
    }

    fn stored(): ResolvedValue {
        let out = _;
        out.has_side_effects = false;
        return out.predicted();
    }
}

pub union(enum) ExprState {
    Unvisited,
    InProgress,
    NotEvaluated,
    Unresolved,
    Builtin: ResolvedValue,
    Held: ResolvedValue,
    DynamicGlobal: BuiltinPath,
    Intrinsic: Intrinsic,

    static fn of_value(value: ResolvedValue?): ExprState {
        if (v := value) return ExprState{ Builtin: v };
        return .Unresolved;
    }

    static fn of_path(path: BuiltinPath?): ExprState {
        if (p := path) return ExprState{ Builtin: ResolvedValue.object(p) };
        return .Unresolved;
    }

    fn is_found(): bool {
        return switch (_) {
            .Builtin, .Held, .DynamicGlobal, .Intrinsic => true,
            else => false,
        };
    }
}

const UNVISITED: u32 = 0;
const IN_PROGRESS: u32 = 1;
const NOT_EVALUATED: u32 = 2;
const UNRESOLVED: u32 = 3;
const FIRST_FOUND: u32 = 4;

/// The states of the expressions from `first` on.
struct ExprStates {
    first: u32,
    codes: std.array_list.Managed(u32),
    /// The codes from `FIRST_FOUND` on are places in this list.
    found: std.array_list.Managed(ExprState),

    static fn init(allocator: std.mem.Allocator, exprs: ByteRange): ExprStates! {
        let codes = std.array_list.Managed(u32).init(allocator);
        errdefer codes.deinit();
        const len: usize = if (exprs.end > exprs.start) usize(exprs.end - exprs.start) else 0;
        codes.appendNTimes(UNVISITED, len)?;
        return ExprStates{
            first: exprs.start,
            codes: move codes,
            found: std.array_list.Managed(ExprState).init(allocator),
        };
    }

    ~init() {
        _.codes.deinit();
        _.found.deinit();
    }

    fn ids(): ByteRange {
        return ByteRange{ start: _.first, end: _.first + @as(u32, @intCast(_.codes.items.len)) };
    }

    fn code(expr: ExprId): u32 {
        if (expr.raw < _.first) return NOT_EVALUATED;
        const offset = usize(expr.raw - _.first);
        if (offset >= _.codes.items.len) return NOT_EVALUATED;
        return _.codes.items[offset];
    }

    fn get(expr: ExprId): ExprState {
        const c = _.code(expr);
        if (c == UNVISITED) return .Unvisited;
        if (c == IN_PROGRESS) return .InProgress;
        if (c == NOT_EVALUATED) return .NotEvaluated;
        if (c == UNRESOLVED) return .Unresolved;
        return _.found.items[usize(c - FIRST_FOUND)];
    }

    fn set_code(*_, expr: ExprId, c: u32) {
        _.codes.items[usize(expr.raw - _.first)] = c;
    }

    fn set_found(*_, expr: ExprId, state: ExprState)! {
        std.debug.assert(state.is_found());
        _.set_code(expr, FIRST_FOUND + @as(u32, @intCast(_.found.items.len)));
        _.found.append(state)?;
    }
}

union(enum) Step {
    Dependency: ExprId,
    State: ExprState,
}

pub struct AliasInitializer {
    initializer: ExprId,
    members: std.array_list.Managed(BuiltinName),

    fn clone(allocator: std.mem.Allocator): AliasInitializer! {
        let copy = std.array_list.Managed(BuiltinName).init(allocator);
        errdefer copy.deinit();
        copy.appendSlice(_.members.items)?;
        return AliasInitializer{ initializer: _.initializer, members: move copy };
    }

    ~init() { _.members.deinit(); }
}

pub union(enum) AliasSource {
    Known: ResolvedValue,
    Initializer: AliasInitializer,

    fn clone(allocator: std.mem.Allocator): AliasSource! {
        return switch (_) {
            .Known v => AliasSource{ Known: v },
            .Initializer init_src => AliasSource{ Initializer: init_src.clone(allocator)? },
        };
    }

    ~init() {
        switch (_) {
            .Known => {},
            .Initializer *init_src => init_src.members.deinit(),
        }
    }
}

pub struct U32Pair {
    first: u32,
    second: u32,

    fn less_than(other: U32Pair): bool {
        if (_.first != other.first) return _.first < other.first;
        return _.second < other.second;
    }
}

pub struct DeclaredAliasEntry { symbol: SymbolId, source: AliasSource }
pub struct BuiltinAtomPair { id: BuiltinId, name: Atom }
pub struct BuiltinExprPair { id: BuiltinId, expr: ExprId }
pub struct KeptVariableKey { symbol: SymbolId, id: BuiltinId }
pub struct NumberQueryKey { symbol: SymbolId, followed: u32 }
pub struct SymbolKeyResult { value: ResolvedValue, symbol: WellKnownSymbol }
pub struct ExprResolvedPair { expr: ExprId, resolved: Resolved }

pub struct SymbolFollowKey {
    symbol: SymbolId,
    is_key_itself: bool,
    fn eql(other: SymbolFollowKey): bool { return _.symbol.eql(other.symbol) && _.is_key_itself == other.is_key_itself; }
}

pub struct FileFacts {
    allocator: std.mem.Allocator,
    exprs_by_position: std.array_list.Managed(u64),
    declared_aliases: std.array_list.Managed(DeclaredAliasEntry),
    aliases_by_position: std.array_list.Managed(U32Pair),
    aliases_by_initializer: std.array_list.Managed(U32Pair),
    symbols_exported_by_name: std.AutoHashMap(SymbolId, void),
    symbols_exported_where_declared: std.AutoHashMap(SymbolId, void),
    syntax_outside_cache: SyntaxOutsideExpressions?,
    names_by_text_cache: std.array_list.Managed(U32Pair),
    names_by_text_ready: bool = false,

    static fn new(allocator: std.mem.Allocator, input: *const ResolveInput): FileFacts! {
        const hir = input.hir;
        let resolver = Resolver.new(allocator, input, null)?;
        mentions.collect_exported_symbols(*resolver)?;

        let exprs_by_pos = std.array_list.Managed(u64).init(allocator);
        errdefer exprs_by_pos.deinit();
        let id: u32 = 0;
        while (id < hir.exprs.len) : (id += 1) {
            const pos = hir.expr(ExprId{ raw: id }).pos;
            exprs_by_pos.append((@as(u64, pos) << 32) | @as(u64, id))?;
        }

        let facts = FileFacts{
            allocator: allocator,
            exprs_by_position: move exprs_by_pos,
            declared_aliases: std.array_list.Managed(DeclaredAliasEntry).init(allocator),
            aliases_by_position: std.array_list.Managed(U32Pair).init(allocator),
            aliases_by_initializer: std.array_list.Managed(U32Pair).init(allocator),
            symbols_exported_by_name: std.AutoHashMap(SymbolId, void).init(allocator),
            symbols_exported_where_declared: std.AutoHashMap(SymbolId, void).init(allocator),
            syntax_outside_cache: null,
            names_by_text_cache: std.array_list.Managed(U32Pair).init(allocator),
            names_by_text_ready: false,
        };
        errdefer facts.~init();

        let exp_it = resolver.exported_symbols.keyIterator();
        while (sym_ptr := exp_it.next()) {
            facts.symbols_exported_by_name.put(sym_ptr.*, {})?;
        }

        let decl_names = aliases_mod.declared_names(allocator, input)?;
        defer decl_names.deinit();
        for (item of decl_names.items) {
            const flags = input.bound.modifier_flags(hir, Decl{ Var: item.pat });
            if (flags.contains(Flags.EXPORT)) {
                facts.symbols_exported_where_declared.put(item.symbol, {})?;
            }
            const source = aliases_mod.find_alias_source(*resolver, item.symbol)? ?? continue;
            const index: u32 = @intCast(facts.declared_aliases.items.len);
            switch (source) {
                .Initializer init_src => {
                    const init_expr = hir.skip_type_assertions(init_src.initializer);
                    facts.aliases_by_initializer.append(U32Pair{ first: init_expr.raw, second: index })?;
                },
                .Known => {},
            }
            facts.aliases_by_position.append(U32Pair{ first: hir.pat(item.pat).pos, second: index })?;
            facts.declared_aliases.append(DeclaredAliasEntry{ symbol: item.symbol, source: move source })?;
        }

        sort_u64(*facts.exprs_by_position);
        sort_u32_pairs(*facts.aliases_by_position);
        sort_u32_pairs(*facts.aliases_by_initializer);
        return facts;
    }

    ~init() {
        _.exprs_by_position.deinit(); _.declared_aliases.deinit();
        _.aliases_by_position.deinit(); _.aliases_by_initializer.deinit();
        _.symbols_exported_by_name.deinit(); _.symbols_exported_where_declared.deinit();
        _.names_by_text_cache.deinit();
    }

    fn syntax_outside_expressions(*_, hir: *const HirFile): (*const SyntaxOutsideExpressions)! {
        if (_.syntax_outside_cache == null) {
            _.syntax_outside_cache = SyntaxOutsideExpressions.of(_.allocator, hir)?;
        }
        return &_.syntax_outside_cache.?;
    }

    fn get_names_by_text(*_, hir: *const HirFile): ([]const U32Pair)! {
        if (!_.names_by_text_ready) {
            let built = list_names_by_text(_.allocator, hir)?;
            _.names_by_text_cache.deinit();
            _.names_by_text_cache = move built;
            _.names_by_text_ready = true;
        }
        return _.names_by_text_cache.items;
    }

    fn ids_within(ranges: []const ByteRange): ByteRange {
        const entries = _.exprs_by_position.items;
        let start_id: u32 = 0;
        let end_id: u32 = 0;
        for (range of ranges) {
            const lo = partition_u64(entries, @as(u64, range.start) << 32);
            const hi_raw = partition_u64(entries, @as(u64, range.end) << 32);
            const hi = if (hi_raw > lo) hi_raw else lo;
            let idx = lo;
            while (idx < hi) : (idx += 1) {
                const id: u32 = @truncate(entries[idx]);
                if (start_id == end_id) {
                    start_id = id;
                    end_id = id + 1;
                } else {
                    if (id < start_id) start_id = id;
                    if (id + 1 > end_id) end_id = id + 1;
                }
            }
        }
        return ByteRange{ start: start_id, end: end_id };
    }
}

/// Each place of the file that names a variable, as (the variable, the expression), in ascending order.
fn list_names_by_variable(allocator: std.mem.Allocator, input: *const ResolveInput): std.array_list.Managed(U32Pair)! {
    const hir = input.hir;
    const bound = input.bound;
    let out = std.array_list.Managed(U32Pair).init(allocator);
    errdefer out.deinit();
    let idx: u32 = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        const expr = ExprId{ raw: idx };
        switch (hir.expr(expr).kind) {
            .Ident => switch (bound.binding(expr)) {
                .Symbol variable => out.append(U32Pair{ first: variable.raw, second: idx })?,
                .Arguments, .CommonJs, .Free => {},
            },
            else => {},
        }
    }
    sort_u32_pairs(*out);
    return out;
}

/// Each expression of the file that is a name, as (the name, the expression), in ascending order.
fn list_names_by_text(allocator: std.mem.Allocator, hir: *const HirFile): std.array_list.Managed(U32Pair)! {
    let out = std.array_list.Managed(U32Pair).init(allocator);
    errdefer out.deinit();
    let idx: u32 = 0;
    while (idx < hir.exprs.len) : (idx += 1) {
        switch (hir.expr(ExprId{ raw: idx }).kind) {
            .Ident name => out.append(U32Pair{ first: name.raw, second: idx })?,
            else => {},
        }
    }
    sort_u32_pairs(*out);
    return out;
}

fn entries_within(entries: []const U32Pair, keys: ByteRange): []const U32Pair {
    const start = partition_u32_pairs(entries, keys.start);
    const end_raw = partition_u32_pairs(entries, keys.end);
    const end = if (end_raw > start) end_raw else start;
    return entries[start..end];
}

pub struct ResolverOutput {
    mentioned: std.array_list.Managed(BuiltinId),
    mentions_text_evaluator_indirectly: bool = false,
    called_with_other_texts: std.array_list.Managed(BuiltinId),
    called_without_other_code: std.array_list.Managed(BuiltinId),
    called: std.array_list.Managed(BuiltinId),
    loaded: std.array_list.Managed(BuiltinId),
    exposed: std.array_list.Managed(BuiltinId),
    receivers: std.array_list.Managed(BuiltinId),
    handed_to_hooks_of_instanceof: std.array_list.Managed(BuiltinId),
    names_asked_for_that_are_not_listed: std.array_list.Managed(BuiltinAtomPair),
    imported_replacements: std.array_list.Managed(BuiltinExprPair),
    reads_name_leading_to_hook_of_instanceof: bool = false,
    linked_functions: std.array_list.Managed(RuntimeFunction),
    evaluated_texts: std.array_list.Managed(EvaluatedText),
    module_object_mentions: std.array_list.Managed(ModuleObjectMention),
    may_store_path_of_main_module: bool = false,
    stores_with_module_exports: std.array_list.Managed(ExprId),
    replaced_members: std.array_list.Managed(BuiltinId),
    opened_holders: std.array_list.Managed(BuiltinId),
    replaces_promise: bool = false,
    names_added: std.array_list.Managed(BuiltinAtomPair),
    spy_calls: std.array_list.Managed(SpyCall),
    hands_spy_on: bool = false,
    hands_mock_on: bool = false,
    resets_modules: bool = false,
    stores_loader_functions: bool = false,
    process_reaches_code_on_its_prototypes: bool = false,
    inspects_prototype_chain_of_process: bool = false,
    method_that_hands_out_global_object_may_come_out: bool = false,
    tables_of_loaders_written: std.array_list.Managed(ExprId),
    keys_taken_out_of_module_cache: std.array_list.Managed(KeyOfModuleCache),
    entries_deleted_from_module_cache: std.array_list.Managed(ExprId),
    entries_stored_in_module_cache: std.array_list.Managed(ExprId),
    places_that_hand_module_cache_on: std.array_list.Managed(ExprId),
    passed_module_caches: std.array_list.Managed(ExprId),
    keys_of_entries_handed_on: std.array_list.Managed(KeyOfModuleCache),
    loses_sight_of_module_cache: bool = false,
    hands_module_cache_on: bool = false,
    gets_at_entries_of_module_cache: bool = false,
    members_read: std.array_list.Managed(BuiltinName),
    escaped_objects: std.array_list.Managed(BuiltinId),
    reads_by_unknown_key: bool = false,
    may_call_evaluator: bool = false,
    global_object_may_be_looked_through: bool = false,
    aliases_global_object: bool = false,
    syntax: SyntaxWithHelpers = SyntaxWithHelpers.empty(),
    may_hand_values_to_natives: bool = false,
    roads_to_namespaces: RoadsToNamespaces = RoadsToNamespaces.empty(),
    namespace_names_read: std.array_list.Managed(BuiltinName),

    static fn init(allocator: std.mem.Allocator): ResolverOutput {
        const B = std.array_list.Managed(BuiltinId);
        const E = std.array_list.Managed(ExprId);
        const N = std.array_list.Managed(BuiltinName);
        const BA = std.array_list.Managed(BuiltinAtomPair);
        const KC = std.array_list.Managed(KeyOfModuleCache);
        return ResolverOutput{
            mentioned: B.init(allocator), called_with_other_texts: B.init(allocator), called_without_other_code: B.init(allocator),
            called: B.init(allocator), loaded: B.init(allocator), exposed: B.init(allocator), receivers: B.init(allocator),
            handed_to_hooks_of_instanceof: B.init(allocator), names_asked_for_that_are_not_listed: BA.init(allocator),
            imported_replacements: std.array_list.Managed(BuiltinExprPair).init(allocator),
            linked_functions: std.array_list.Managed(RuntimeFunction).init(allocator),
            evaluated_texts: std.array_list.Managed(EvaluatedText).init(allocator),
            module_object_mentions: std.array_list.Managed(ModuleObjectMention).init(allocator),
            stores_with_module_exports: E.init(allocator), replaced_members: B.init(allocator), opened_holders: B.init(allocator),
            names_added: BA.init(allocator), spy_calls: std.array_list.Managed(SpyCall).init(allocator),
            tables_of_loaders_written: E.init(allocator), keys_taken_out_of_module_cache: KC.init(allocator),
            entries_deleted_from_module_cache: E.init(allocator), entries_stored_in_module_cache: E.init(allocator),
            places_that_hand_module_cache_on: E.init(allocator), passed_module_caches: E.init(allocator),
            keys_of_entries_handed_on: KC.init(allocator), members_read: N.init(allocator),
            escaped_objects: B.init(allocator), namespace_names_read: N.init(allocator),
        };
    }

    ~init() {
        _.mentioned.deinit(); _.called_with_other_texts.deinit(); _.called_without_other_code.deinit();
        _.called.deinit(); _.loaded.deinit(); _.exposed.deinit(); _.receivers.deinit();
        _.handed_to_hooks_of_instanceof.deinit(); _.names_asked_for_that_are_not_listed.deinit();
        _.imported_replacements.deinit(); _.linked_functions.deinit(); _.evaluated_texts.deinit();
        _.module_object_mentions.deinit(); _.stores_with_module_exports.deinit();
        _.replaced_members.deinit(); _.opened_holders.deinit(); _.names_added.deinit();
        _.spy_calls.deinit(); _.tables_of_loaders_written.deinit();
        _.keys_taken_out_of_module_cache.deinit(); _.entries_deleted_from_module_cache.deinit();
        _.entries_stored_in_module_cache.deinit(); _.places_that_hand_module_cache_on.deinit();
        _.passed_module_caches.deinit(); _.keys_of_entries_handed_on.deinit();
        _.members_read.deinit(); _.escaped_objects.deinit(); _.namespace_names_read.deinit();
    }
}

pub enum HooksOfInstanceof: u8 {
    OnWhatIsNoBuiltin,
    Nowhere,
    Everywhere,
}

pub struct FunctionsReadingThis {
    found: std.AutoHashMap(FnId, void),
    is_any_this_of_nobody_known: bool = false,

    static fn init(allocator: std.mem.Allocator): FunctionsReadingThis {
        return FunctionsReadingThis{
            found: std.AutoHashMap(FnId, void).init(allocator),
            is_any_this_of_nobody_known: false,
        };
    }

    ~init() { _.found.deinit(); }
}

pub struct PartOfFile {
    ranges: []const ByteRange,
    facts: (*FileFacts)?,
    named_outside: std.AutoHashMap(SymbolId, void),
    named_outside_ready: bool = false,

    static fn new(allocator: std.mem.Allocator, ranges: []const ByteRange, facts: (*FileFacts)?): PartOfFile {
        return PartOfFile{
            ranges: ranges,
            facts: facts,
            named_outside: std.AutoHashMap(SymbolId, void).init(allocator),
            named_outside_ready: false,
        };
    }

    ~init() { _.named_outside.deinit(); }
}

pub struct Resolver {
    allocator: std.mem.Allocator,
    input: *const ResolveInput,
    states: ExprStates,
    part: PartOfFile?,
    has_seen_declarations: bool = false,
    aliases: std.AutoHashMap(SymbolId, AliasSource),
    exported_symbols: std.AutoHashMap(SymbolId, void),
    commonjs: CommonJsBuiltins,
    exposes_own_module_object: bool = false,
    exposes_own_require: bool = false,
    stores_to_exports: std.array_list.Managed(ExprId),
    may_hold_made_require: bool = false,
    hooks_of_instanceof_supposed: HooksOfInstanceof = .OnWhatIsNoBuiltin,
    functions_reading_this: FunctionsReadingThis,
    functions_reading_this_ready: bool = false,
    places_of_this: std.array_list.Managed(u32),
    places_of_this_ready: bool = false,
    ends_of_rows: std.AutoHashMap(ExprId, ExprId),
    whose_this_is_below: std.AutoHashMap(ExprId, WhoseThis),
    exposes_spy_receivers: bool? = null,
    uses_of_variables: std.AutoHashMap(SymbolId, std.array_list.Managed(ExprId)),
    uses_of_variables_ready: bool = false,
    values_of_functions: std.AutoHashMap(FnId, ExprId),
    values_of_functions_ready: bool = false,
    imported_spy_implementations: std.array_list.Managed(ExprId),
    imported_spy_implementations_ready: bool = false,
    output: ResolverOutput,
    names_by_variable: std.array_list.Managed(U32Pair),
    names_by_variable_ready: bool = false,
    names_by_text: std.array_list.Managed(U32Pair),
    names_by_text_ready: bool = false,
    kept_variables: std.AutoHashMap(KeptVariableKey, bool),
    variables_asked_for_numbers: std.AutoHashMap(NumberQueryKey, bool),
    variables_that_may_be_undefined: std.AutoHashMap(SymbolId, bool),
    variables_followed_to_symbols: std.AutoHashMap(SymbolFollowKey, bool),
    variables_let_out_of_sight: std.AutoHashMap(SymbolId, void),
    variables_let_out_of_sight_ready: bool = false,
    known_sets: KnownSets,
    evaluated: ByteRange,
    computed: std.array_list.Managed(ExprId),
    constructor_reads: std.array_list.Managed(ExprId),
    calls: std.array_list.Managed(ExprId),
    written_patterns: std.array_list.Managed(ExprId),
    found_or_this: std.array_list.Managed(ExprId),
    work_stack: std.array_list.Managed(ExprId),

    static fn new(allocator: std.mem.Allocator, input: *const ResolveInput, part: PartOfFile?): Resolver! {
        let evaluated = ByteRange{ start: 0, end: @intCast(input.hir.exprs.len) };
        if (p := part) {
            if (f := p.facts) { evaluated = f.ids_within(p.ranges); }
        }
        let states = ExprStates.init(allocator, evaluated)?;
        let may_hold_require = input.hir.imported_requires.len > 0;
        let has_node_mod = false;
        for (target of input.targets.items()) {
            if (target.module == .NodeModule) { has_node_mod = true; break; }
        }
        return Resolver{
            allocator: allocator, input: input, states: move states, part: part,
            aliases: std.AutoHashMap(SymbolId, AliasSource).init(allocator),
            exported_symbols: std.AutoHashMap(SymbolId, void).init(allocator),
            commonjs: CommonJsBuiltins.default(),
            stores_to_exports: std.array_list.Managed(ExprId).init(allocator),
            may_hold_made_require: may_hold_require || has_node_mod,
            functions_reading_this: FunctionsReadingThis.init(allocator),
            places_of_this: std.array_list.Managed(u32).init(allocator),
            ends_of_rows: std.AutoHashMap(ExprId, ExprId).init(allocator),
            whose_this_is_below: std.AutoHashMap(ExprId, WhoseThis).init(allocator),
            uses_of_variables: std.AutoHashMap(SymbolId, std.array_list.Managed(ExprId)).init(allocator),
            values_of_functions: std.AutoHashMap(FnId, ExprId).init(allocator),
            imported_spy_implementations: std.array_list.Managed(ExprId).init(allocator),
            output: ResolverOutput.init(allocator),
            names_by_variable: std.array_list.Managed(U32Pair).init(allocator),
            names_by_text: std.array_list.Managed(U32Pair).init(allocator),
            kept_variables: std.AutoHashMap(KeptVariableKey, bool).init(allocator),
            variables_asked_for_numbers: std.AutoHashMap(NumberQueryKey, bool).init(allocator),
            variables_that_may_be_undefined: std.AutoHashMap(SymbolId, bool).init(allocator),
            variables_followed_to_symbols: std.AutoHashMap(SymbolFollowKey, bool).init(allocator),
            variables_let_out_of_sight: std.AutoHashMap(SymbolId, void).init(allocator),
            known_sets: KnownSets.new(input.hir, input.bound, input.decisions, input.atoms),
            evaluated: evaluated,
            computed: std.array_list.Managed(ExprId).init(allocator),
            constructor_reads: std.array_list.Managed(ExprId).init(allocator),
            calls: std.array_list.Managed(ExprId).init(allocator),
            written_patterns: std.array_list.Managed(ExprId).init(allocator),
            found_or_this: std.array_list.Managed(ExprId).init(allocator),
            work_stack: std.array_list.Managed(ExprId).init(allocator),
        };
    }

    ~init() {
        _.aliases.deinit(); _.exported_symbols.deinit(); _.stores_to_exports.deinit();
        _.places_of_this.deinit(); _.ends_of_rows.deinit(); _.whose_this_is_below.deinit();
        let use_it = _.uses_of_variables.valueIterator();
        while (list_ptr := use_it.next()) { list_ptr.deinit(); }
        _.uses_of_variables.deinit(); _.values_of_functions.deinit();
        _.imported_spy_implementations.deinit(); _.names_by_variable.deinit(); _.names_by_text.deinit();
        _.kept_variables.deinit(); _.variables_asked_for_numbers.deinit();
        _.variables_that_may_be_undefined.deinit(); _.variables_followed_to_symbols.deinit();
        _.variables_let_out_of_sight.deinit(); _.computed.deinit(); _.constructor_reads.deinit();
        _.calls.deinit(); _.written_patterns.deinit(); _.found_or_this.deinit(); _.work_stack.deinit();
    }

    fn known_set(*_, expr: ExprId): []const Constant { return _.known_sets.of(expr); }
    fn state(expr: ExprId): ExprState { return _.states.get(expr); }
    fn held_value_of(expr: ExprId): ResolvedValue? {
        return switch (_.state(_.input.hir.skip_type_assertions(expr))) { .Held val => val, else => null };
    }
    fn is_resolved(expr: ExprId): bool {
        return switch (_.state(expr)) { .Builtin, .Held, .Intrinsic => true, else => false };
    }
    fn is_unvisited(expr: ExprId): bool { return _.states.code(expr) == UNVISITED; }
    fn ranges(): ([]const ByteRange)? { return if (p := _.part) p.ranges else null; }
    fn facts(): (*FileFacts)? { return if (p := _.part) p.facts else null; }
    fn evaluated_exprs(): ByteRange { return _.evaluated; }
    fn evaluated_calls(): []const ExprId { return _.calls.items; }
    fn outermost_assertion_of(value: ExprId): ExprId { return written_members.outermost_assertion_of(_, value); }
    fn constant_text(argument: ExprId): Atom? { return evaluated_text.constant_text(_, argument); }

    fn set_state(*_, expr: ExprId, st: ExprState)! {
        switch (st) {
            .Unresolved => _.states.set_code(expr, UNRESOLVED),
            .NotEvaluated => _.states.set_code(expr, NOT_EVALUATED),
            .Unvisited => _.states.set_code(expr, UNVISITED),
            .InProgress => _.states.set_code(expr, IN_PROGRESS),
            else => _.states.set_found(expr, st)?,
        }
    }

    fn is_exported(symbol: SymbolId): bool {
        if (_.exported_symbols.contains(symbol)) return true;
        if (f := _.facts()) {
            if (f.symbols_exported_by_name.contains(symbol)) return true;
            if (_.has_seen_declarations && f.symbols_exported_where_declared.contains(symbol)) return true;
        }
        return false;
    }

    fn add_declared_aliases_of_part(*_, part_ranges: []const ByteRange, f: *const FileFacts)! {
        _.has_seen_declarations = true;
        const ids = _.states.ids();
        for (pair of entries_within(f.aliases_by_initializer.items, ids)) {
            const entry = &f.declared_aliases.items[usize(pair.second)];
            if (!_.aliases.contains(entry.symbol)) {
                _.aliases.put(entry.symbol, entry.source.clone(_.allocator)?)?;
            }
        }
        for (range of part_ranges) {
            for (pair of entries_within(f.aliases_by_position.items, range)) {
                const entry = &f.declared_aliases.items[usize(pair.second)];
                if (!_.aliases.contains(entry.symbol)) {
                    _.aliases.put(entry.symbol, entry.source.clone(_.allocator)?)?;
                }
            }
        }
    }

    fn value_of(expr: ExprId): ResolvedValue? {
        return switch (_.state(_.input.hir.skip_type_assertions(expr))) {
            .Builtin val => val,
            .Intrinsic intr => switch (intr) {
                .Builtin id => ResolvedValue.object(BuiltinPath{ id: id, mutability: .AlwaysLocked }),
                else => null,
            },
            else => null,
        };
    }

    fn symbol_that_key_is(*_, key: ExprId): SymbolKeyResult? {
        const value = _.value_of(key) ?? return null;
        const symbol = table.well_known_symbol(value.path.id) ?? return null;
        let followed = std.array_list.Managed(SymbolFollowKey).init(_.allocator);
        defer followed.deinit();
        const is_found = _.leads_to_symbol(key, *followed) catch false;
        if (followed.items.len > 1) {
            for (k of followed.items) {
                _.variables_followed_to_symbols.put(k, is_found) catch {};
            }
        }
        return if (is_found) SymbolKeyResult{ value: value, symbol: symbol } else null;
    }

    fn leads_to_symbol(key: ExprId, followed: *std.array_list.Managed(SymbolFollowKey)): bool! {
        const hir = _.input.hir;
        const bound = _.input.bound;
        let is_key_itself = true;
        let current = key;
        let marked: SymbolFollowKey? = null;
        let next_mark: usize = 8;
        while (true) {
            current = hir.skip_type_assertions(current);
            switch (hir.expr(current).kind) {
                .Dot d => {
                    const is_const = if (v := _.value_of(current)) v.path.mutability == .AlwaysLocked else false;
                    if (d.chain == .No) {
                        is_key_itself = false;
                    } else if (is_key_itself && !is_const) {
                        return false;
                    }
                    const mk = hir.member_key(current) ?? return false;
                    current = mk.object;
                },
                .Index idx => {
                    const is_const = if (v := _.value_of(current)) v.path.mutability == .AlwaysLocked else false;
                    if (idx.chain == .No) {
                        is_key_itself = false;
                    } else if (is_key_itself && !is_const) {
                        return false;
                    }
                    const mk = hir.member_key(current) ?? return false;
                    current = mk.object;
                },
                .Binary b => {
                    if (b.op == .Comma) { current = b.right; } else return true;
                },
                .Ident => switch (bound.binding(current)) {
                    .Symbol variable => {
                        const is_filled_once = bound.initial_state(variable) == .Uninitialized;
                        const may_be_replaced = _.input.runs_tests && _.is_exported(variable);
                        const place = SymbolFollowKey{ symbol: variable, is_key_itself: is_key_itself };
                        const hit_mark = if (m := marked) m.eql(place) else false;
                        if (!is_filled_once || may_be_replaced || hit_mark) return false;
                        if (known := _.variables_followed_to_symbols.get(place)) return known;
                        followed.append(place)?;
                        if (followed.items.len == next_mark) {
                            marked = place;
                            next_mark *= 2;
                        }
                        switch (bound.binding_initializer(hir, variable)) {
                            .Expression initializer => { current = initializer; },
                            .PatternProperty pp => { is_key_itself = false; current = pp.source; },
                            else => return false,
                        }
                    },
                    else => return true,
                },
                else => return true,
            }
        }
    }

    fn is_within(position: u32): bool {
        const rs = _.ranges() ?? return true;
        if (rs.len == 1) return position >= rs[0].start && position < rs[0].end;
        let lo: usize = 0;
        let hi: usize = rs.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            if (rs[mid].start <= position) { lo = mid + 1; } else { hi = mid; }
        }
        return lo > 0 && position < rs[lo - 1].end;
    }

    fn names_of(*_, variable: SymbolId): std.array_list.Managed(ExprId)! {
        if (!_.names_by_variable_ready) {
            let built = list_names_by_variable(_.allocator, _.input)?;
            _.names_by_variable.deinit();
            _.names_by_variable = move built;
            _.names_by_variable_ready = true;
        }
        let out = std.array_list.Managed(ExprId).init(_.allocator);
        errdefer out.deinit();
        const slice = entries_within(_.names_by_variable.items, ByteRange{ start: variable.raw, end: variable.raw + 1 });
        for (pair of slice) { out.append(ExprId{ raw: pair.second })?; }
        return out;
    }

    fn places_that_write(*_, name: Atom): std.array_list.Managed(ExprId)! {
        let slice: []const U32Pair = undefined;
        if (f := _.facts()) {
            slice = f.get_names_by_text(_.input.hir)?;
        } else {
            if (!_.names_by_text_ready) {
                let built = list_names_by_text(_.allocator, _.input.hir)?;
                _.names_by_text.deinit();
                _.names_by_text = move built;
                _.names_by_text_ready = true;
            }
            slice = _.names_by_text.items;
        }
        let out = std.array_list.Managed(ExprId).init(_.allocator);
        errdefer out.deinit();
        const found = entries_within(slice, ByteRange{ start: name.raw, end: name.raw + 1 });
        for (pair of found) { out.append(ExprId{ raw: pair.second })?; }
        return out;
    }

    fn is_named_outside(*_, symbol: SymbolId): bool! {
        if (_.part == null) return false;
        if (!_.part.?.named_outside_ready) {
            const input = _.input;
            let idx: u32 = 0;
            while (idx < input.hir.exprs.len) : (idx += 1) {
                const expr = ExprId{ raw: idx };
                if (input.hir.expr(expr).kind == .Ident && !_.is_within(input.hir.expr(expr).pos)) {
                    switch (input.bound.binding(expr)) {
                        .Symbol sym => _.part.?.named_outside.put(sym, {})?,
                        .Arguments, .CommonJs, .Free => {},
                    }
                }
            }
            _.part.?.named_outside_ready = true;
        }
        return _.part.?.named_outside.contains(symbol);
    }

    fn is_evaluated(expr: ExprId): bool {
        const input = _.input;
        if (!_.is_within(input.hir.expr(expr).pos)) return false;
        if (input.hir.expr(expr).kind == .Ident && !input.bound.is_evaluated_ident(expr)) return false;
        if (input.decisions.is_dead_expr(expr)) return false;
        return input.bound.parent_of_expr(expr) != .None;
    }

    fn mark_unevaluated_exprs(*_)! {
        const input = _.input;
        const operands = input.bound.type_query_operands;
        let tq_idx: usize = 0;
        while (tq_idx < operands.len && operands[tq_idx].raw < _.evaluated.start) : (tq_idx += 1) {}
        let eval_start: u32 = 0;
        let eval_end: u32 = 0;
        let raw = _.evaluated.start;
        while (raw < _.evaluated.end) : (raw += 1) {
            const expr = ExprId{ raw: raw };
            while (tq_idx < operands.len && operands[tq_idx].raw < raw) : (tq_idx += 1) {}
            const is_in_tq = tq_idx < operands.len && operands[tq_idx].raw == raw;
            if (is_in_tq || !_.is_evaluated(expr)) {
                _.states.set_code(expr, NOT_EVALUATED);
                continue;
            }
            if (eval_start == eval_end) eval_start = raw;
            eval_end = raw + 1;
            const kind = input.hir.expr(expr).kind;
            if (kind == .Call || kind == .New) _.calls.append(expr)?;
            switch (input.decisions.decision(expr)) {
                .Unknown => {
                    if (can_stand_for_builtin(kind) || (input.runs_tests && kind == .Cond)) {
                        _.computed.append(expr)?;
                        let reads_ctor = false;
                        switch (kind) {
                            .Dot d => { reads_ctor = d.name.eql(resolve_mod.KNOWN_CONSTRUCTOR); },
                            .Index => {
                                if (mk := input.hir.member_key(expr)) {
                                    switch (mk.key) {
                                        .Name n => { reads_ctor = n.eql(resolve_mod.KNOWN_CONSTRUCTOR); },
                                        else => {},
                                    }
                                }
                            },
                            else => {},
                        }
                        if (reads_ctor) _.constructor_reads.append(expr)?;
                    } else {
                        if (kind == .This || kind == .Super) _.found_or_this.append(expr)?;
                        _.states.set_code(expr, UNRESOLVED);
                    }
                },
                .Constant, .Data, .DeferredData => {
                    if (kind == .This || kind == .Super) _.found_or_this.append(expr)?;
                    _.states.set_code(expr, UNRESOLVED);
                },
                .GlobalPath path => {
                    const st = paths_mod.resolve_global_path(_, path);
                    if (st.is_found() || kind == .This) _.found_or_this.append(expr)?;
                    if (!st.is_found()) unnamed_uses.note_names_of_path(_, path)?;
                    _.set_state(expr, st)?;
                },
            }
        }
        _.evaluated = ByteRange{ start: eval_start, end: eval_end };
    }

    fn mark_aliases(): std.array_list.Managed(u64)! {
        const word_count = (_.input.bound.symbols.len + 63) / 64;
        let marked = std.array_list.Managed(u64).init(_.allocator);
        errdefer marked.deinit();
        marked.appendNTimes(0, word_count)?;
        let it = _.aliases.keyIterator();
        while (sym_ptr := it.next()) {
            const sym = sym_ptr.*;
            const bit: u6 = @intCast(sym.raw % 64);
            marked.items[usize(sym.raw / 64)] |= (@as(u64, 1) << bit);
        }
        return marked;
    }

    fn resolve_exprs(*_)! {
        const hir = _.input.hir;
        const bound = _.input.bound;
        let has_alias_bits = _.part == null;
        let alias_bits = std.array_list.Managed(u64).init(_.allocator);
        defer alias_bits.deinit();
        if (has_alias_bits) {
            let built = _.mark_aliases()?;
            alias_bits.deinit();
            alias_bits = move built;
        }
        let idx: usize = 0;
        while (idx < _.computed.items.len) : (idx += 1) {
            const expr = _.computed.items[idx];
            if (!_.is_unvisited(expr)) continue;
            let no_alias = false;
            if (has_alias_bits && hir.expr(expr).kind == .Ident) {
                switch (bound.binding(expr)) {
                    .Symbol sym => {
                        const bit: u6 = @intCast(sym.raw % 64);
                        no_alias = ((alias_bits.items[usize(sym.raw / 64)] >> bit) & 1) == 0;
                    },
                    else => {},
                }
            }
            if (no_alias) {
                _.states.set_code(expr, UNRESOLVED);
            } else {
                _.resolve(expr)?;
            }
        }
        sort_expr_ids(*_.found_or_this);
    }

    fn resolve(*_, start: ExprId)! {
        let expr = start;
        while (true) {
            switch (_.take_step(expr)?) {
                .Dependency dep => {
                    _.states.set_code(expr, IN_PROGRESS);
                    _.work_stack.append(expr)?;
                    expr = dep;
                },
                .State st => {
                    if (st.is_found()) _.found_or_this.append(expr)?;
                    _.set_state(expr, st)?;
                    if (waiting := _.work_stack.pop()) {
                        expr = waiting;
                    } else {
                        return;
                    }
                },
            }
        }
    }

    fn take_step(*_, expr: ExprId): Step! {
        switch (_.input.hir.expr(expr).kind) {
            .Ident name => {
                const symbol = switch (_.input.bound.binding(expr)) {
                    .Symbol sym => sym,
                    .Free => return Step{ State: paths_mod.compute_free_name_state(_, expr, name) },
                    .CommonJs variable => return Step{ State: module_values.compute_commonjs_state(_, expr, variable, name) },
                    .Arguments => return Step{ State: .Unresolved },
                };
                const source = _.aliases.get(symbol) ?? return Step{ State: .Unresolved };
                switch (source) {
                    .Initializer init_src => {
                        if (dep := _.find_unvisited(init_src.initializer)) return Step{ Dependency: dep };
                    },
                    .Known => {},
                }
                return Step{ State: aliases_mod.compute_symbol_state(_, expr, symbol)? };
            },
            else => {
                if (dep := _.find_unvisited_dependency(expr)) return Step{ Dependency: dep };
                return Step{ State: _.compute_state(expr)? };
            },
        }
    }

    fn find_unvisited(operand: ExprId): ExprId? {
        const unwrapped = _.input.hir.skip_type_assertions(operand);
        return if (_.is_unvisited(unwrapped)) unwrapped else null;
    }

    fn asks_who_loads(init_test: ExprId): bool {
        const hir = _.input.hir;
        let test_expr = init_test;
        while (true) {
            switch (hir.expr(test_expr).kind) {
                .Binary b => {
                    if (b.op == .Or && _.asks_who_loads(b.right)) {
                        test_expr = b.left;
                    } else if (b.op == .BitAnd) {
                        test_expr = b.left;
                    } else {
                        return _.is_loader_check_store(test_expr);
                    }
                },
                .Unary u => {
                    if (u.op == .Not) { test_expr = u.operand; } else return _.is_loader_check_store(test_expr);
                },
                else => return _.is_loader_check_store(test_expr),
            }
        }
    }

    fn is_loader_check_store(test_expr: ExprId): bool {
        const hir = _.input.hir;
        const atoms = _.input.atoms;
        return switch (hir.expr(test_expr).kind) {
            .Assign a => {
                if (a.op == null || a.op.? != .Nullish) return false;
                return switch (hir.expr(a.target).kind) {
                    .Ident name => {
                        const bytes = atoms.bytes(name);
                        return std.mem.eql(u8, bytes, resolve_mod.LOADED_BY_WORKER)
                            || std.mem.eql(u8, bytes, resolve_mod.LOADED_BELOW_VITEST)
                            || std.mem.eql(u8, bytes, resolve_mod.GLOBALS_LEFT_ALONE);
                    },
                    else => false,
                };
            },
            else => false,
        };
    }

    fn find_unvisited_dependency(expr: ExprId): ExprId? {
        const hir = _.input.hir;
        if (mk := hir.member_key(expr)) {
            if (dep := _.find_unvisited(mk.object)) return dep;
            return switch (mk.key) {
                .Computed computed => _.find_unvisited(computed),
                .Name, .PrivateName => null,
            };
        }
        return switch (hir.expr(expr).kind) {
            .Binary b => if (b.op == .Comma || b.op == .And) _.find_unvisited(b.right) else null,
            .Call call => _.find_unvisited(hir.call(call).callee),
            .Cond cond => _.find_unvisited(hir.branches(cond.branches).no),
            else => null,
        };
    }

    fn compute_state(*_, expr: ExprId): ExprState! {
        const hir = _.input.hir;
        return switch (hir.expr(expr).kind) {
            .Dot, .Index => {
                if (mod := resolve_mod.find_module_printed_as_require(hir, _.input.bound, expr)) {
                    return module_values.compute_commonjs_state(_, mod, .Require, resolve_mod.KNOWN_REQUIRE);
                }
                return paths_mod.compute_member_state(_, expr);
            },
            .Call => paths_mod.compute_call_state(_, expr),
            .Await promise => imports_mod.compute_state_of_awaited_import(_, promise),
            .ImportMeta => module_values.compute_import_meta_state(_),
            .Binary b => {
                if (b.op == .Comma) {
                    if (v := _.value_of(b.right)) return ExprState.of_value(v.with_side_effects());
                    return .Unresolved;
                }
                if (b.op == .And) {
                    if (v := _.value_of(b.right) ?? _.held_value_of(b.right)) {
                        if (table.canonical_id(v.path.id) == .ModuleObject) {
                            return ExprState{ Held: v.with_side_effects() };
                        }
                    }
                }
                return .Unresolved;
            },
            .Cond cond => {
                if (!_.asks_who_loads(cond.test_expr)) return .Unresolved;
                const of_runner = hir.branches(cond.branches).no;
                if (v := _.value_of(of_runner) ?? _.held_value_of(of_runner)) {
                    return ExprState{ Held: v.with_side_effects() };
                }
                return .Unresolved;
            },
            else => .Unresolved,
        };
    }

    fn finish(move _): ResolvedBuiltins! {
        const allocator = _.allocator;
        const input = _.input;
        let symbols = aliases_mod.collect_symbol_paths(*_)?;
        errdefer symbols.deinit();
        let names_in_patterns = aliases_mod.collect_paths_read_by_patterns(*_)?;
        errdefer names_in_patterns.deinit();
        const may_call_unnamed_evaluator = unnamed_uses.may_read_function_constructor(&_);

        for (entry of symbols.items) { _.output.mentioned.append(entry.path.id)?; }

        let mentioned_tmp = sorted_unique_ids(allocator, _.output.mentioned.items)?;
        defer mentioned_tmp.deinit();
        let called_with_other = sorted_unique_ids(allocator, _.output.called_with_other_texts.items)?;
        defer called_with_other.deinit();
        filter_not_in_sorted(*called_with_other, mentioned_tmp.items);
        let called_without_other = sorted_unique_ids(allocator, _.output.called_without_other_code.items)?;
        defer called_without_other.deinit();
        filter_not_in_sorted(*called_without_other, mentioned_tmp.items);
        filter_not_in_sorted(*called_without_other, called_with_other.items);

        mentioned_tmp.appendSlice(called_with_other.items)?;
        mentioned_tmp.appendSlice(called_without_other.items)?;
        let mentioned = sorted_unique_ids(allocator, mentioned_tmp.items)?;
        errdefer mentioned.deinit();
        let exposed = sorted_unique_ids(allocator, _.output.exposed.items)?;
        errdefer exposed.deinit();
        let members_read = sorted_unique_names(allocator, _.output.members_read.items)?;
        defer members_read.deinit();
        let escaped_objects = sorted_unique_ids(allocator, _.output.escaped_objects.items)?;
        defer escaped_objects.deinit();
        let ns_names_read = sorted_unique_names(allocator, _.output.namespace_names_read.items)?;
        defer ns_names_read.deinit();
        let receivers = sorted_unique_ids(allocator, _.output.receivers.items)?;
        defer receivers.deinit();

        const m = Mentions{
            mentioned: mentioned.items, called_with_other_texts: called_with_other.items,
            called_without_other_code: called_without_other.items, exposed: exposed.items,
            linked_functions: _.output.linked_functions.items, members_read: members_read.items,
            escaped_objects: escaped_objects.items, reads_by_unknown_key: _.output.reads_by_unknown_key,
            may_call_evaluator: _.output.may_call_evaluator,
            global_object_may_be_looked_through: _.output.global_object_may_be_looked_through,
            aliases_global_object: _.output.aliases_global_object, syntax: _.output.syntax,
            may_hand_values_to_natives: _.output.may_hand_values_to_natives,
            roads_to_namespaces: _.output.roads_to_namespaces, namespace_names_read: ns_names_read.items,
            called: _.output.called.items, receivers: receivers.items,
            dialect: input.dialect, language_members: input.language_members,
        };
        let uses = RuntimeUses.of_mentions(allocator, &m, input.platform)?;
        errdefer uses.~init();

        let called_filtered = filter_leads_alone(allocator, _.output.called.items, input.runs_tests)?;
        defer called_filtered.deinit();
        let handed_filtered = filter_leads_alone(allocator, exposed.items, input.runs_tests)?;
        defer handed_filtered.deinit();
        const unknown_loads: UnknownLoads = switch (input.dialect) {
            .Program => find_unknown_loads(allocator, _.output.loaded.items, called_filtered.items, handed_filtered.items, input.platform)?,
            .Runtime => .None,
        };

        let where_hooks: WhereMoreIsHandedOn? = null;
        if (_.output.handed_to_hooks_of_instanceof.items.len > 0) {
            where_hooks = build_where_handed_on(
                allocator,
                &m,
                _.output.loaded.items,
                _.output.called.items,
                exposed.items,
                _.output.handed_to_hooks_of_instanceof.items,
                input.runs_tests,
                input.platform,
            )?;
        }

        let where_tests_lay: WhereTestsLayNamesAbove? = null;
        if (_.output.names_asked_for_that_are_not_listed.items.len > 0) {
            let obj_raw = std.array_list.Managed(BuiltinId).init(allocator);
            defer obj_raw.deinit();
            for (asked of _.output.names_asked_for_that_are_not_listed.items) { obj_raw.append(asked.id)?; }
            let objects = sorted_unique_ids(allocator, obj_raw.items)?;
            defer objects.deinit();
            let opened_res = written_members.find_what_opens_where_handed_on(allocator, objects.items)?;
            let held = build_where_handed_on(
                allocator, &m, _.output.loaded.items, _.output.called.items, exposed.items,
                objects.items, input.runs_tests, input.platform,
            )?;
            let names_copy = std.array_list.Managed(BuiltinAtomPair).init(allocator);
            errdefer names_copy.deinit();
            names_copy.appendSlice(_.output.names_asked_for_that_are_not_listed.items)?;
            where_tests_lay = WhereTestsLayNamesAbove{
                held: move held,
                names_asked_for: move names_copy,
                replaced_members: sorted_unique_ids(allocator, opened_res.members.items)?,
                opened_holders: sorted_unique_ids(allocator, opened_res.opened.items)?,
                stores_loader_functions: opened_res.stores_loader_functions,
            };
        }

        let exposed_receivers: ExposedReceivers? = null;
        if (_.output.imported_replacements.items.len > 0) {
            let rec_raw = std.array_list.Managed(BuiltinId).init(allocator);
            defer rec_raw.deinit();
            for (rep of _.output.imported_replacements.items) { rec_raw.append(rep.id)?; }
            let rec_unique = sorted_unique_ids(allocator, rec_raw.items)?;
            defer rec_unique.deinit();
            let opened_res = written_members.find_what_opens_where_handed_on(allocator, rec_unique.items)?;
            let handed_raw = std.array_list.Managed(BuiltinId).init(allocator);
            defer handed_raw.deinit();
            handed_raw.appendSlice(rec_unique.items)?;
            for (asked of _.output.names_asked_for_that_are_not_listed.items) { handed_raw.append(asked.id)?; }
            handed_raw.appendSlice(_.output.handed_to_hooks_of_instanceof.items)?;
            let handed_unique = sorted_unique_ids(allocator, handed_raw.items)?;
            defer handed_unique.deinit();
            let held = build_where_handed_on(
                allocator, &m, _.output.loaded.items, _.output.called.items, exposed.items,
                handed_unique.items, input.runs_tests, input.platform,
            )?;
            exposed_receivers = ExposedReceivers{
                held: move held,
                replaced_members: sorted_unique_ids(allocator, opened_res.members.items)?,
                opened_holders: sorted_unique_ids(allocator, opened_res.opened.items)?,
                stores_loader_functions: opened_res.stores_loader_functions,
            };
        }

        let any_lists_symbols = false;
        for (id of mentioned.items) { if (lists_or_traps_symbols(id)) { any_lists_symbols = true; break; } }
        let any_holds_hook = false;
        for (id of exposed.items) { if (holds_what_leads_to_hook_of_instanceof(id)) { any_holds_hook = true; break; } }
        let any_mentioned_eval = false;
        for (id of mentioned.items) {
            if (runtime_uses.is_evaluator(table.canonical_id(id))) { any_mentioned_eval = true; break; }
        }
        const can_list_symbols = input.dialect == .Program
            && (input.runs_tests || _.output.reads_name_leading_to_hook_of_instanceof || any_lists_symbols || any_holds_hook);
        const can_come_by_hook = can_list_symbols
            || (input.dialect == .Program && (uses.lets_in_what_nobody_names || any_mentioned_eval));

        let any_eval_called = false;
        for (id of _.output.called.items) { if (evaluates_text(id)) { any_eval_called = true; break; } }
        if (!any_eval_called) {
            for (id of _.output.handed_to_hooks_of_instanceof.items) {
                if (evaluates_text(id)) { any_eval_called = true; break; }
            }
        }
        const source_evaluator_escapes = _.output.mentions_text_evaluator_indirectly || any_eval_called;

        let any_proxy = false;
        if (input.dialect == .Program) {
            for (id of _.output.called.items) { if (table.root_of(id) == .Proxy) { any_proxy = true; break; } }
            if (!any_proxy) {
                for (id of _.output.handed_to_hooks_of_instanceof.items) {
                    if (table.root_of(id) == .Proxy) { any_proxy = true; break; }
                }
            }
        }
        const reaches_module_cache = input.dialect == .Program && _.output.gets_at_entries_of_module_cache;

        let names_plugin = false;
        for (id of mentioned.items) {
            if (table.canonical_id(id) == .BunPlugin || table.resets_modules(id)) { names_plugin = true; break; }
        }

        let exprs = std.array_list.Managed(ExprResolvedPair).init(allocator);
        errdefer exprs.deinit();
        let expr_bits = std.array_list.Managed(u64).init(allocator);
        errdefer expr_bits.deinit();
        expr_bits.appendNTimes(0, (input.hir.exprs.len + 63) / 64)?;
        let exprs_with_side_effects = std.array_list.Managed(ExprId).init(allocator);
        errdefer exprs_with_side_effects.deinit();

        for (expr of _.found_or_this.items) {
            let resolved: Resolved = undefined;
            switch (_.states.get(expr)) {
                .Builtin val => {
                    if (val.kind != .Object) continue;
                    if (val.has_side_effects) exprs_with_side_effects.append(expr)?;
                    resolved = Resolved{ Builtin: val.path };
                },
                .DynamicGlobal path => { resolved = Resolved{ DynamicGlobal: path }; },
                .Intrinsic intr => { resolved = Resolved{ Intrinsic: intr }; },
                else => continue,
            }
            exprs.append(ExprResolvedPair{ expr: expr, resolved: resolved })?;
            const bit: u6 = @intCast(expr.idx() % 64);
            expr_bits.items[expr.idx() / 64] |= (@as(u64, 1) << bit);
        }

        sort_spy_calls(*_.output.spy_calls);
        const exposes_global = binary_search_id(exposed.items, .GlobalThis);

        return ResolvedBuiltins{
            exprs: move exprs, expr_bits: move expr_bits, exprs_with_side_effects: move exprs_with_side_effects,
            symbols: move symbols, names_in_patterns: move names_in_patterns, commonjs: _.commonjs,
            evaluated_texts: move _.output.evaluated_texts, module_object_mentions: move _.output.module_object_mentions,
            may_store_path_of_main_module: _.output.may_store_path_of_main_module, exposes_global_object: exposes_global,
            stores_with_module_exports: move _.output.stores_with_module_exports,
            replaced_members: sorted_unique_ids(allocator, _.output.replaced_members.items)?,
            opened_holders: sorted_unique_ids(allocator, _.output.opened_holders.items)?,
            replaces_promise: _.output.replaces_promise, names_added: move _.output.names_added,
            spy_calls: move _.output.spy_calls, hands_spy_on: _.output.hands_spy_on, hands_mock_on: _.output.hands_mock_on,
            resets_modules: _.output.resets_modules, stores_loader_functions: _.output.stores_loader_functions,
            process_reaches_code_on_its_prototypes: _.output.process_reaches_code_on_its_prototypes || any_proxy,
            inspects_prototype_chain_of_process: _.output.inspects_prototype_chain_of_process,
            method_that_hands_out_global_object_may_come_out: _.output.method_that_hands_out_global_object_may_come_out,
            tables_of_loaders_written: move _.output.tables_of_loaders_written, mentioned: move mentioned,
            source_evaluator_escapes: source_evaluator_escapes, may_call_unnamed_evaluator: may_call_unnamed_evaluator,
            exposed: move exposed, uses: move uses, unknown_loads: unknown_loads,
            where_hooks_of_instanceof_exist: move where_hooks, where_tests_lay_names_above: move where_tests_lay,
            imported_replacements: move _.output.imported_replacements, exposed_receivers: move exposed_receivers,
            can_come_by_hook_of_instanceof: can_come_by_hook,
            keys_of_entries_handed_on: move _.output.keys_of_entries_handed_on,
            entries_deleted_from_module_cache: move _.output.entries_deleted_from_module_cache,
            entries_stored_in_module_cache: move _.output.entries_stored_in_module_cache,
            places_that_hand_module_cache_on: move _.output.places_that_hand_module_cache_on,
            passed_module_caches: move _.output.passed_module_caches,
            keys_taken_out_of_module_cache: move _.output.keys_taken_out_of_module_cache,
            loses_sight_of_module_cache: _.output.loses_sight_of_module_cache || names_plugin,
            hands_module_cache_on: _.output.hands_module_cache_on, names_plugin: names_plugin,
            reaches_module_cache: reaches_module_cache,
        };
    }
}

fn can_stand_for_builtin(kind: ExprKind): bool {
    return switch (kind) {
        .Ident, .Dot, .Index, .Call, .Await, .ImportMeta => true,
        .Binary b => b.op == .Comma || b.op == .And,
        else => false,
    };
}

fn lists_or_traps_symbols(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    for (item of runtime_uses.ENTRIES_LEADING_TO_HOOK_OF_INSTANCEOF) {
        if (item == canon) return true;
    }
    return false;
}

fn holds_what_leads_to_hook_of_instanceof(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    return canon == .GlobalThis || canon == .Symbol || canon == .Object || canon == .Reflect;
}

pub fn evaluates_text(id: BuiltinId): bool {
    const flag = table.BuiltinFlags.EVALUATES_TEXT;
    return table.has_flag(id, flag) || table.has_flag(table.canonical_id(id), flag);
}

pub fn is_of_loader(id: BuiltinId): bool {
    const canon = table.canonical_id(id);
    const root = table.root_of(canon);
    if (runtime_uses.is_unknown_module_loader(canon)) return true;
    if (mod := table.entry(root).module) { if (mod == .NodeModule) return true; }
    const root_canon = table.canonical_id(root);
    return root_canon == .ModuleObject || root_canon == .ModuleRequire || root_canon == .ModuleRequireMain;
}

fn find_unknown_loads(
    allocator: std.mem.Allocator,
    loaded: []const BuiltinId,
    called: []const BuiltinId,
    exposed: []const BuiltinId,
    platform: Platforms,
): UnknownLoads! {
    if (!runtime_uses.reaches_unknown_module_loader(allocator, loaded, called, exposed, platform)?) {
        return .None;
    }
    const get_builtin_canon = table.canonical_id(.ProcessGetBuiltinModule);
    let all_take_paths = true;
    for (id of loaded) { if (table.canonical_id(id) == get_builtin_canon) { all_take_paths = false; break; } }
    if (all_take_paths) {
        for (id of called) { if (table.canonical_id(id) == get_builtin_canon) { all_take_paths = false; break; } }
    }
    if (all_take_paths) {
        for (id of exposed) { if (table.canonical_id(id) == get_builtin_canon) { all_take_paths = false; break; } }
    }
    if (all_take_paths) return .OfPaths;

    let f_loaded = filter_out_builtin(allocator, loaded, get_builtin_canon)?;
    defer f_loaded.deinit();
    let f_called = filter_out_builtin(allocator, called, get_builtin_canon)?;
    defer f_called.deinit();
    let f_exposed = filter_out_builtin(allocator, exposed, get_builtin_canon)?;
    defer f_exposed.deinit();
    if (runtime_uses.reaches_unknown_module_loader(allocator, f_loaded.items, f_called.items, f_exposed.items, platform)?) {
        return .OfPaths;
    }
    return .OfBuiltinModules;
}

fn filter_out_builtin(allocator: std.mem.Allocator, list: []const BuiltinId, excluded: BuiltinId): std.array_list.Managed(BuiltinId)! {
    let out = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer out.deinit();
    for (id of list) { if (table.canonical_id(id) != excluded) out.append(id)?; }
    return out;
}

fn filter_leads_alone(allocator: std.mem.Allocator, list: []const BuiltinId, runs_tests: bool): std.array_list.Managed(BuiltinId)! {
    let out = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer out.deinit();
    for (id of list) {
        if (!(runs_tests && !is_of_loader(id))) out.append(id)?;
    }
    return out;
}

fn build_where_handed_on(
    allocator: std.mem.Allocator,
    base_mentions: *const Mentions,
    loaded: []const BuiltinId,
    base_called: []const BuiltinId,
    base_exposed: []const BuiltinId,
    handed_on: []const BuiltinId,
    runs_tests: bool,
    platform: Platforms,
): WhereMoreIsHandedOn! {
    let called = std.array_list.Managed(BuiltinId).init(allocator);
    defer called.deinit();
    called.appendSlice(base_called)?;
    let exposed_raw = std.array_list.Managed(BuiltinId).init(allocator);
    defer exposed_raw.deinit();
    exposed_raw.appendSlice(base_exposed)?;
    for (id of handed_on) { mentions.expose_in(*called, *exposed_raw, id)?; }
    let exposed = sorted_unique_ids(allocator, exposed_raw.items)?;
    defer exposed.deinit();

    let next_mentions = base_mentions.*;
    next_mentions.exposed = exposed.items;
    next_mentions.called = called.items;
    let uses = RuntimeUses.of_mentions(allocator, &next_mentions, platform)?;
    errdefer uses.~init();

    let f_called = filter_leads_alone(allocator, called.items, runs_tests)?;
    defer f_called.deinit();
    let f_handed = filter_leads_alone(allocator, exposed.items, runs_tests)?;
    defer f_handed.deinit();
    const unknown_loads = find_unknown_loads(allocator, loaded, f_called.items, f_handed.items, platform)?;
    return WhereMoreIsHandedOn{ uses: move uses, unknown_loads: unknown_loads };
}

pub fn run(allocator: std.mem.Allocator, input: *const ResolveInput, part: PartOfFile?): ResolvedBuiltins! {
    let resolver = Resolver.new(allocator, input, part)?;
    resolver.mark_unevaluated_exprs()?;
    module_values.resolve_commonjs_variables(*resolver)?;
    mentions.collect_exported_symbols(*resolver)?;
    imports_mod.collect_import_aliases(*resolver)?;
    aliases_mod.collect_declared_aliases(*resolver)?;
    resolver.resolve_exprs()?;
    evaluated_text.collect_evaluated_texts(*resolver)?;
    written_members.collect_replaced_members(*resolver)?;
    mentions.classify_mentions(*resolver)?;
    written_members.collect_names_added(*resolver)?;
    module_values.classify_stores_to_exports(*resolver)?;
    module_objects.collect_module_object_mentions(*resolver)?;
    mentions.visit_implicit_references(*resolver)?;
    imports_mod.visit_import_sites(*resolver)?;
    if (input.language_members == .AskedOfText || unnamed_uses.spells_name_that_every_file_is_asked_for(&resolver)) {
        unnamed_uses.collect_what_is_reached_without_a_name(*resolver)?;
    }
    return resolver.finish();
}

fn binary_search_id(sorted: []const BuiltinId, target: BuiltinId): bool {
    const needle = target.to_wire();
    let lo: usize = 0; let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = sorted[mid].to_wire();
        if (val == needle) return true;
        if (val < needle) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn filter_not_in_sorted(list: *std.array_list.Managed(BuiltinId), excluded_sorted: []const BuiltinId) {
    let items = list.items; let write: usize = 0; let read: usize = 0;
    while (read < items.len) : (read += 1) {
        if (!binary_search_id(excluded_sorted, items[read])) { items[write] = items[read]; write += 1; }
    }
    list.items.len = write;
}

fn sorted_unique_ids(allocator: std.mem.Allocator, src: []const BuiltinId): std.array_list.Managed(BuiltinId)! {
    let out = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer out.deinit();
    out.appendSlice(src)?;
    let items = out.items;
    if (items.len <= 1) return out;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1].to_wire() > key.to_wire()) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
    let write: usize = 1; let read: usize = 1;
    while (read < items.len) : (read += 1) {
        if (items[read] != items[write - 1]) { items[write] = items[read]; write += 1; }
    }
    out.items.len = write;
    return out;
}

fn sorted_unique_names(allocator: std.mem.Allocator, src: []const BuiltinName): std.array_list.Managed(BuiltinName)! {
    let out = std.array_list.Managed(BuiltinName).init(allocator);
    errdefer out.deinit();
    out.appendSlice(src)?;
    let items = out.items;
    if (items.len <= 1) return out;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1].raw > key.raw) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
    let write: usize = 1; let read: usize = 1;
    while (read < items.len) : (read += 1) {
        if (!items[read].eql(items[write - 1])) { items[write] = items[read]; write += 1; }
    }
    out.items.len = write;
    return out;
}

fn sort_u64(list: *std.array_list.Managed(u64)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1] > key) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn sort_u32_pairs(list: *std.array_list.Managed(U32Pair)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && key.less_than(items[j - 1])) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn sort_expr_ids(list: *std.array_list.Managed(ExprId)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1].raw > key.raw) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn sort_spy_calls(list: *std.array_list.Managed(SpyCall)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i]; let j = i;
        while (j > 0 && items[j - 1].call.raw > key.call.raw) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn partition_u64(slice: []const u64, needle: u64): usize {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (slice[mid] < needle) { lo = mid + 1; } else { hi = mid; } }
    return lo;
}

fn partition_u32_pairs(slice: []const U32Pair, needle: u32): usize {
    let lo: usize = 0; let hi: usize = slice.len;
    while (lo < hi) { const mid = lo + (hi - lo) / 2; if (slice[mid].first < needle) { lo = mid + 1; } else { hi = mid; } }
    return lo;
}
