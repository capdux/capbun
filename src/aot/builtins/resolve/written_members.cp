// Source: bun-v1.5.0 src/aot/builtins/resolve/written_members.rs | Eco: decouple

import aliases_mod from "./aliases.cp";
import imports_mod from "./imports.cp";
import mention_use from "./mention_use.cp";
import mentions from "./mentions.cp";
import module_cache from "./module_cache.cp";
import module_objects from "./module_objects.cp";
import paths_mod from "./paths.cp";
import resolver_mod from "./resolver.cp";
import unnamed_uses from "./unnamed_uses.cp";
import resolve_mod from "../resolve.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const MentionUse = mention_use.MentionUse;
pub const AliasSource = resolver_mod.AliasSource;
pub const ExprState = resolver_mod.ExprState;
pub const HolderKind = resolver_mod.HolderKind;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinAtomPair = resolver_mod.BuiltinAtomPair;
pub const BuiltinExprPair = resolver_mod.BuiltinExprPair;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const SpyCall = resolve_mod.SpyCall;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinKind = table.BuiltinKind;
pub const BuiltinName = table.BuiltinName;
pub const MemberLookup = table.MemberLookup;
pub const Mutability = table.Mutability;
pub const Platforms = table.Platforms;
pub const RuntimeModule = table.RuntimeModule;
pub const Scope = table.Scope;
pub const Atom = names_mod.Atom;
pub const AssignmentTarget = resolve_mod.AssignmentTarget;
pub const Binding = resolve_mod.Binding;
pub const BindingInitializer = resolve_mod.BindingInitializer;
pub const BindingStability = resolve_mod.BindingStability;
pub const Decl = resolve_mod.Decl;
pub const Parent = resolve_mod.Parent;
pub const PatParent = resolve_mod.PatParent;
pub const StoreKind = resolve_mod.StoreKind;
pub const SymbolId = resolve_mod.SymbolId;
pub const Constant = resolve_mod.Constant;
pub const FoldedValue = resolve_mod.FoldedValue;
pub const BinOp = resolve_mod.BinOp;
pub const CallId = resolve_mod.CallId;
pub const ClassId = resolve_mod.ClassId;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const Flags = resolve_mod.Flags;
pub const FnBody = resolve_mod.FnBody;
pub const FnId = resolve_mod.FnId;
pub const MemberKey = resolve_mod.MemberKey;
pub const MemberKind = resolve_mod.MemberKind;
pub const NodeData = resolve_mod.NodeData;
pub const PatId = resolve_mod.PatId;
pub const PatKind = resolve_mod.PatKind;
pub const PropKey = resolve_mod.PropKey;
pub const PropKind = resolve_mod.PropKind;
pub const StmtKind = resolve_mod.StmtKind;
pub const ImportSiteKind = resolve_mod.ImportSiteKind;

enum Writer: u8 {
    Spy,
    MemberOfOperand,
    MemberOfReceiverOperand,
    MemberOfReceiver,
    KeysOfOperands,
    Global,
    Matchers,
    Timers,
    SystemTime,
    LoadedModules,
    MockedModules,
    TestRunner,
}

enum WriteRuns: u8 {
    Always,
    WhereNothingIsThere,
}

union(enum) WrittenKey {
    Text: Atom,
    Symbol: BuiltinName,
}

union(enum) PlaceOfKeys {
    Key: ExprId,
    /// An object that is written out, whose own keys are asked for.
    Object: ExprId,
}

union(enum) FunctionOrClass {
    Function: FnId,
    Class: ClassId,
}

struct WalkOverKeys {
    pending: std.array_list.Managed(PlaceOfKeys),
    asked: std.AutoHashMap(ExprId, void),
    objects_seen: std.AutoHashMap(ExprId, void),
    keys: std.array_list.Managed(WrittenKey),

    static fn init(allocator: std.mem.Allocator): WalkOverKeys {
        return WalkOverKeys{
            pending: std.array_list.Managed(PlaceOfKeys).init(allocator),
            asked: std.AutoHashMap(ExprId, void).init(allocator),
            objects_seen: std.AutoHashMap(ExprId, void).init(allocator),
            keys: std.array_list.Managed(WrittenKey).init(allocator),
        };
    }

    ~init() {
        _.pending.deinit();
        _.asked.deinit();
        _.objects_seen.deinit();
        _.keys.deinit();
    }
}

struct NamesOfWriters {
    spy_on: BuiltinName,
    extend: BuiltinName?,
    set_system_time: BuiltinName?,
    isolate_modules: [2](BuiltinName?),
    mock_module: [3](BuiltinName?),
    /// Nobody gets what the functions that these are given return.
    hooks: [7](BuiltinName?),

    static fn build(): NamesOfWriters {
        return NamesOfWriters{
            spy_on: table.entry(.BunTestSpyOn).name,
            extend: table.find_name("extend"),
            set_system_time: table.find_name("setSystemTime"),
            isolate_modules: [
                table.find_name("isolateModules"),
                table.find_name("isolateModulesAsync"),
            ],
            mock_module: [
                table.find_name("module"),
                table.find_name("mock"),
                table.find_name("doMock"),
            ],
            hooks: [
                table.find_name("beforeAll"),
                table.find_name("beforeEach"),
                table.find_name("afterAll"),
                table.find_name("afterEach"),
                table.find_name("onTestFinished"),
                table.find_name("test"),
                table.find_name("it"),
            ],
        };
    }
}

fn contains_opt_name(list: []const (BuiltinName?), target: BuiltinName): bool {
    for (item of list) {
        if (n := item) { if (n.eql(target)) return true; }
    }
    return false;
}

fn contains_id(slice: []const BuiltinId, target: BuiltinId): bool {
    for (item of slice) { if (item == target) return true; }
    return false;
}

fn contains_symbol(slice: []const SymbolId, target: SymbolId): bool {
    for (item of slice) { if (item.eql(target)) return true; }
    return false;
}

pub fn holder_of(id: BuiltinId): BuiltinId {
    return if (table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT)) .GlobalThis else table.canonical_id(id);
}

fn is_of_test_runner(id: BuiltinId): bool {
    if (mod := table.entry(table.root_of(id)).module) {
        return mod == .BunTest || mod == .BunTestVitest;
    }
    return false;
}

fn is_test_hook(id: BuiltinId): bool {
    if (!is_of_test_runner(id)) return false;
    const names = NamesOfWriters.build();
    return contains_opt_name(names.hooks[0..], table.entry(id).name);
}

pub fn writes_on_first_operand(function: BuiltinId): bool {
    const w = find_writer(function) ?? return false;
    return w == .Spy || w == .MemberOfOperand || w == .MemberOfReceiverOperand || w == .KeysOfOperands;
}

fn find_writer(function: BuiltinId): Writer? {
    switch (function) {
        .BunTestSpyOn, .BunTestJestSpyOn, .BunTestViSpyOn, .BunTestVitestSpyOn, .BunTestVitestViSpyOn => return .Spy,
        .ObjectDefineProperty, .ReflectDefineProperty, .ReflectDeleteProperty,
        .ObjectGetOwnPropertyDescriptor, .ReflectGetOwnPropertyDescriptor => return .MemberOfOperand,
        .ReflectSet => return .MemberOfReceiverOperand,
        .ObjectPrototype__defineGetter__, .ObjectPrototype__defineSetter__, .ObjectPrototype__lookupSetter__ => return .MemberOfReceiver,
        .ObjectAssign, .ObjectDefineProperties => return .KeysOfOperands,
        .BunJest => return .TestRunner,
        else => {},
    }
    if (table.fakes_timers(function)) return .Timers;
    if (table.stubs_global(function)) return .Global;
    if (table.resets_modules(function)) return .LoadedModules;

    const ent = table.entry(function);
    const names = NamesOfWriters.build();
    const holder = if (h := ent.holder) table.canonical_id(h) else null;
    if (holder != null && holder.? == .Expect && names.extend != null && ent.name.eql(names.extend.?)) {
        return .Matchers;
    }
    if (!is_of_test_runner(function)) return null;
    if (ent.name.eql(names.spy_on)) return .Spy;
    if (names.set_system_time != null && ent.name.eql(names.set_system_time.?)) return .SystemTime;
    if (contains_opt_name(names.isolate_modules[0..], ent.name)) return .LoadedModules;
    if (contains_opt_name(names.mock_module[0..], ent.name)) {
        if (h := holder) { if (table.mocks_modules(h)) return .MockedModules; }
    }
    return null;
}

fn leaves_operands_as_they_are(function: BuiltinId): bool {
    return function == .ObjectCreate
        || function == .ObjectSetPrototypeOf
        || function == .ReflectSetPrototypeOf
        || function == .ObjectGetPrototypeOf
        || function == .ReflectGetPrototypeOf;
}

fn answers_first_operand(function: BuiltinId): bool {
    return function == .ObjectDefineProperty
        || function == .ObjectDefineProperties
        || function == .ObjectAssign
        || function == .ObjectSetPrototypeOf;
}

fn hands_first_operand_on(function: BuiltinId): bool {
    return function == .ObjectFreeze || function == .ObjectSeal || function == .ObjectPreventExtensions;
}

fn may_be_replaced(member: BuiltinId): bool {
    const ent = table.entry(member);
    return ent.mutability != .ChangesOnItsOwn && ent.scope == .Realm;
}

fn comes_with_holder(holder: BuiltinId, member: BuiltinId): bool {
    const is_cheap = table.entry(member).mutability == .ConstantUnlessWritten;
    return may_be_replaced(member) && (is_cheap || holder != .GlobalThis);
}

fn opens_where_handed_on(object: BuiltinId): bool {
    const kind = table.entry(object).kind;
    const is_function = kind == .Function || kind == .Method;
    for (member of table.members(object)) {
        const is_plain_data = table.entry(member).kind == .DataProperty && table.members(member).len == 0;
        if (comes_with_holder(object, member) && !(is_function && is_plain_data)) return true;
    }
    return false;
}

fn leads_to_function_that_loader_calls(allocator: std.mem.Allocator, object: BuiltinId): bool! {
    const target = table.canonical_id(object);
    let visited = std.AutoHashMap(BuiltinId, void).init(allocator);
    defer visited.deinit();
    let pending = std.array_list.Managed(BuiltinId).init(allocator);
    defer pending.deinit();
    for (place of BuiltinId.ALL) {
        if (module_cache.is_function_that_loader_calls(place)) {
            pending.append(table.canonical_id(place))?;
        }
    }
    while (reached := pending.pop()) {
        if (reached == target) return true;
        if (visited.contains(reached)) continue;
        visited.put(reached, {})?;
        for (place of BuiltinId.ALL) {
            if (table.canonical_id(place) == reached) {
                if (holder := table.entry(place).holder) {
                    pending.append(table.canonical_id(holder))?;
                }
            }
        }
    }
    return false;
}

fn takes_no_names(holder: BuiltinId): bool {
    return table.has_flag(holder, BuiltinFlags.IS_LOCKED_OBJECT)
        || table.has_flag(holder, BuiltinFlags.IS_CLOSED_TO_OTHER_NAMES);
}

pub fn follows_unlisted_names_of(object: BuiltinId): bool {
    return is_of_test_runner(object)
        || contains_id(table.HOLDERS_OF_MATCHERS[0..], object)
        || takes_no_names(object);
}

fn takes_names_that_a_file_spells(holder: BuiltinId): bool {
    return holder != .ObjectPrototype && takes_no_names(holder);
}

fn is_there_and_not_falsy(member: BuiltinId): bool {
    const ent = table.entry(member);
    const is_object = switch (ent.kind) {
        .Namespace, .Constructor, .Function, .Prototype, .Method => true,
        .Accessor, .DataProperty, .Constant, .NativeBinding => table.well_known_symbol(member) != null,
    };
    return is_object && ent.mutability == .AlwaysLocked && ent.platforms.bits() == Platforms.all().bits();
}

pub struct OpenedWhereHandedOn {
    members: std.array_list.Managed(BuiltinId),
    opened: std.array_list.Managed(BuiltinId),
    stores_loader_functions: bool = false,

    ~init() {
        _.members.deinit();
        _.opened.deinit();
    }
}

struct WritesFound {
    allocator: std.mem.Allocator,
    members: std.array_list.Managed(BuiltinId),
    opened: std.array_list.Managed(BuiltinId),
    names: std.array_list.Managed(BuiltinAtomPair),
    spy_calls: std.array_list.Managed(SpyCall),
    hands_spy_on: bool = false,
    hands_mock_on: bool = false,
    resets_modules: bool = false,
    stores_loader_functions: bool = false,
    replaces_promise: bool = false,
    followed: std.array_list.Managed(ExprId),
    runner_objects_out_of_sight: std.array_list.Managed(BuiltinId),

    static fn init(allocator: std.mem.Allocator): WritesFound {
        return WritesFound{
            allocator: allocator,
            members: std.array_list.Managed(BuiltinId).init(allocator),
            opened: std.array_list.Managed(BuiltinId).init(allocator),
            names: std.array_list.Managed(BuiltinAtomPair).init(allocator),
            spy_calls: std.array_list.Managed(SpyCall).init(allocator),
            followed: std.array_list.Managed(ExprId).init(allocator),
            runner_objects_out_of_sight: std.array_list.Managed(BuiltinId).init(allocator),
        };
    }

    ~init() {
        _.members.deinit();
        _.opened.deinit();
        _.names.deinit();
        _.spy_calls.deinit();
        _.followed.deinit();
        _.runner_objects_out_of_sight.deinit();
    }

    fn replace(*_, member: BuiltinId)! {
        _.members.append(member)?;
        const object = table.canonical_id(member);
        if (object != member) _.members.append(object)?;
    }

    fn open(*_, holder: BuiltinId)! {
        for (member of table.members(holder)) {
            if (module_cache.is_function_that_loader_calls(member)) {
                _.stores_loader_functions = true;
            }
        }
        for (member of table.members(holder)) {
            if (comes_with_holder(holder, member)) {
                _.opened.append(holder)?;
                break;
            }
        }
    }

    fn replace_timers(*_)! {
        const timer_names: [8]string = [
            "setTimeout", "clearTimeout", "setInterval", "clearInterval",
            "setImmediate", "clearImmediate", "queueMicrotask", "performance",
        ];
        for (name of timer_names) {
            if (bname := table.find_name(name)) {
                if (member := table.own_member(.GlobalThis, bname)) {
                    if (may_be_replaced(member)) _.replace(member)?;
                }
            }
        }
        if (bname := table.find_name("nextTick")) {
            if (member := table.own_member(.Process, bname)) {
                if (may_be_replaced(member)) _.replace(member)?;
            }
        }
    }

    fn note_writer_out_of_sight(*_, writer: Writer)! {
        switch (writer) {
            .Spy => { _.hands_spy_on = true; },
            .LoadedModules => { _.resets_modules = true; },
            .MockedModules => { _.hands_mock_on = true; },
            .Timers => _.replace_timers()?,
            .SystemTime => {
                _.replace(.Date)?;
                _.replace(.DateNow)?;
            },
            .Global => _.open(.GlobalThis)?,
            .Matchers => {
                for (holder of table.HOLDERS_OF_MATCHERS) { _.open(holder)?; }
            },
            .TestRunner => _.note_runner_out_of_sight(table.namespace_of(.BunTest))?,
            .MemberOfOperand, .MemberOfReceiverOperand, .MemberOfReceiver, .KeysOfOperands => {},
        }
    }

    fn note_runner_out_of_sight(*_, object: BuiltinId)! {
        let pending = std.array_list.Managed(BuiltinId).init(_.allocator);
        defer pending.deinit();
        pending.append(object)?;
        while (raw_reached := pending.pop()) {
            const reached = table.canonical_id(raw_reached);
            const holds_matchers = contains_id(table.HOLDERS_OF_MATCHERS[0..], reached);
            if (!(holds_matchers || is_of_test_runner(reached))
                || contains_id(_.runner_objects_out_of_sight.items, reached))
            {
                continue;
            }
            _.runner_objects_out_of_sight.append(reached)?;
            _.hands_mock_on = _.hands_mock_on || table.mocks_modules(reached);
            if (holds_matchers) {
                _.note_writer_out_of_sight(.Matchers)?;
                continue;
            }
            if (writer := find_writer(reached)) _.note_writer_out_of_sight(writer)?;
            pending.appendSlice(table.members(reached))?;
        }
    }

    fn note_object_out_of_sight(*_, object: BuiltinId)! {
        if (is_of_test_runner(object) || contains_id(table.HOLDERS_OF_MATCHERS[0..], object)) {
            _.note_runner_out_of_sight(object)?;
        } else if (writer := find_writer(object)) {
            _.note_writer_out_of_sight(writer)?;
        }
        if (leads_to_function_that_loader_calls(_.allocator, object)?) {
            _.stores_loader_functions = true;
        }
        if (opens_where_handed_on(object)) _.opened.append(object)?;
    }
}

pub fn find_what_opens_where_handed_on(
    allocator: std.mem.Allocator,
    objects: []const BuiltinId,
): OpenedWhereHandedOn! {
    let found = WritesFound.init(allocator);
    for (object of objects) {
        found.note_object_out_of_sight(holder_of(object))?;
    }
    let out_members = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer out_members.deinit();
    out_members.appendSlice(found.members.items)?;
    let out_opened = std.array_list.Managed(BuiltinId).init(allocator);
    errdefer out_opened.deinit();
    out_opened.appendSlice(found.opened.items)?;
    return OpenedWhereHandedOn{
        members: move out_members,
        opened: move out_opened,
        stores_loader_functions: found.stores_loader_functions,
    };
}

/// Whether code of the program gets the object as `this` when it calls the member that the call replaces.
pub fn exposes_first_operand(r: *Resolver, call: CallId, operand: ExprId, function: BuiltinId): bool! {
    const hir = r.input.hir;
    const args = hir.ids(hir.call(call).args);
    const writer = find_writer(function) ?? return false;
    switch (writer) {
        .Spy => {
            const outer = outermost_assertion_of(r, operand);
            let stays = false;
            switch (r.input.bound.parent_of_expr(outer)) {
                .Expr spy => {
                    let followed = std.array_list.Managed(SymbolId).init(r.allocator);
                    defer followed.deinit();
                    stays = spy_stays_in_sight(r, spy, *followed)?;
                },
                else => {},
            }
            if (!stays) return true;
            if (r.exposes_spy_receivers == null) {
                r.exposes_spy_receivers = spies_expose_receivers(r)?;
            }
            return r.exposes_spy_receivers.?;
        },
        .MemberOfOperand => {
            if (args.len <= 2) return false;
            const descriptor = args[2];
            return describes_function_reading_this(r, descriptor)? || has_spread(r, descriptor);
        },
        .MemberOfReceiverOperand => {
            if (args.len <= 2) return false;
            return mentions.is_function_reading_this(r, args[2]);
        },
        .KeysOfOperands => {
            let i: usize = 1;
            while (i < args.len) : (i += 1) {
                const op = args[i];
                if (has_spread(r, op)) return true;
                if (any_written_property_reads_this(r, op, function == .ObjectDefineProperties)?) return true;
            }
            return false;
        },
        else => return false,
    }
}

pub fn note_imported_replacements(r: *Resolver, object: ExprId, id: BuiltinId)! {
    if (!r.input.runs_tests) return;
    const hir = r.input.hir;
    const operand = outermost_assertion_of(r, object);
    let user: ExprId = undefined;
    switch (r.input.bound.parent_of_expr(operand)) {
        .Expr u => { user = u; },
        else => { return; },
    }
    let call: CallId = undefined;
    switch (hir.expr(user).kind) {
        .Call c => { call = c; },
        else => { return; },
    }
    const args = hir.ids(hir.call(call).args);
    if (args.len == 0 || !args[0].eql(operand)) return;
    const callee = hir.skip_type_assertions(hir.call(call).callee);
    const raw_fn = mentions.mentioned_id(r.state(callee)) ?? return;
    const function = table.canonical_id(raw_fn);
    const writer = find_writer(function) ?? return;

    let found = std.array_list.Managed(ExprId).init(r.allocator);
    defer found.deinit();
    switch (writer) {
        .Spy => {
            if (!r.imported_spy_implementations_ready) {
                let built = find_imported_spy_implementations(r)?;
                r.imported_spy_implementations.deinit();
                r.imported_spy_implementations = move built;
                r.imported_spy_implementations_ready = true;
            }
            found.appendSlice(r.imported_spy_implementations.items)?;
        },
        .MemberOfOperand => {
            if (args.len > 2) collect_imported_from_descriptor(r, args[2], *found)?;
        },
        .MemberOfReceiverOperand => {
            if (args.len > 2) collect_imported_functions(r, args[2], *found)?;
        },
        .KeysOfOperands => {
            let i: usize = 1;
            while (i < args.len) : (i += 1) {
                let props = written_properties(r, args[i])?;
                defer props.deinit();
                for (prop of props.items) {
                    if (function == .ObjectDefineProperties) {
                        collect_imported_from_descriptor(r, prop.value, *found)?;
                    } else {
                        collect_imported_functions(r, prop.value, *found)?;
                    }
                }
            }
        },
        else => { return; },
    }
    for (val of found.items) {
        r.output.imported_replacements.append(BuiltinExprPair{ id: id, expr: val })?;
    }
}

struct WrittenProp {
    key: PropKey,
    value: ExprId,
}

fn written_properties(r: *const Resolver, object: ExprId): std.array_list.Managed(WrittenProp)! {
    let out = std.array_list.Managed(WrittenProp).init(r.allocator);
    errdefer out.deinit();
    const hir = r.input.hir;
    switch (hir.expr(hir.skip_type_assertions(object)).kind) {
        .Object properties => {
            for (prop_id of properties) {
                const prop = hir.prop(prop_id);
                if (prop.kind != .Spread) {
                    out.append(WrittenProp{ key: prop.key, value: prop.value })?;
                }
            }
        },
        else => {},
    }
    return out;
}

fn collect_imported_from_descriptor(
    r: *const Resolver,
    descriptor: ExprId,
    found: *std.array_list.Managed(ExprId),
)! {
    let props = written_properties(r, descriptor)?;
    defer props.deinit();
    for (prop of props.items) {
        switch (prop.key) {
            .Name name => {
                if (name.eql(resolve_mod.KNOWN_VALUE)
                    || name.eql(resolve_mod.KNOWN_GET)
                    || name.eql(resolve_mod.KNOWN_SET))
                {
                    collect_imported_functions(r, prop.value, found)?;
                }
            },
            else => {},
        }
    }
}

fn find_imported_spy_implementations(r: *const Resolver): std.array_list.Managed(ExprId)! {
    const hir = r.input.hir;
    let found = std.array_list.Managed(ExprId).init(r.allocator);
    errdefer found.deinit();
    const range = r.evaluated_exprs();
    let raw = range.start;
    while (raw < range.end) : (raw += 1) {
        const member = ExprId{ raw: raw };
        const mk = hir.member_key(member) ?? continue;
        const is_mock_impl = switch (mk.key) {
            .Name name => name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION)
                || name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION_ONCE)
                || name.eql(resolve_mod.KNOWN_WITH_IMPLEMENTATION),
            else => false,
        };
        if (!is_mock_impl) continue;
        const callee = outermost_assertion_of(r, member);
        let user: ExprId = undefined;
        switch (r.input.bound.parent_of_expr(callee)) {
            .Expr u => { user = u; },
            else => { continue; },
        }
        let call: CallId = undefined;
        switch (hir.expr(user).kind) {
            .Call c => { call = c; },
            else => { continue; },
        }
        if (hir.call(call).callee.eql(callee)) {
            const args = hir.ids(hir.call(call).args);
            if (args.len > 0 && !is_mock_of_another_object(r, mk.object)) {
                collect_imported_functions(r, args[0], *found)?;
            }
        }
    }
    return found;
}

fn is_imported_ident(bound: *const resolve_mod.Bound, name: ExprId): bool {
    const sym = switch (bound.binding(name)) {
        .Symbol s => s,
        else => return false,
    };
    const decls = bound.symbol(sym).decls;
    if (decls.len != 1) return false;
    return switch (decls[0]) {
        .ImportSpec, .ImportDefault, .ImportNamespace => true,
        else => false,
    };
}

/// Adds the imported names that the value is, or that a call which makes the value is given.
fn collect_imported_functions(r: *const Resolver, raw_value: ExprId, found: *std.array_list.Managed(ExprId))! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let value = hir.skip_type_assertions(raw_value);
    let step: u32 = 0;
    while (step <= unnamed_uses.MOST_VARIABLES_FOLLOWED) : (step += 1) {
        if (mk := hir.member_key(value)) {
            switch (mk.key) {
                .Name => {
                    const obj = hir.skip_type_assertions(mk.object);
                    if (hir.expr(obj).kind == .Ident && is_imported_ident(bound, obj)) {
                        found.append(value)?;
                    }
                    return;
                },
                else => {},
            }
        }
        switch (hir.expr(value).kind) {
            .Ident => {
                if (is_imported_ident(bound, value)) {
                    found.append(value)?;
                    return;
                }
            },
            .Call call => {
                for (raw_op of hir.ids(hir.call(call).args)) {
                    const op = hir.skip_type_assertions(raw_op);
                    if (hir.expr(op).kind == .Ident && is_imported_ident(bound, op)) {
                        found.append(op)?;
                    }
                }
                return;
            },
            else => { return; },
        }
        let name: SymbolId = undefined;
        switch (bound.binding(value)) {
            .Symbol sym => { name = sym; },
            else => { return; },
        }
        const decls = bound.symbol(name).decls;
        if (decls.len != 1) return;
        let pattern: PatId = undefined;
        switch (decls[0]) {
            .Var p => { pattern = p; },
            else => { return; },
        }
        switch (bound.pat_parent[pattern.idx()]) {
            .Var declaration => {
                if (init_expr := hir.var_decl(declaration).init.some()) {
                    value = hir.skip_type_assertions(init_expr);
                } else return;
            },
            else => { return; },
        }
    }
}

fn any_written_property_reads_this(r: *Resolver, object: ExprId, is_define_properties: bool): bool! {
    const hir = r.input.hir;
    const properties = switch (hir.expr(hir.skip_type_assertions(object)).kind) {
        .Object p => p,
        else => return false,
    };
    for (prop_id of properties) {
        const prop = hir.prop(prop_id);
        if (prop.kind == .Spread) continue;
        if (is_define_properties) {
            if (describes_function_reading_this(r, prop.value)? || has_spread(r, prop.value)) return true;
        } else {
            if (mentions.is_function_reading_this(r, prop.value)?) return true;
        }
    }
    return false;
}

fn has_spread(r: *const Resolver, object: ExprId): bool {
    const hir = r.input.hir;
    const properties = switch (hir.expr(hir.skip_type_assertions(object)).kind) {
        .Object p => p,
        else => return false,
    };
    for (prop_id of properties) {
        if (hir.prop(prop_id).kind == .Spread) return true;
    }
    return false;
}

fn describes_function_reading_this(r: *Resolver, descriptor: ExprId): bool! {
    const hir = r.input.hir;
    const properties = switch (hir.expr(hir.skip_type_assertions(descriptor)).kind) {
        .Object p => p,
        else => return false,
    };
    for (prop_id of properties) {
        const prop = hir.prop(prop_id);
        if (prop.kind == .Spread) continue;
        switch (prop.key) {
            .Name name => {
                if ((name.eql(resolve_mod.KNOWN_VALUE)
                    || name.eql(resolve_mod.KNOWN_GET)
                    || name.eql(resolve_mod.KNOWN_SET))
                    && mentions.is_function_reading_this(r, prop.value)?)
                {
                    return true;
                }
            },
            else => {},
        }
    }
    return false;
}

/// Whether every use of the spy that `spy` gives is one that hands nobody the receivers of its calls.
fn spy_stays_in_sight(r: *Resolver, spy: ExprId, followed: *std.array_list.Managed(SymbolId)): bool! {
    const hir = r.input.hir;
    const value = outermost_assertion_of(r, spy);
    return switch (r.input.bound.parent_of_expr(value)) {
        .Stmt statement => switch (hir.stmt(statement).kind) {
            .Expr, .If, .While, .DoWhile, .For => true,
            else => false,
        },
        .VarInit declaration => pattern_keeps_spy(r, hir.var_decl(declaration).pat, followed),
        .FnBody function => is_handed_to_hook(r, function),
        .Expr user => switch (hir.expr(user).kind) {
            .Unary => true,
            .Binary b => b.op != .And && b.op != .Or && b.op != .Nullish && b.op != .Comma && b.op != .In && b.op != .Instanceof,
            .Await => spy_stays_in_sight(r, user, followed),
            .Assign a => {
                if (a.target.eql(value)) return true;
                if (a.op != null) return false;
                const is_expr_stmt = switch (r.input.bound.parent_of_expr(outermost_assertion_of(r, user))) {
                    .Stmt st => hir.stmt(st).kind == .Expr,
                    else => false,
                };
                return is_expr_stmt && target_keeps_spy(r, a.target, followed)?;
            },
            .Call call => {
                if (hir.call(call).callee.eql(value)) return true;
                const callee = hir.skip_type_assertions(hir.call(call).callee);
                const raw_fn = mentions.mentioned_id(r.state(callee)) ?? return false;
                const function = table.canonical_id(raw_fn);
                if (function == .Expect) return true;
                if (is_of_test_runner(function)) return spy_stays_in_sight(r, user, followed);
                return false;
            },
            else => {
                if (mk := hir.member_key(user)) {
                    switch (mk.key) {
                        .Name name => {
                            if (hir.skip_type_assertions(mk.object).eql(hir.skip_type_assertions(value))) {
                                return member_keeps_spy(r, user, name, followed);
                            }
                        },
                        else => {},
                    }
                }
                return false;
            },
        },
        else => false,
    };
}

fn member_keeps_spy(r: *Resolver, member: ExprId, name: Atom, followed: *std.array_list.Managed(SymbolId)): bool! {
    const hir = r.input.hir;
    const whole = outermost_assertion_of(r, member);
    let call_user: ExprId? = null;
    let call_id: CallId? = null;
    switch (r.input.bound.parent_of_expr(whole)) {
        .Expr user => switch (hir.expr(user).kind) {
            .Call c => {
                if (hir.call(c).callee.eql(whole)) {
                    call_user = user;
                    call_id = c;
                }
            },
            else => {},
        },
        else => {},
    }
    if (name.eql(resolve_mod.KNOWN_MOCK)) {
        if (is_handed_on_whole(r, member)) return false;
        switch (r.input.bound.parent_of_expr(whole)) {
            .Expr user => {
                if (mk := hir.member_key(user)) {
                    switch (mk.key) {
                        .Name k => {
                            if (k.eql(resolve_mod.KNOWN_CONTEXTS) || k.eql(resolve_mod.KNOWN_INSTANCES)) {
                                return false;
                            }
                        },
                        else => {},
                    }
                }
            },
            else => {},
        }
        return true;
    }
    if (name.eql(resolve_mod.KNOWN_MOCK_RETURN_THIS)) return false;
    if (name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION)
        || name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION_ONCE)
        || name.eql(resolve_mod.KNOWN_WITH_IMPLEMENTATION))
    {
        const made = call_user ?? return false;
        const c = call_id ?? return false;
        const args = hir.ids(hir.call(c).args);
        if (args.len > 0 && !is_function_in_sight(r, args[0])?) return false;
        return spy_stays_in_sight(r, made, followed);
    }
    if (made := call_user) return spy_stays_in_sight(r, made, followed);
    return true;
}

fn pattern_keeps_spy(r: *Resolver, pattern: PatId, followed: *std.array_list.Managed(SymbolId)): bool! {
    const hir = r.input.hir;
    return switch (hir.pat(pattern).kind) {
        .Ident => {
            const variable = r.input.bound.declared_symbol(Decl{ Var: pattern });
            return !variable.is_none() && variable_keeps_spy(r, variable, followed)?;
        },
        .Object properties => {
            for (prop_id of properties) {
                const prop = hir.pat_prop(prop_id);
                if (prop.is_rest) return false;
                switch (prop.key) {
                    .Name name => {
                        if (name.eql(resolve_mod.KNOWN_MOCK)) {
                            const state_props = switch (hir.pat(prop.value).kind) {
                                .Object sp => sp,
                                else => return false,
                            };
                            for (sp_id of state_props) {
                                const read = hir.pat_prop(sp_id);
                                if (read.is_rest) return false;
                                switch (read.key) {
                                    .Name rname => {
                                        if (rname.eql(resolve_mod.KNOWN_CONTEXTS) || rname.eql(resolve_mod.KNOWN_INSTANCES)) {
                                            return false;
                                        }
                                    },
                                    else => return false,
                                }
                            }
                        } else if (name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION)
                            || name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION_ONCE)
                            || name.eql(resolve_mod.KNOWN_WITH_IMPLEMENTATION)
                            || name.eql(resolve_mod.KNOWN_MOCK_RETURN_THIS))
                        {
                            return false;
                        }
                    },
                    else => return false,
                }
            }
            return true;
        },
        .Array, .Missing => false,
    };
}

fn target_keeps_spy(r: *Resolver, raw_target: ExprId, followed: *std.array_list.Managed(SymbolId)): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const target = hir.skip_type_assertions(raw_target);
    if (hir.expr(target).kind != .Ident) return false;
    return switch (bound.binding(target)) {
        .Symbol variable => variable_keeps_spy(r, variable, followed),
        else => false,
    };
}

fn variable_keeps_spy(r: *Resolver, variable: SymbolId, followed: *std.array_list.Managed(SymbolId)): bool! {
    if (contains_symbol(followed.items, variable)) return true;
    followed.append(variable)?;
    const bound = r.input.bound;
    const decls = bound.symbol(variable).decls;
    const single_var_decl = decls.len == 1 && switch (decls[0]) { .Var => true, else => false };
    if (!single_var_decl
        || r.is_exported(variable)
        || r.is_named_outside(variable)?
        || bound.is_visible_to_eval(variable))
    {
        return false;
    }
    if (!r.uses_of_variables_ready) {
        const range = r.evaluated_exprs();
        let raw = range.start;
        while (raw < range.end) : (raw += 1) {
            const expr = ExprId{ raw: raw };
            if (r.input.hir.expr(expr).kind == .Ident && bound.parent_of_expr(expr) != .None) {
                switch (bound.binding(expr)) {
                    .Symbol name => {
                        if (existing := r.uses_of_variables.getPtr(name)) {
                            existing.append(expr)?;
                        } else {
                            let list = std.array_list.Managed(ExprId).init(r.allocator);
                            errdefer list.deinit();
                            list.append(expr)?;
                            r.uses_of_variables.put(name, move list)?;
                        }
                    },
                    else => {},
                }
            }
        }
        r.uses_of_variables_ready = true;
    }
    if (uses := r.uses_of_variables.getPtr(variable)) {
        for (used of uses.items) {
            if (!spy_stays_in_sight(r, used, followed)?) return false;
        }
    }
    return true;
}

/// `beforeEach(() => spyOn(process, "exit"))`
fn is_handed_to_hook(r: *Resolver, function: FnId): bool! {
    const hir = r.input.hir;
    if (!r.values_of_functions_ready) {
        const range = r.evaluated_exprs();
        let raw = range.start;
        while (raw < range.end) : (raw += 1) {
            const expr = ExprId{ raw: raw };
            switch (hir.expr(expr).kind) {
                .Fn f => r.values_of_functions.put(f, expr)?,
                else => {},
            }
        }
        r.values_of_functions_ready = true;
    }
    const raw_val = r.values_of_functions.get(function) ?? return false;
    const value = outermost_assertion_of(r, raw_val);
    const user = switch (r.input.bound.parent_of_expr(value)) {
        .Expr u => u,
        else => return false,
    };
    return switch (hir.expr(user).kind) {
        .Call call => {
            if (hir.call(call).callee.eql(value)) return false;
            const callee = hir.skip_type_assertions(hir.call(call).callee);
            if (id := mentions.mentioned_id(r.state(callee))) {
                return is_test_hook(table.canonical_id(id));
            }
            return false;
        },
        else => false,
    };
}

/// Whether the value is a function written in this file that doesn't read `this`, or an imported one.
fn is_function_in_sight(r: *Resolver, raw_value: ExprId): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    if (mentions.is_function_reading_this(r, raw_value)?) return false;
    let value = hir.skip_type_assertions(raw_value);
    let step: u32 = 0;
    while (step <= unnamed_uses.MOST_VARIABLES_FOLLOWED) : (step += 1) {
        switch (hir.expr(value).kind) {
            .Fn, .Null => return true,
            .Ident => { if (is_imported_ident(bound, value)) return true; },
            .Call call => {
                const callee = hir.skip_type_assertions(hir.call(call).callee);
                const fn_id = mentions.mentioned_id(r.state(callee)) ?? return false;
                if (!is_of_test_runner(fn_id)) return false;
                for (op of hir.ids(hir.call(call).args)) {
                    if (!is_function_in_sight(r, op)?) return false;
                }
                return true;
            },
            else => {
                if (mk := hir.member_key(value)) {
                    switch (mk.key) {
                        .Name => {
                            const obj = hir.skip_type_assertions(mk.object);
                            return hir.expr(obj).kind == .Ident && is_imported_ident(bound, obj);
                        },
                        else => return false,
                    }
                }
                return false;
            },
        }
        const name = switch (bound.binding(value)) {
            .Symbol sym => sym,
            else => return r.value_of(value) != null || paths_mod.is_nullish_constant(r, value),
        };
        const decls = bound.symbol(name).decls;
        if (decls.len != 1) return false;
        switch (decls[0]) {
            .Fn => return bound.binding_stability(name) == .Stable,
            .Var pattern => switch (bound.pat_parent[pattern.idx()]) {
                .Var declaration => {
                    if (bound.binding_stability(name) == .Stable) {
                        if (init_expr := hir.var_decl(declaration).init.some()) {
                            value = hir.skip_type_assertions(init_expr);
                        } else return false;
                    } else return false;
                },
                else => return false,
            },
            else => return false,
        }
    }
    return false;
}

/// A spy calls its implementation with the receiver, and lists the receivers as mock.contexts and mock.instances.
fn spies_expose_receivers(r: *Resolver): bool! {
    const hir = r.input.hir;
    const range = r.evaluated_exprs();
    let raw = range.start;
    while (raw < range.end) : (raw += 1) {
        const member = ExprId{ raw: raw };
        const mk = hir.member_key(member) ?? continue;
        let name: Atom = undefined;
        switch (mk.key) {
            .Name n => { name = n; },
            else => { continue; },
        }
        if (name.eql(resolve_mod.KNOWN_CONTEXTS) || name.eql(resolve_mod.KNOWN_INSTANCES)) {
            const obj = hir.skip_type_assertions(mk.object);
            if (omk := hir.member_key(obj)) {
                switch (omk.key) {
                    .Name oname => { if (oname.eql(resolve_mod.KNOWN_MOCK)) return true; },
                    else => {},
                }
            }
        } else if (name.eql(resolve_mod.KNOWN_MOCK)) {
            if (is_handed_on_whole(r, member) && !is_mock_of_another_object(r, mk.object)) return true;
        } else if (name.eql(resolve_mod.KNOWN_MOCK_RETURN_THIS)) {
            if (!is_mock_of_another_object(r, mk.object)) return true;
        } else if (name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION)
            || name.eql(resolve_mod.KNOWN_MOCK_IMPLEMENTATION_ONCE)
            || name.eql(resolve_mod.KNOWN_WITH_IMPLEMENTATION))
        {
            if (is_given_function_reading_this(r, member)? && !is_mock_of_another_object(r, mk.object)) {
                return true;
            }
        }
    }
    return false;
}

/// Whether more is done with the value of `member` than to call it, to compare it or to read a name off it.
fn is_handed_on_whole(r: *const Resolver, member: ExprId): bool {
    const hir = r.input.hir;
    const value = outermost_assertion_of(r, member);
    return switch (r.input.bound.parent_of_expr(value)) {
        .Expr user => switch (hir.expr(user).kind) {
            .Call call => !hir.call(call).callee.eql(value),
            .New call => !hir.call(call).callee.eql(value),
            .Assign a => !a.target.eql(value),
            .Binary b => b.op == .And || b.op == .Or || b.op == .Nullish || b.op == .Comma || b.op == .In,
            .Unary => false,
            else => {
                if (mk := hir.member_key(user)) {
                    return switch (mk.key) { .Name => false, else => true };
                }
                return true;
            },
        },
        .Stmt statement => switch (hir.stmt(statement).kind) {
            .Return, .Throw, .ExportDefault, .ExportAssign, .With => true,
            else => false,
        },
        else => true,
    };
}

fn is_given_function_reading_this(r: *Resolver, method: ExprId): bool! {
    const hir = r.input.hir;
    const callee = outermost_assertion_of(r, method);
    const user = switch (r.input.bound.parent_of_expr(callee)) {
        .Expr u => u,
        else => return false,
    };
    return switch (hir.expr(user).kind) {
        .Call call => {
            if (!hir.call(call).callee.eql(callee)) return false;
            const args = hir.ids(hir.call(call).args);
            return args.len > 0 && mentions.is_function_reading_this(r, args[0])?;
        },
        else => false,
    };
}

/// Whether the chain of calls begins at a mock of no object, or at a spy on an object that is no built-in.
fn is_mock_of_another_object(r: *const Resolver, raw_mock: ExprId): bool {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let mock = hir.skip_type_assertions(raw_mock);
    let marked: SymbolId? = null;
    let followed: usize = 0;
    let next_mark: usize = 8;
    while (true) {
        switch (hir.expr(mock).kind) {
            .Call call => {
                const callee = hir.skip_type_assertions(hir.call(call).callee);
                if (function := mentions.mentioned_id(r.state(callee))) {
                    const args = hir.ids(hir.call(call).args);
                    const is_spy = find_writer(table.canonical_id(function)) == .Spy;
                    if (is_spy && args.len > 0) {
                        return r.value_of(args[0]) == null && r.held_value_of(args[0]) == null;
                    }
                    return is_of_test_runner(function);
                }
                const mk = hir.member_key(callee) ?? return false;
                mock = hir.skip_type_assertions(mk.object);
            },
            .Ident => {
                const name = switch (bound.binding(mock)) {
                    .Symbol sym => sym,
                    else => return false,
                };
                const decls = bound.symbol(name).decls;
                if (decls.len != 1) return false;
                const pattern = switch (decls[0]) {
                    .Var p => p,
                    else => return false,
                };
                switch (bound.pat_parent[pattern.idx()]) {
                    .Var declaration => {
                        if (bound.binding_stability(name) != .Stable) return false;
                        const init_expr = hir.var_decl(declaration).init.some() ?? return false;
                        const initializer = hir.skip_type_assertions(init_expr);
                        const hit_mark = if (m := marked) m.eql(name) else false;
                        if (hit_mark || hir.expr(initializer).kind == .Ident) return false;
                        followed += 1;
                        if (followed == next_mark) {
                            marked = name;
                            next_mark *= 2;
                        }
                        mock = initializer;
                    },
                    else => return false,
                }
            },
            else => return false,
        }
    }
}

fn find_holder_behind(r: *const Resolver, object: ExprId): BuiltinId? {
    const st = r.state(r.input.hir.skip_type_assertions(object));
    return switch (st) {
        .DynamicGlobal path => holder_of(path.id),
        else => if (id := mentions.mentioned_id(st)) holder_of(id) else null,
    };
}

fn is_module_namespace(r: *const Resolver, object: ExprId): bool {
    return switch (r.state(r.input.hir.skip_type_assertions(object))) {
        .Builtin val => val.kind == .ModuleNamespace,
        .Held val => val.kind == .ModuleNamespace,
        else => false,
    };
}

fn find_function_run_by(r: *const Resolver, raw_callee: ExprId): BuiltinId? {
    const hir = r.input.hir;
    const callee = hir.skip_type_assertions(raw_callee);
    if (function := mentions.mentioned_id(r.state(callee))) return table.canonical_id(function);
    const mk = hir.member_key(callee) ?? return null;
    const name = switch (mk.key) {
        .Name n => n,
        else => return null,
    };
    const holder = find_holder_behind(r, mk.object) ?? return null;
    const bname = r.input.names.get(name) ?? return null;
    if (table.member(holder, bname) == .Unknown) {
        switch (table.member(.ObjectPrototype, bname)) {
            .Found inherited => return table.canonical_id(inherited),
            else => {},
        }
    }
    return null;
}

pub fn is_run_by_plain_call(r: *const Resolver, call_expr: ExprId, function: BuiltinId): bool {
    const hir = r.input.hir;
    return switch (hir.expr(call_expr).kind) {
        .Call call => {
            const found = find_function_run_by(r, hir.call(call).callee);
            return found != null && found.? == function;
        },
        else => false,
    };
}

pub fn outermost_assertion_of(r: *const Resolver, value: ExprId): ExprId {
    const hir = r.input.hir;
    const bound = r.input.bound;
    let outermost = value;
    while (true) {
        switch (bound.parent_of_expr(outermost)) {
            .Expr parent => {
                if (op := hir.type_assertion_operand(parent)) {
                    if (op.eql(outermost)) {
                        outermost = parent;
                        continue;
                    }
                }
                return outermost;
            },
            else => return outermost,
        }
    }
}

fn find_plain_call_of(r: *const Resolver, function: ExprId): ExprId? {
    const hir = r.input.hir;
    const callee = outermost_assertion_of(r, function);
    const user = switch (r.input.bound.parent_of_expr(callee)) {
        .Expr u => u,
        else => return null,
    };
    return switch (hir.expr(user).kind) {
        .Call call => if (hir.call(call).callee.eql(callee)) user else null,
        else => null,
    };
}

fn is_callee_of_site_of_runner(r: *const Resolver, callee: ExprId): bool {
    const call = find_plain_call_of(r, callee) ?? return false;
    return r.input.targets.has_site(ImportSiteKind{ MockModule: call })
        || r.input.targets.has_site(ImportSiteKind{ ImportByTestRunner: call })
        || r.input.targets.has_site(ImportSiteKind{ RequireByTestRunner: call });
}

fn find_object_whose_keys_are_walked(r: *const Resolver, key: ExprId): ExprId? {
    const hir = r.input.hir;
    const bound = r.input.bound;
    if (hir.expr(key).kind != .Ident) return null;
    const symbol = switch (bound.binding(key)) {
        .Symbol sym => sym,
        else => return null,
    };
    const init_decl = bound.initializing_declaration(symbol) ?? return null;
    const name = switch (init_decl) {
        .Var n => n,
        else => return null,
    };
    let whole: PatId = name;
    let function: BuiltinId = .ObjectKeys;
    switch (bound.pat_parent[name.idx()]) {
        .Elem elem_parent => {
            const elements = switch (hir.pat(elem_parent.whole).kind) {
                .Array elems => elems,
                else => return null,
            };
            if (elements.len == 0 || !elements[0].eql(elem_parent.element)) return null;
            const elem_data = hir.array_elem(elem_parent.element);
            if (elem_data.is_rest || elem_data.default != null) return null;
            whole = elem_parent.whole;
            function = .ObjectEntries;
        },
        else => {},
    }
    const declaration = switch (bound.pat_parent[whole.idx()]) {
        .Var d => d,
        else => return null,
    };
    const statement = bound.var_stmt[declaration.idx()];
    const above = switch (bound.parent_of_stmt(statement)) {
        .Stmt s => s,
        else => return null,
    };
    const fo = switch (hir.stmt(above).kind) {
        .ForOf f => f,
        else => return null,
    };
    if (fo.is_await) return null;
    const call = switch (hir.expr(hir.skip_type_assertions(fo.expr)).kind) {
        .Call c => c,
        else => return null,
    };
    const reads_loop_var = fo.left.eql(statement)
        && fo.expr.raw < key.raw
        && aliases_mod.is_stable(r, symbol)
        && bound.dynamic_lookup_scope(NodeData{ Expr: key }) == null;
    const fn_found = find_function_run_by(r, hir.call(call).callee);
    if (!reads_loop_var || fn_found == null || fn_found.? != function) return null;
    const args = hir.ids(hir.call(call).args);
    return if (args.len > 0) args[0] else null;
}

pub fn is_key_of_what_stands_above(r: *Resolver, key: ExprId): bool! {
    const keys_opt = find_written_keys(r, key)?;
    if (keys_opt == null) return false;
    let keys = keys_opt.?;
    defer keys.deinit();
    if (keys.items.len == 0) return false;
    for (k of keys.items) {
        switch (k) {
            .Text t => { if (!t.eql(resolve_mod.KNOWN_PROTO)) return false; },
            .Symbol => return false,
        }
    }
    return true;
}

pub fn names_no_builtin_member(r: *Resolver, holder: BuiltinId?, key: ExprId): bool! {
    const input = r.input;
    if (!input.hir.skip_type_assertions(key).eql(key) || input.runs_tests || input.dialect != .Program) {
        return false;
    }
    const value = find_key_initializer(r, key);
    if (h := holder) {
        if (table.has_flag(h, BuiltinFlags.IS_GLOBAL_OBJECT) && find_symbol_function(r, value) != null) {
            return true;
        }
    }
    const candidates: [2]ExprId = [ key, value ];
    for (cand of candidates) {
        if (keys_opt := find_written_keys(r, cand)?) {
            let keys = keys_opt;
            defer keys.deinit();
            if (keys.items.len > 0) {
                let any_listed = false;
                for (k of keys.items) {
                    switch (k) {
                        .Text text => { if (input.names.get(text) != null) { any_listed = true; break; } },
                        .Symbol => { any_listed = true; break; },
                    }
                }
                if (!any_listed) return true;
            }
        }
    }
    return false;
}

fn find_symbol_function(r: *const Resolver, value: ExprId): BuiltinId? {
    const hir = r.input.hir;
    const call = switch (hir.expr(value).kind) {
        .Call c => c,
        else => return null,
    };
    const fn_val = r.value_of(hir.skip_type_assertions(hir.call(call).callee)) ?? return null;
    const canon = table.canonical_id(fn_val.path.id);
    return if (canon == .Symbol || canon == .SymbolFor) canon else null;
}

fn find_key_initializer(r: *const Resolver, key: ExprId): ExprId {
    const hir = r.input.hir;
    const bound = r.input.bound;
    if (hir.expr(key).kind != .Ident) return key;
    const variable = switch (bound.binding(key)) {
        .Symbol sym => sym,
        else => return key,
    };
    if (!aliases_mod.is_stable(r, variable) || bound.dynamic_lookup_scope(NodeData{ Expr: key }) != null) {
        return key;
    }
    return switch (bound.binding_initializer(hir, variable)) {
        .Expression initializer => switch (hir.expr(initializer).kind) {
            .AsConst val => val,
            else => initializer,
        },
        else => key,
    };
}

fn find_written_keys(r: *Resolver, key: ExprId): (std.array_list.Managed(WrittenKey)?)! {
    let walk = WalkOverKeys.init(r.allocator);
    walk.pending.append(PlaceOfKeys{ Key: key })?;
    while (place := walk.pending.pop()) {
        if (!step_to_keys(r, place, *walk)?) return null;
    }
    let out = std.array_list.Managed(WrittenKey).init(r.allocator);
    errdefer out.deinit();
    out.appendSlice(walk.keys.items)?;
    return out;
}

/// The names that an operand of a call spells, where every value that it may have is written in the program.
pub fn find_names_written_as_key(r: *Resolver, key: ExprId): std.array_list.Managed(BuiltinName)! {
    let out = std.array_list.Managed(BuiltinName).init(r.allocator);
    errdefer out.deinit();
    const keys_opt = find_written_keys(r, key)?;
    if (keys_opt == null) return out;
    let keys = keys_opt.?;
    defer keys.deinit();
    for (k of keys.items) {
        switch (k) {
            .Text text => { if (n := r.input.names.get(text)) out.append(n)?; },
            .Symbol name => out.append(name)?,
        }
    }
    return out;
}

fn step_to_keys(r: *Resolver, place: PlaceOfKeys, walk: *WalkOverKeys): bool! {
    return switch (place) {
        .Key key => step_to_key(r, key, walk),
        .Object object => step_to_keys_of_object(r, object, walk),
    };
}

fn step_to_key(r: *Resolver, written: ExprId, walk: *WalkOverKeys): bool! {
    const input = r.input;
    if (sym_res := r.symbol_that_key_is(written)) {
        walk.keys.append(WrittenKey{ Symbol: table.name_of_symbol(sym_res.symbol) })?;
        return true;
    }
    const key = input.hir.skip_type_assertions(written);
    let constant_buf: [1]Constant = undefined;
    let values: []const Constant = constant_buf[0..0];
    switch (input.decisions.constant(input.hir, key)) {
        .Constant val => { constant_buf[0] = val; values = constant_buf[0..1]; },
        .ConstantOutsideDeadZone val => { constant_buf[0] = val; values = constant_buf[0..1]; },
        .Unknown => { values = r.known_set(key); },
    }
    if (!resolve_mod.passes_every_assertion(input.hir, written, null)) return false;
    for (val of values) {
        if (!resolve_mod.passes_every_assertion(input.hir, written, val)) return false;
    }
    if (values.len == 0) {
        if (walk.asked.contains(key)) return true;
        walk.asked.put(key, {})?;
        if (passed := resolve_mod.find_values_passed_for(r.allocator, input.hir, input.bound, input.decisions, key, r)?) {
            let p_list = passed;
            defer p_list.deinit();
            for (expr of p_list.items) { walk.pending.append(PlaceOfKeys{ Key: expr })?; }
            return true;
        }
        if (obj := find_object_whose_keys_are_walked(r, key)) {
            walk.pending.append(PlaceOfKeys{ Object: obj })?;
            return true;
        }
        return false;
    }
    for (val of values) {
        switch (val) {
            .String text => walk.keys.append(WrittenKey{ Text: text })?,
            .Number, .Undefined, .Null, .Boolean, .BigInt => return false,
        }
    }
    return true;
}

fn find_declaration_behind(r: *const Resolver, raw_name: ExprId): FunctionOrClass? {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const name = hir.skip_type_assertions(raw_name);
    if (hir.expr(name).kind != .Ident) return null;
    const symbol = switch (bound.binding(name)) {
        .Symbol sym => sym,
        else => return null,
    };
    const decls = bound.symbol(symbol).decls;
    if (decls.len == 1) {
        switch (decls[0]) {
            .Fn function => return FunctionOrClass{ Function: function },
            .Class cls => return FunctionOrClass{ Class: cls },
            else => {},
        }
    }
    if (!aliases_mod.is_stable(r, symbol)) return null;
    const initializer = switch (bound.binding_initializer(hir, symbol)) {
        .Expression init_expr => init_expr,
        else => return null,
    };
    return switch (hir.expr(hir.skip_type_assertions(initializer)).kind) {
        .Fn function => FunctionOrClass{ Function: function },
        .Class cls => FunctionOrClass{ Class: cls },
        else => null,
    };
}

fn push_values_returned_by(r: *const Resolver, function: FnId, values: *std.array_list.Managed(PlaceOfKeys))! {
    const hir = r.input.hir;
    switch (hir.func(function).body) {
        .Expr value => values.append(PlaceOfKeys{ Object: value })?,
        .Block statements => {
            for (stmt_id of hir.ids(statements)) {
                switch (hir.stmt(stmt_id).kind) {
                    .Return value => {
                        if (v := value.some()) values.append(PlaceOfKeys{ Object: v })?;
                    },
                    else => {},
                }
            }
        },
        .None => {},
    }
}

fn step_to_keys_of_object(r: *const Resolver, raw_object: ExprId, walk: *WalkOverKeys): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const object = hir.skip_type_assertions(raw_object);
    if (walk.objects_seen.contains(object)) return true;
    walk.objects_seen.put(object, {})?;
    switch (hir.expr(object).kind) {
        .Object properties => {
            for (prop_id of properties) {
                const prop = hir.prop(prop_id);
                switch (prop.key) {
                    .Name name => walk.keys.append(WrittenKey{ Text: name })?,
                    .Computed key => walk.pending.append(PlaceOfKeys{ Key: key })?,
                    .None => {
                        if (prop.kind == .Spread) walk.pending.append(PlaceOfKeys{ Object: prop.value })?;
                    },
                    .Private => {},
                }
            }
            return true;
        },
        .Ident => {
            switch (bound.binding(object)) {
                .Symbol symbol => {
                    if (aliases_mod.is_stable(r, symbol)) {
                        switch (bound.binding_initializer(hir, symbol)) {
                            .Expression initializer => walk.pending.append(PlaceOfKeys{ Object: initializer })?,
                            else => {},
                        }
                    }
                },
                else => {},
            }
            return false;
        },
        .Call call => {
            if (function := find_function_run_by(r, hir.call(call).callee)) {
                if (function == .ObjectGetOwnPropertyDescriptors || hands_first_operand_on(function)) {
                    const args = hir.ids(hir.call(call).args);
                    if (args.len > 0) walk.pending.append(PlaceOfKeys{ Object: args[0] })?;
                    return true;
                }
                return false;
            }
            if (decl := find_declaration_behind(r, hir.call(call).callee)) {
                switch (decl) {
                    .Function function => push_values_returned_by(r, function, *walk.pending)?,
                    .Class => {},
                }
            }
            return false;
        },
        .New call => {
            if (decl := find_declaration_behind(r, hir.call(call).callee)) {
                switch (decl) {
                    .Class cls => {
                        for (mem_id of hir.class_decl(cls).members) {
                            const mem = hir.member(mem_id);
                            if (mem.kind == .Property && !mem.flags.contains(Flags.STATIC)) {
                                switch (mem.key) {
                                    .Name name => walk.keys.append(WrittenKey{ Text: name })?,
                                    else => {},
                                }
                            }
                        }
                    },
                    .Function => {},
                }
            }
            return false;
        },
        else => return false,
    }
}

fn note_written_key(
    r: *const Resolver,
    holder: BuiltinId,
    key: WrittenKey,
    runs: WriteRuns,
    found: *WritesFound,
)! {
    let text_opt: Atom? = null;
    let name_opt: BuiltinName? = null;
    switch (key) {
        .Text t => { text_opt = t; name_opt = r.input.names.get(t); },
        .Symbol s => { name_opt = s; },
    }
    let is_added = takes_no_names(holder);
    if (name := name_opt) {
        switch (table.member(holder, name)) {
            .Found member => {
                found.stores_loader_functions =
                    found.stores_loader_functions || module_cache.is_function_that_loader_calls(member);
                if (runs == .Always && table.canonical_id(member) == .Promise) {
                    found.replaces_promise = true;
                }
                if (runs == .WhereNothingIsThere && is_there_and_not_falsy(member)) return;
                if (may_be_replaced(member)) found.replace(member)?;
                const mem_holder = if (h := table.entry(member).holder) table.canonical_id(h) else null;
                is_added = mem_holder == null || mem_holder.? != holder;
            },
            .Unknown, .Absent => { is_added = takes_no_names(holder); },
        }
    }
    if (is_added) {
        if (text := text_opt) {
            found.names.append(BuiltinAtomPair{ id: holder, name: text })?;
        }
    }
}

fn note_write_under(
    r: *const Resolver,
    holder: BuiltinId,
    keys_opt: ([]const WrittenKey)?,
    runs: WriteRuns,
    found: *WritesFound,
)! {
    if (keys_opt == null) {
        found.open(holder)?;
        return;
    }
    const keys = keys_opt.?;
    for (key of keys) { note_written_key(r, holder, key, runs, found)?; }
}

fn note_keys_of_operand(
    r: *Resolver,
    holders: []const BuiltinId,
    source: ExprId,
    found: *WritesFound,
)! {
    let walk = WalkOverKeys.init(r.allocator);
    walk.pending.append(PlaceOfKeys{ Object: source })?;
    let knows_all = true;
    while (place := walk.pending.pop()) {
        const ok = step_to_keys(r, place, *walk)?;
        knows_all = knows_all && ok;
    }
    for (holder of holders) {
        for (key of walk.keys.items) {
            note_written_key(r, holder, key, .Always, found)?;
        }
        if (!knows_all) found.open(holder)?;
    }
}

fn find_how_member_is_written(r: *const Resolver, member: ExprId): WriteRuns? {
    if (mention_use.is_deleted(r, member)) return .Always;
    const hir = r.input.hir;
    const bound = r.input.bound;
    const target = bound.get_assignment_target(hir, outermost_assertion_of(r, member)) ?? return null;
    return switch (target) {
        .Assign op_opt => {
            if (op := op_opt) {
                if (op == .Nullish || op == .Or) return .WhereNothingIsThere;
            }
            return .Always;
        },
        .Unary, .ForInOrOf => .Always,
    };
}

fn look_at_call_of_writer(r: *Resolver, expr: ExprId, found: *WritesFound)! {
    const hir = r.input.hir;
    let call: CallId = undefined;
    switch (hir.expr(expr).kind) {
        .Call c => { call = c; },
        else => { return; },
    }
    const function = find_function_run_by(r, hir.call(call).callee) ?? return;
    look_at_call_of_function(r, expr, function, found)?;
    if (is_of_test_runner(function)) look_at_calls_chained_behind(r, expr, found)?;
}

fn look_at_calls_chained_behind(r: *Resolver, first: ExprId, found: *WritesFound)! {
    const hir = r.input.hir;
    let call0: CallId = undefined;
    switch (hir.expr(first).kind) {
        .Call c => { call0 = c; },
        else => { return; },
    }
    const mk0 = hir.member_key(hir.skip_type_assertions(hir.call(call0).callee)) ?? return;
    const runner = find_holder_behind(r, mk0.object) ?? return;
    if (!is_of_test_runner(runner)) return;
    let link = first;
    while (true) {
        const callee = module_objects.find_member_of(r, link) ?? break;
        if (mentions.mentioned_id(r.state(callee)) != null) break;
        const next_call = find_plain_call_of(r, callee) ?? break;
        if (mk := hir.member_key(callee)) {
            switch (mk.key) {
                .Name name => {
                    if (bname := r.input.names.get(name)) {
                        switch (table.member(runner, bname)) {
                            .Found function => look_at_call_of_function(r, next_call, table.canonical_id(function), found)?,
                            else => {},
                        }
                    }
                },
                else => {},
            }
        }
        link = next_call;
    }
}

fn look_at_call_of_function(r: *Resolver, expr: ExprId, function: BuiltinId, found: *WritesFound)! {
    const hir = r.input.hir;
    let call: CallId = undefined;
    switch (hir.expr(expr).kind) {
        .Call c => { call = c; },
        else => { return; },
    }
    const writer_opt = find_writer(function);
    if (writer_opt == null && !leaves_operands_as_they_are(function)) return;

    let operands = std.array_list.Managed(ExprId).init(r.allocator);
    defer operands.deinit();
    for (op of hir.ids(hir.call(call).args)) {
        operands.append(hir.skip_type_assertions(op))?;
    }
    if (answers_first_operand(function)
        && mention_use.classify_use(r, expr) != .Inspected
        && operands.items.len > 0)
    {
        if (holder := find_holder_behind(r, operands.items[0])) {
            found.note_object_out_of_sight(holder)?;
        }
    }
    if (writer_opt == null) {
        found.followed.appendSlice(operands.items)?;
        return;
    }
    const writer = writer_opt.?;
    for (op of operands.items) {
        if (hir.expr(op).kind == .Spread) {
            if (operands.items.len > 0) {
                if (holder := find_holder_behind(r, operands.items[0])) found.open(holder)?;
            }
            found.note_writer_out_of_sight(writer)?;
            return;
        }
    }
    switch (writer) {
        .Spy, .MemberOfOperand, .MemberOfReceiverOperand => {
            if (operands.items.len < 2) return;
            const first = operands.items[0];
            const key = operands.items[1];
            const object = if (writer == .MemberOfReceiverOperand && operands.items.len > 3)
                operands.items[3]
            else
                first;
            found.followed.append(first)?;
            found.followed.append(object)?;
            const keys_opt = find_written_keys(r, key)?;
            const keys_slice: ([]const WrittenKey)? = if (ks := keys_opt) ks.items else null;
            defer {
                if (keys_opt != null) {
                    let ks = keys_opt.?;
                    ks.deinit();
                }
            }
            const holder_opt = find_holder_behind(r, object);
            if (holder_opt != null && (writer != .Spy || !is_module_namespace(r, object))) {
                const holder = holder_opt.?;
                const runs = find_when_write_runs(r, expr, holder, keys_slice);
                note_write_under(r, holder, keys_slice, runs, found)?;
            } else if (writer == .Spy) {
                let spy_name: Atom? = null;
                if (ks := keys_slice) {
                    if (ks.len == 1) {
                        switch (ks[0]) {
                            .Text n => { spy_name = n; },
                            .Symbol => {},
                        }
                    }
                }
                found.spy_calls.append(SpyCall{ call: expr, object: object, name: spy_name })?;
            }
        },
        .MemberOfReceiver => {
            const callee = hir.skip_type_assertions(hir.call(call).callee);
            const mk = hir.member_key(callee) ?? return;
            if (operands.items.len == 0) return;
            const holder = find_holder_behind(r, mk.object) ?? return;
            found.followed.append(hir.skip_type_assertions(mk.object))?;
            const keys_opt = find_written_keys(r, operands.items[0])?;
            const keys_slice: ([]const WrittenKey)? = if (ks := keys_opt) ks.items else null;
            defer {
                if (keys_opt != null) {
                    let ks = keys_opt.?;
                    ks.deinit();
                }
            }
            note_write_under(r, holder, keys_slice, .Always, found)?;
        },
        .KeysOfOperands => {
            if (operands.items.len == 0) return;
            const object = operands.items[0];
            const holder = find_holder_behind(r, object) ?? return;
            found.followed.append(object)?;
            const single: [1]BuiltinId = [ holder ];
            let i: usize = 1;
            while (i < operands.items.len) : (i += 1) {
                note_keys_of_operand(r, single[0..], operands.items[i], found)?;
            }
        },
        .Global => {
            if (operands.items.len > 0) {
                const keys_opt = find_written_keys(r, operands.items[0])?;
                const keys_slice: ([]const WrittenKey)? = if (ks := keys_opt) ks.items else null;
                defer {
                    if (keys_opt != null) {
                        let ks = keys_opt.?;
                        ks.deinit();
                    }
                }
                note_write_under(r, .GlobalThis, keys_slice, .Always, found)?;
            }
        },
        .Matchers => {
            if (operands.items.len > 0) {
                note_keys_of_operand(r, table.HOLDERS_OF_MATCHERS[0..], operands.items[0], found)?;
            }
        },
        .MockedModules => {
            if (!r.input.targets.has_site(ImportSiteKind{ MockModule: expr })) {
                found.hands_mock_on = true;
            }
        },
        .TestRunner => {},
        .Timers, .SystemTime, .LoadedModules => found.note_writer_out_of_sight(writer)?,
    }
}

fn find_when_write_runs(r: *const Resolver, write: ExprId, holder: BuiltinId, keys_opt: ([]const WrittenKey)?): WriteRuns {
    const keys = keys_opt ?? return .Always;
    if (keys.len != 1) return .Always;
    const text = switch (keys[0]) {
        .Text t => t,
        .Symbol => return .Always,
    };
    const bname = r.input.names.get(text) ?? return .Always;
    const member = switch (table.member(holder, bname)) {
        .Found m => m,
        else => return .Always,
    };
    return if (mention_use.is_behind_test_that_finds_member_missing(r, write, table.canonical_id(member)))
        .WhereNothingIsThere
    else
        .Always;
}

fn look_at_member_written(r: *Resolver, member: ExprId, found: *WritesFound)! {
    const mk = r.input.hir.member_key(member) ?? return;
    const holder = find_holder_behind(r, mk.object) ?? return;
    const raw_runs = find_how_member_is_written(r, member) ?? return;
    switch (mk.key) {
        .Name name => {
            const single: [1]WrittenKey = [ WrittenKey{ Text: name } ];
            const runs = if (raw_runs == .Always) find_when_write_runs(r, member, holder, single[0..]) else raw_runs;
            note_write_under(r, holder, single[0..], runs, found)?;
        },
        .Computed key => {
            const keys_opt = find_written_keys(r, key)?;
            const keys_slice: ([]const WrittenKey)? = if (ks := keys_opt) ks.items else null;
            defer {
                if (keys_opt != null) {
                    let ks = keys_opt.?;
                    ks.deinit();
                }
            }
            const runs = if (raw_runs == .Always) find_when_write_runs(r, member, holder, keys_slice) else raw_runs;
            note_write_under(r, holder, keys_slice, runs, found)?;
        },
        .PrivateName => {},
    }
}

fn look_at_stores_to_globals(r: *const Resolver, found: *WritesFound)! {
    const input = r.input;
    for (entry of input.bound.runtime.unbound_name_stores()) {
        let name: Atom = undefined;
        switch (input.hir.expr(entry.target).kind) {
            .Ident n => { name = n; },
            else => { continue; },
        }
        if (r.state(entry.target) == .NotEvaluated || input.bound.binding(entry.target) != .Free) {
            continue;
        }
        const runs: WriteRuns = switch (entry.kind) {
            .CompoundAssign op => if (op == .Nullish || op == .Or) .WhereNothingIsThere else .Always,
            else => .Always,
        };
        note_written_key(r, .GlobalThis, WrittenKey{ Text: name }, runs, found)?;
    }
}

struct PatternWalkItem {
    holder: ResolvedValue,
    pattern: PatId,
}

fn look_at_pattern_over_builtin(
    r: *const Resolver,
    root_holder: ResolvedValue,
    root_pattern: PatId,
    found: *WritesFound,
)! {
    const hir = r.input.hir;
    let pending = std.array_list.Managed(PatternWalkItem).init(r.allocator);
    defer pending.deinit();
    pending.append(PatternWalkItem{ holder: root_holder, pattern: root_pattern })?;
    while (item := pending.pop()) {
        let properties: []const resolve_mod.PatPropId = undefined;
        switch (hir.pat(item.pattern).kind) {
            .Object p => { properties = p; },
            else => { continue; },
        }
        for (prop_id of properties) {
            const prop = hir.pat_prop(prop_id);
            let name_opt: Atom? = null;
            if (!prop.is_rest) {
                switch (prop.key) {
                    .Name n => { name_opt = n; },
                    else => {},
                }
            }
            if (name_opt == null) {
                found.note_runner_out_of_sight(holder_of(item.holder.path.id))?;
                continue;
            }
            const name = name_opt.?;
            if (mention_use.is_inherited_object_prototype_member(r, item.holder.path.id, name)) {
                found.note_object_out_of_sight(holder_of(item.holder.path.id))?;
            }
            const member_opt = paths_mod.find_named_member(r, item.holder, name);
            if (member_opt == null) {
                found.note_runner_out_of_sight(holder_of(item.holder.path.id))?;
                continue;
            }
            const member = member_opt.?;
            switch (hir.pat(prop.value).kind) {
                .Ident => {
                    if (!mention_use.is_local_alias(r, prop.value)) {
                        found.note_object_out_of_sight(holder_of(member.id))?;
                    }
                },
                .Array => found.note_object_out_of_sight(holder_of(member.id))?,
                .Object => pending.append(PatternWalkItem{
                    holder: ResolvedValue.object(member),
                    pattern: prop.value,
                })?,
                .Missing => {},
            }
        }
    }
}

fn binary_search_expr(sorted: []const ExprId, target: ExprId): bool {
    let lo: usize = 0;
    let hi: usize = sorted.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        if (sorted[mid].raw == target.raw) return true;
        if (sorted[mid].raw < target.raw) { lo = mid + 1; } else { hi = mid; }
    }
    return false;
}

fn is_followed_where_exposed(r: *const Resolver, object: ExprId, found: *const WritesFound): bool {
    if (binary_search_expr(found.followed.items, object)) return true;
    if (member := module_objects.find_member_of(r, object)) {
        if (mention_use.is_deleted(r, member) || is_callee_of_site_of_runner(r, member)) return true;
    }
    const value = outermost_assertion_of(r, object);
    return switch (r.input.bound.parent_of_expr(value)) {
        .ClassExtends => true,
        else => false,
    };
}

fn look_at_mention_of_builtin(r: *const Resolver, expr: ExprId, found: *WritesFound)! {
    const st = r.state(expr);
    const id_opt: BuiltinId? = switch (st) {
        .DynamicGlobal path => path.id,
        else => mentions.mentioned_id(st),
    };
    const id = id_opt ?? return;
    const object = holder_of(id);
    const writer = find_writer(object);
    if (writer == null
        && !is_of_test_runner(object)
        && !contains_id(table.HOLDERS_OF_MATCHERS[0..], object)
        && !opens_where_handed_on(object))
    {
        return;
    }
    switch (mention_use.classify_use(r, expr)) {
        .Inspected, .Aliased => {},
        .Holder => {
            if (is_of_test_runner(object)) {
                if (member := module_objects.find_member_of(r, expr)) {
                    if (!r.is_resolved(member) && !mention_use.is_only_tested(r, member)) {
                        found.note_runner_out_of_sight(object)?;
                    }
                }
            }
        },
        .Called call => {
            if (writer != null && !is_run_by_plain_call(r, call, object)) {
                found.note_object_out_of_sight(object)?;
            }
        },
        .ReadByComputedKey => found.note_runner_out_of_sight(object)?,
        .Destructured pattern => {
            if (holder := r.value_of(expr) ?? r.held_value_of(expr)) {
                look_at_pattern_over_builtin(r, holder, pattern, found)?;
            } else {
                found.note_object_out_of_sight(object)?;
            }
        },
        .Exposed => {
            if (!is_followed_where_exposed(r, expr, found)) {
                found.note_object_out_of_sight(object)?;
            }
        },
    }
}

fn look_at_loads_of_native_modules(r: *const Resolver, found: *WritesFound)! {
    const input = r.input;
    for (entry of input.targets.items()) {
        if (imports_mod.has_source(entry.module)) continue;
        const namespace = table.canonical_id(table.namespace_of(entry.module));
        switch (entry.site) {
            .MockModule call => {
                if (r.state(call) != .NotEvaluated
                    && table.object_replacing_namespace(entry.module) == null
                    && entry.module != .BunTest)
                {
                    found.members.append(namespace)?;
                }
            },
            .ImportCall call => {
                if (!imports_mod.is_import_awaited_at_once(r, call) && r.state(call) != .NotEvaluated) {
                    found.note_object_out_of_sight(namespace)?;
                }
            },
            .ImportByTestRunner call => {
                if (r.state(call) != .NotEvaluated) found.note_object_out_of_sight(namespace)?;
            },
            .RequireByTestRunner call => {
                if (r.state(call) != .NotEvaluated) found.note_object_out_of_sight(namespace)?;
            },
            .ExportStar => found.note_object_out_of_sight(namespace)?,
            .ImportEquals imp => {
                if (input.hir.import_equals(imp).flags.contains(Flags.EXPORT)) {
                    found.note_object_out_of_sight(namespace)?;
                }
            },
            .ExportFrom exp => {
                for (item_id of input.hir.export_from(exp).items) {
                    const item = input.hir.export_item(item_id);
                    if (!item.type_only) {
                        if (bname := input.names.get(item.local)) {
                            if (exported := imports_mod.find_export(r, namespace, bname)) {
                                found.note_object_out_of_sight(holder_of(exported.id))?;
                            }
                        }
                    }
                }
            },
            else => {},
        }
    }
}

fn look_at_imported_names_handed_on(r: *Resolver, found: *WritesFound)! {
    const bound = r.input.bound;
    let it = r.aliases.iterator();
    while (entry := it.next()) {
        const symbol = entry.key_ptr.*;
        switch (entry.value_ptr.*) {
            .Known val => {
                if (r.is_exported(symbol)
                    || bound.is_visible_to_eval(symbol)
                    || r.is_named_outside(symbol)?)
                {
                    found.note_object_out_of_sight(holder_of(val.path.id))?;
                }
            },
            .Initializer => {},
        }
    }
}

fn sort_expr_ids(list: *std.array_list.Managed(ExprId)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].raw > key.raw) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

fn sort_builtin_atom_pairs(list: *std.array_list.Managed(BuiltinAtomPair)) {
    let items = list.items;
    let i: usize = 1;
    while (i < items.len) : (i += 1) {
        const key = items[i];
        let j = i;
        while (j > 0 && items[j - 1].id.to_wire() > key.id.to_wire()) { items[j] = items[j - 1]; j -= 1; }
        items[j] = key;
    }
}

pub fn collect_replaced_members(r: *Resolver)! {
    if (!r.input.runs_tests) return;
    let found = WritesFound.init(r.allocator);
    look_at_loads_of_native_modules(r, *found)?;
    look_at_imported_names_handed_on(r, *found)?;
    look_at_stores_to_globals(r, *found)?;
    for (call of r.evaluated_calls()) {
        look_at_call_of_writer(r, call, *found)?;
    }
    sort_expr_ids(*found.followed);
    const range = r.evaluated_exprs();
    let raw = range.start;
    while (raw < range.end) : (raw += 1) {
        const expr = ExprId{ raw: raw };
        if (r.state(expr) == .NotEvaluated) continue;
        look_at_member_written(r, expr, *found)?;
        look_at_mention_of_builtin(r, expr, *found)?;
    }
    r.output.replaced_members.appendSlice(found.members.items)?;
    r.output.opened_holders.appendSlice(found.opened.items)?;
    r.output.names_added.appendSlice(found.names.items)?;
    r.output.spy_calls.appendSlice(found.spy_calls.items)?;
    r.output.hands_spy_on = found.hands_spy_on;
    r.output.hands_mock_on = found.hands_mock_on;
    r.output.resets_modules = found.resets_modules;
    r.output.stores_loader_functions = found.stores_loader_functions;
}

/// `(root => { root.Promise = other })(globalThis)`
fn writes_promise_through_variable(r: *Resolver, member: ExprId): bool! {
    const mk = r.input.hir.member_key(member) ?? return false;
    const name = switch (mk.key) {
        .Name n => n,
        else => return false,
    };
    const how = find_how_member_is_written(r, member);
    return how != null
        && how.? == .Always
        && may_be_global_promise(r, mk.object, name)?
        && !mention_use.is_behind_test_that_finds_member_missing(r, member, .Promise);
}

pub fn may_be_global_promise(r: *Resolver, object: ExprId, name: Atom): bool! {
    const bname = r.input.names.get(name) ?? return false;
    return bname.eql(table.entry(.Promise).name) && global_object_flows_to(r, object)?;
}

fn global_object_flows_to(r: *Resolver, object: ExprId): bool! {
    const hir = r.input.hir;
    const bound = r.input.bound;
    const decisions = r.input.decisions;
    let followed = std.AutoHashMap(SymbolId, void).init(r.allocator);
    defer followed.deinit();
    let pending = std.array_list.Managed(ExprId).init(r.allocator);
    defer pending.deinit();
    pending.append(object)?;
    while (raw_val := pending.pop()) {
        const holder = find_holder_behind(r, raw_val);
        if (holder != null && holder.? == .GlobalThis) return true;
        const value = hir.skip_type_assertions(raw_val);
        switch (hir.expr(value).kind) {
            .Cond cond => {
                const branches = hir.branches(cond.branches);
                pending.append(branches.yes)?;
                pending.append(branches.no)?;
            },
            .Binary b => {
                if (b.op == .Or || b.op == .Nullish) {
                    pending.append(b.left)?;
                    pending.append(b.right)?;
                } else if (b.op == .And || b.op == .Comma) {
                    pending.append(b.right)?;
                }
            },
            .Assign a => {
                pending.append(a.target)?;
                pending.append(a.value)?;
            },
            .Ident => switch (bound.binding(value)) {
                .Symbol variable => {
                    if (!followed.contains(variable)) {
                        followed.put(variable, {})?;
                        if (passed := resolve_mod.find_values_passed_for(r.allocator, hir, bound, decisions, value, r)?) {
                            let p_list = passed;
                            defer p_list.deinit();
                            pending.appendSlice(p_list.items)?;
                        }
                        for (decl of bound.symbol(variable).decls) {
                            switch (decl) {
                                .Var pattern => {
                                    if (init_expr := bound.pat_parent[pattern.idx()].initializer(hir).some()) {
                                        pending.append(init_expr)?;
                                    }
                                },
                                else => {},
                            }
                        }
                        for (store of bound.stores_to(variable)) {
                            const target = outermost_assertion_of(r, store.target);
                            switch (bound.parent_of_expr(target)) {
                                .Expr assignment => pending.append(assignment)?,
                                else => {},
                            }
                        }
                    }
                },
                else => {},
            },
            else => {},
        }
    }
    return false;
}

fn collect_writes_in_executable(r: *Resolver)! {
    if (r.input.dialect != .Program) return;
    let found = WritesFound.init(r.allocator);
    look_at_stores_to_globals(r, *found)?;
    let has_relevant_holder = false;
    for (id of r.output.mentioned.items) {
        const h = holder_of(id);
        if (h == .GlobalThis || takes_names_that_a_file_spells(h)) {
            has_relevant_holder = true;
            break;
        }
    }
    if (has_relevant_holder) {
        for (call of r.evaluated_calls()) {
            look_at_call_of_writer(r, call, *found)?;
        }
        const range = r.evaluated_exprs();
        let raw = range.start;
        while (raw < range.end) : (raw += 1) {
            const expr = ExprId{ raw: raw };
            if (r.state(expr) == .NotEvaluated) continue;
            look_at_member_written(r, expr, *found)?;
            if (writes_promise_through_variable(r, expr)?) {
                found.replaces_promise = true;
            }
        }
    }
    r.output.replaces_promise = found.replaces_promise;
    const names = r.input.names;
    r.output.names_added.clearRetainingCapacity();
    for (item of found.names.items) {
        if (!takes_names_that_a_file_spells(item.id)) continue;
        let is_found = false;
        if (bname := names.get(item.name)) {
            switch (table.member(item.id, bname)) {
                .Found => { is_found = true; },
                else => {},
            }
        }
        if (!is_found) r.output.names_added.append(item)?;
    }
}

pub fn collect_names_added(r: *Resolver)! {
    if (!r.input.runs_tests) collect_writes_in_executable(r)?;
    let seen = std.AutoHashMap(BuiltinAtomPair, void).init(r.allocator);
    defer seen.deinit();
    let write: usize = 0;
    let read: usize = 0;
    while (read < r.output.names_added.items.len) : (read += 1) {
        const item = r.output.names_added.items[read];
        if (!seen.contains(item)) {
            seen.put(item, {})?;
            r.output.names_added.items[write] = item;
            write += 1;
        }
    }
    r.output.names_added.items.len = write;
    sort_builtin_atom_pairs(*r.output.names_added);
}
