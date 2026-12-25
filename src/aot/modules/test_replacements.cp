// Source: bun-v1.5.0 src/aot/modules/test_replacements.rs | Eco: decouple

pub struct SymbolId {
    raw: u32,

    fn eql(other: SymbolId): bool {
        return _.raw == other.raw;
    }

    fn isSome(): bool {
        return _.raw != 0xFFFF_FFFF;
    }
}

pub struct ExprId {
    raw: u32,

    fn eql(other: ExprId): bool {
        return _.raw == other.raw;
    }

    fn isSome(): bool {
        return _.raw != 0xFFFF_FFFF;
    }
}

pub struct StmtId {
    raw: u32,
}

pub struct PatId {
    raw: u32,
}

pub struct VarDeclId {
    raw: u32,
}

pub struct FileId {
    raw: u32,

    fn eql(other: FileId): bool {
        return _.raw == other.raw;
    }
}

pub struct AtomId {
    raw: u32,

    fn eql(other: AtomId): bool {
        return _.raw == other.raw;
    }
}

pub enum RuntimeModule: u16 {
    BunTest,
    NodeFs,
    NodePath,
    NodeProcess,
    Other,
}

pub enum BuiltinId: u16 {
    BunTestNamespace,
    BunJest,
    MockModule,
    SpyOn,
    SetTimeout,
    Other,
}

pub union(enum) ModuleRef {
    File: FileId,
    Runtime: RuntimeModule,
    External: u32,

    fn eql(other: ModuleRef): bool {
        return switch (_) {
            .File f1 => switch (other) {
                .File f2 => f1.raw == f2.raw,
                else => false,
            },
            .Runtime r1 => switch (other) {
                .Runtime r2 => r1 == r2,
                else => false,
            },
            .External e1 => switch (other) {
                .External e2 => e1 == e2,
                else => false,
            },
        };
    }
}

pub enum ImportPhase: u8 {
    Eval,
    Defer,
}

pub union(enum) StandsFor {
    ImportedNamespace: ModuleRef,
    RequiredNamespace: ModuleRef,
    Exports: ModuleRef,
    Copy: ModuleRef,

    fn module(): ModuleRef {
        return switch (_) {
            .ImportedNamespace m => m,
            .RequiredNamespace m => m,
            .Exports m => m,
            .Copy m => m,
        };
    }
}

pub enum ViewKind: u8 {
    Namespace,
    Exports,
}

pub struct HolderEntry {
    symbol: SymbolId,
    call: ExprId,
    view_kind: ViewKind,
    module: ModuleRef,
}

pub struct ModuleObjectName {
    symbol: SymbolId,
    stands_for: StandsFor,
}

pub struct ReplacedNameEntry {
    module: ModuleRef,
    name: AtomId,
}

pub struct SpyCall {
    call: ExprId,
    object: ExprId,
    name: AtomId?,
}

pub struct SpiesOnUnknownObjects {
    names: std.array_list.Managed(AtomId),
    is_any_name: bool,

    static fn init(allocator: std.mem.Allocator): SpiesOnUnknownObjects {
        return SpiesOnUnknownObjects{
            names: std.array_list.Managed(AtomId).init(allocator),
            is_any_name: false,
        };
    }

    ~init() {
        _.names.deinit();
    }
}

pub union(enum) LoadedObjectUse {
    OnlyRead: void,
    Held: SymbolId,
    Escapes: void,
}

pub enum ImportSiteKind: u8 {
    ImportCall,
    ImportByTestRunner,
    Require,
    ImportMetaRequire,
    GetBuiltinModule,
    RequireByTestRunner,
    ImportEquals,
    JsxRuntime,
    JsxPackage,
    Import,
    ExportFrom,
    ExportStar,
    RequireResolve,
    ImportMetaResolve,
    MockModule,
}

pub struct ImportSite {
    kind: ImportSiteKind,
    call: ExprId,
    stmt: StmtId,
    is_dead: bool,
    is_export_flag: bool,
    has_namespace: bool,
    namespace_symbol: SymbolId,
    is_plugin_module_call: bool,
    arg_count: usize,
    factory_takes_nothing: bool,
}

pub union(enum) ScannedSite {
    Module: ModuleRef,
    Candidates: u32,
    AllModules: void,
    Unresolved: void,
    Erased: void,
}

pub union(enum) BindingKind {
    Symbol: SymbolId,
    Arguments: void,
    CommonJs: void,
    Free: void,
}

pub enum ExprTag: u8 {
    Ident,
    Call,
    Await,
    Member,
    UnaryTest,
    BinaryEq,
    BinaryAnd,
    BinaryLogical,
    Cond,
    TypeAssertion,
    ArrowFn,
    Other,
}

pub enum StmtTag: u8 {
    ExprStmt,
    CondTest,
    Other,
}

pub union(enum) ParentNode {
    Expr: ExprId,
    Stmt: StmtId,
    VarInit: VarDeclId,
    None: void,
}

pub struct ExprNode {
    tag: ExprTag,
    parent: ParentNode,
    callee: ExprId = ExprId{ raw: 0xFFFF_FFFF },
    object: ExprId = ExprId{ raw: 0xFFFF_FFFF },
    left: ExprId = ExprId{ raw: 0xFFFF_FFFF },
    test_expr: ExprId = ExprId{ raw: 0xFFFF_FFFF },
    inner: ExprId = ExprId{ raw: 0xFFFF_FFFF },
    binding: BindingKind = BindingKind{ Free: {} },
    is_dead: bool = false,
    is_in_type_query: bool = false,
    is_evaluated_ident: bool = false,
    has_dynamic_lookup: bool = false,
    builtin: BuiltinId? = null,
    member_name: ([]const u8)? = null,
    is_mock_site_callee: bool = false,
}

pub struct StmtNode {
    tag: StmtTag,
    test_expr: ExprId = ExprId{ raw: 0xFFFF_FFFF },
}

pub struct VarDeclNode {
    is_export: bool,
    only_named_props: bool,
    holder_symbol: SymbolId?,
    all_allowed_members: bool,
}

pub union(enum) PendingBinding {
    Namespace: ModuleRef,
    DeferredNamespace: ModuleRef,
    Variable: u32,
    Synthetic: ReplacedNameEntry,
    NamespaceRead: ModuleRef,
    Other: void,
}

pub struct NamedBinding {
    symbol: SymbolId,
    binding: PendingBinding,
    visible_to_eval: bool,
}

pub union(enum) LoadsState {
    Never: void,
    InSight: usize,
    HandedOn: void,
}

pub const MEMBERS_THAT_LEAVE_MODULES_ALONE: [30][]const u8 = [
    "advanceTimersByTime",
    "advanceTimersToNextTimer",
    "clearAllMocks",
    "clearAllTimers",
    "fn",
    "getMockedSystemTime",
    "getRealSystemTime",
    "getTimerCount",
    "hoisted",
    "isFakeTimers",
    "isMockFunction",
    "mocked",
    "now",
    "resetAllMocks",
    "restore",
    "restoreAllMocks",
    "runAllTicks",
    "runAllTimers",
    "runOnlyPendingTimers",
    "setSystemTime",
    "setTimeout",
    "spyOn",
    "stubEnv",
    "stubGlobal",
    "unstubAllEnvs",
    "unstubAllGlobals",
    "useFakeTimers",
    "useRealTimers",
    "waitFor",
    "waitUntil",
];

pub fn testRunnerObject(): BuiltinId {
    return .BunTestNamespace;
}

pub fn returnsTestRunnerObject(builtin: BuiltinId): bool {
    return builtin == .BunJest;
}

pub fn mocksModules(builtin: BuiltinId): bool {
    return builtin == .MockModule;
}

pub fn leadsToMocks(builtin: BuiltinId): bool {
    return builtin == testRunnerObject() || returnsTestRunnerObject(builtin) || mocksModules(builtin);
}

pub fn leavesModulesAloneByName(name: []const u8): bool {
    for (entry of MEMBERS_THAT_LEAVE_MODULES_ALONE) {
        if (std.mem.eql(u8, entry, name)) return true;
    }
    return false;
}

pub fn allowsMember(holder: BuiltinId, member: BuiltinId, member_name: ([]const u8)?): bool {
    if (holder == testRunnerObject() || leadsToMocks(member)) return true;
    if (name := member_name) return leavesModulesAloneByName(name);
    return false;
}

fn cmpModuleObjectName(ctx: void, a: ModuleObjectName, b: ModuleObjectName): bool {
    * = ctx;
    return a.symbol.raw < b.symbol.raw;
}

pub struct ReplacementImports {
    spies_on_unknown_objects: SpiesOnUnknownObjects,
    bindings: std.array_list.Managed(NamedBinding),
    holders: std.array_list.Managed(HolderEntry),
    namespaces_spied_on_whole: std.array_list.Managed(ModuleRef),
    namespaces_handed_out: std.array_list.Managed(ModuleRef),
    replaced_variables: std.array_list.Managed(u32),
    replaced_names: std.array_list.Managed(ReplacedNameEntry),
    mocked_modules: std.array_list.Managed(ModuleRef),
    library_modules_answered_for: std.array_list.Managed(RuntimeModule),
    mocks_any_module: bool,

    static fn init(allocator: std.mem.Allocator): ReplacementImports {
        return ReplacementImports{
            spies_on_unknown_objects: SpiesOnUnknownObjects.init(allocator),
            bindings: std.array_list.Managed(NamedBinding).init(allocator),
            holders: std.array_list.Managed(HolderEntry).init(allocator),
            namespaces_spied_on_whole: std.array_list.Managed(ModuleRef).init(allocator),
            namespaces_handed_out: std.array_list.Managed(ModuleRef).init(allocator),
            replaced_variables: std.array_list.Managed(u32).init(allocator),
            replaced_names: std.array_list.Managed(ReplacedNameEntry).init(allocator),
            mocked_modules: std.array_list.Managed(ModuleRef).init(allocator),
            library_modules_answered_for: std.array_list.Managed(RuntimeModule).init(allocator),
            mocks_any_module: false,
        };
    }

    ~init() {
        _.spies_on_unknown_objects.~init();
        _.bindings.deinit();
        _.holders.deinit();
        _.namespaces_spied_on_whole.deinit();
        _.namespaces_handed_out.deinit();
        _.replaced_variables.deinit();
        _.replaced_names.deinit();
        _.mocked_modules.deinit();
        _.library_modules_answered_for.deinit();
    }

    fn collectModuleObjectNames(allocator: std.mem.Allocator): std.array_list.Managed(ModuleObjectName)! {
        let out = std.array_list.Managed(ModuleObjectName).init(allocator);
        errdefer out.deinit();
        for (b of _.bindings.items) {
            switch (b.binding) {
                .Namespace mod => out.append(ModuleObjectName{ symbol: b.symbol, stands_for: StandsFor{ ImportedNamespace: mod } })?,
                .DeferredNamespace mod => out.append(ModuleObjectName{ symbol: b.symbol, stands_for: StandsFor{ ImportedNamespace: mod } })?,
                else => {},
            }
        }
        for (h of _.holders.items) {
            const sf = switch (h.view_kind) {
                .Namespace => StandsFor{ RequiredNamespace: h.module },
                .Exports => StandsFor{ Exports: h.module },
            };
            out.append(ModuleObjectName{ symbol: h.symbol, stands_for: sf })?;
        }
        const empty_ctx: void = undefined;
        std.mem.sort(ModuleObjectName, out.items, empty_ctx, cmpModuleObjectName);
        return out;
    }

    fn mock(*_, module: ModuleRef)! {
        _.mocked_modules.append(module)?;
    }

    fn mockEveryModule(*_, compiled_files: []const FileId)! {
        if (_.mocks_any_module) return;
        _.mocks_any_module = true;
        for (file of compiled_files) {
            _.mock(ModuleRef{ File: file })?;
        }
    }
}

pub fn findUser(exprs: []const ExprNode, value: ExprId): ExprId? {
    if (value.raw >= exprs.len) return null;
    return switch (exprs[value.raw].parent) {
        .Expr u => if (u.isSome()) u else null,
        else => null,
    };
}

pub fn skipTypeAssertions(exprs: []const ExprNode, start: ExprId): ExprId {
    let cur = start;
    while (cur.raw < exprs.len && exprs[cur.raw].tag == .TypeAssertion) {
        if (!exprs[cur.raw].inner.isSome()) break;
        cur = exprs[cur.raw].inner;
    }
    return cur;
}

pub fn findOutermostTypeAssertion(exprs: []const ExprNode, start: ExprId): ExprId {
    let cur = start;
    while (user := findUser(exprs, cur)) {
        if (user.raw < exprs.len && exprs[user.raw].tag == .TypeAssertion && exprs[user.raw].inner.eql(cur)) {
            cur = user;
        } else {
            break;
        }
    }
    return cur;
}

pub fn isObjectOfMember(exprs: []const ExprNode, value: ExprId): bool {
    if (user := findUser(exprs, value)) {
        if (user.raw < exprs.len && exprs[user.raw].tag == .Member) {
            return exprs[user.raw].object.eql(value);
        }
    }
    return false;
}

pub fn findCallOf(exprs: []const ExprNode, callee: ExprId): ExprId? {
    if (user := findUser(exprs, callee)) {
        if (user.raw < exprs.len && exprs[user.raw].tag == .Call && exprs[user.raw].callee.eql(callee)) {
            return user;
        }
    }
    return null;
}

pub fn isOnlyTested(exprs: []const ExprNode, stmts: []const StmtNode, start: ExprId): bool {
    let value = start;
    let steps: usize = 0;
    while (steps < 64 && value.raw < exprs.len) : (steps += 1) {
        switch (exprs[value.raw].parent) {
            .Stmt sid => {
                if (sid.raw >= stmts.len) return false;
                const stmt = stmts[sid.raw];
                return switch (stmt.tag) {
                    .ExprStmt => true,
                    .CondTest => stmt.test_expr.eql(value),
                    .Other => false,
                };
            },
            .Expr user => {
                if (!user.isSome() || user.raw >= exprs.len) return false;
                const node = exprs[user.raw];
                switch (node.tag) {
                    .UnaryTest, .BinaryEq => return true,
                    .BinaryAnd => {
                        if (node.left.eql(value)) return true;
                        value = user;
                    },
                    .Cond => {
                        if (node.test_expr.eql(value)) return true;
                        value = user;
                    },
                    .BinaryLogical, .TypeAssertion => {
                        value = user;
                    },
                    else => return false,
                }
            },
            else => return false,
        }
    }
    return false;
}

pub fn findModuleObject(
    exprs: []const ExprNode,
    names: []const ModuleObjectName,
    object: ExprId,
): StandsFor? {
    const clean = skipTypeAssertions(exprs, object);
    if (clean.raw >= exprs.len) return null;
    const node = exprs[clean.raw];
    if (!node.is_evaluated_ident || node.has_dynamic_lookup) return null;
    switch (node.binding) {
        .Symbol sym => {
            for (entry of names) {
                if (entry.symbol.eql(sym)) return entry.stands_for;
            }
            return null;
        },
        else => return null,
    }
}

pub fn findLoadedObjectUse(
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    var_decls: []const VarDeclNode,
    holders: []const HolderEntry,
    call: ExprId,
    returns_promise: bool,
): LoadedObjectUse {
    for (h of holders) {
        if (h.call.eql(call)) return LoadedObjectUse{ Held: h.symbol };
    }
    let value = findOutermostTypeAssertion(exprs, call);
    if (returns_promise) {
        if (user := findUser(exprs, value)) {
            if (user.raw < exprs.len && exprs[user.raw].tag == .Await) {
                value = findOutermostTypeAssertion(exprs, user);
            } else if (isOnlyTested(exprs, stmts, value)) {
                return LoadedObjectUse{ OnlyRead: {} };
            } else {
                return LoadedObjectUse{ Escapes: {} };
            }
        } else if (isOnlyTested(exprs, stmts, value)) {
            return LoadedObjectUse{ OnlyRead: {} };
        } else {
            return LoadedObjectUse{ Escapes: {} };
        }
    }
    if (isOnlyTested(exprs, stmts, value) || isObjectOfMember(exprs, value)) {
        return LoadedObjectUse{ OnlyRead: {} };
    }
    if (value.raw >= exprs.len) return LoadedObjectUse{ Escapes: {} };
    switch (exprs[value.raw].parent) {
        .VarInit decl_id => {
            if (decl_id.raw >= var_decls.len) return LoadedObjectUse{ Escapes: {} };
            const decl = var_decls[decl_id.raw];
            if (decl.only_named_props) return LoadedObjectUse{ OnlyRead: {} };
            if (sym := decl.holder_symbol) return LoadedObjectUse{ Held: sym };
            return LoadedObjectUse{ Escapes: {} };
        },
        else => return LoadedObjectUse{ Escapes: {} },
    }
}

pub fn findLoadsOfTestRunner(
    sites: []const ImportSite,
    is_runner_site: []const bool,
): LoadsState {
    let seen_any = false;
    let ns_count: usize = 0;
    let idx: usize = 0;
    while (idx < sites.len && idx < is_runner_site.len) : (idx += 1) {
        if (!is_runner_site[idx]) continue;
        seen_any = true;
        const site = sites[idx];
        switch (site.kind) {
            .Import => {
                if (site.has_namespace && site.namespace_symbol.isSome()) {
                    ns_count += 1;
                }
            },
            .ImportEquals => {
                if (site.is_export_flag) return LoadsState{ HandedOn: {} };
            },
            .ExportFrom, .ExportStar, .ImportCall, .ImportByTestRunner, .RequireByTestRunner => {
                return LoadsState{ HandedOn: {} };
            },
            else => {},
        }
    }
    if (!seen_any) return LoadsState{ Never: {} };
    return LoadsState{ InSight: ns_count };
}

pub fn showsUse(
    exprs: []const ExprNode,
    stmts: []const StmtNode,
    var_decls: []const VarDeclNode,
    mention: ExprId,
    builtin: BuiltinId,
): bool {
    let value = findOutermostTypeAssertion(exprs, mention);
    while (choice := findUser(exprs, value)) {
        if (choice.raw < exprs.len && exprs[choice.raw].tag == .Cond && !exprs[choice.raw].test_expr.eql(value)) {
            value = findOutermostTypeAssertion(exprs, choice);
        } else {
            break;
        }
    }
    if (isOnlyTested(exprs, stmts, value)) return true;
    if (isObjectOfMember(exprs, value)) {
        const opt_member = findUser(exprs, value);
        if (opt_member == null) return false;
        const member = opt_member.?;
        const read = findOutermostTypeAssertion(exprs, member);
        if (isOnlyTested(exprs, stmts, read)) return true;
        if (read.raw < exprs.len && exprs[read.raw].is_mock_site_callee) return true;
        if (member.raw < exprs.len) {
            if (found := exprs[member.raw].builtin) {
                return allowsMember(builtin, found, exprs[member.raw].member_name);
            }
            if (name := exprs[member.raw].member_name) {
                return leavesModulesAloneByName(name);
            }
        }
        return false;
    }
    if (call := findCallOf(exprs, value)) {
        if (!returnsTestRunnerObject(builtin)) return true;
        return showsUse(exprs, stmts, var_decls, call, testRunnerObject());
    }
    if (value.raw < exprs.len) {
        switch (exprs[value.raw].parent) {
            .VarInit decl_id => {
                if (decl_id.raw < var_decls.len) {
                    const decl = var_decls[decl_id.raw];
                    return !decl.is_export && decl.all_allowed_members;
                }
            },
            else => {},
        }
    }
    return false;
}

pub fn asksForOriginalBesideMock(
    sites: []const ImportSite,
    is_runner_site: []const bool,
    has_live_eval: bool,
): bool {
    for (site of sites) {
        if (site.is_dead) continue;
        switch (site.kind) {
            .ImportByTestRunner, .RequireByTestRunner => return true,
            .MockModule => {
                if (!site.is_plugin_module_call) {
                    if (site.arg_count != 2 || !site.factory_takes_nothing) return true;
                }
            },
            else => {},
        }
    }
    if (has_live_eval) return true;
    return switch (findLoadsOfTestRunner(sites, is_runner_site)) {
        .HandedOn => true,
        .Never, .InSight => false,
    };
}

pub fn noteWhatSpyMayReach(
    allocator: std.mem.Allocator,
    imports: *ReplacementImports,
    exprs: []const ExprNode,
    spies: []const SpyCall,
    hands_spy_on: bool,
    runs_tests: bool,
)! {
    if (!runs_tests) return;
    imports.spies_on_unknown_objects.is_any_name = hands_spy_on;
    if (spies.len == 0) return;
    let names = imports.collectModuleObjectNames(allocator)?;
    defer names.deinit();
    for (spy of spies) {
        if (spy.call.raw < exprs.len && exprs[spy.call.raw].is_dead) continue;
        const found = findModuleObject(exprs, names.items, spy.object);
        if (found == null) {
            if (name := spy.name) {
                imports.spies_on_unknown_objects.names.append(name)?;
            } else {
                imports.spies_on_unknown_objects.is_any_name = true;
            }
        } else {
            const obj = found.?;
            if (name := spy.name) {
                imports.replaced_names.append(ReplacedNameEntry{ module: obj.module(), name: name })?;
            } else {
                imports.namespaces_spied_on_whole.append(obj.module())?;
            }
        }
    }
}

pub fn testMembersLeavingModulesAloneAndMocks()! {
    std.testing.expectEqual(@as(usize, 30), MEMBERS_THAT_LEAVE_MODULES_ALONE.len)?;
    std.testing.expect(leavesModulesAloneByName("spyOn"))?;
    std.testing.expect(leavesModulesAloneByName("useFakeTimers"))?;
    std.testing.expect(!leavesModulesAloneByName("mock"))?;
    std.testing.expect(leadsToMocks(.BunTestNamespace))?;
    std.testing.expect(leadsToMocks(.BunJest))?;
    std.testing.expect(leadsToMocks(.MockModule))?;
    std.testing.expect(!leadsToMocks(.SetTimeout))?;
    std.testing.expect(allowsMember(.BunTestNamespace, .Other, null))?;
    std.testing.expect(allowsMember(.Other, .Other, "spyOn"))?;
    std.testing.expect(!allowsMember(.Other, .Other, "unknownMethod"))?;
}

pub fn testIsOnlyTestedAndLoadedObjectUse()! {
    const stmts: [2]StmtNode = [
        StmtNode{ tag: .ExprStmt },
        StmtNode{ tag: .CondTest, test_expr: ExprId{ raw: 0 } },
    ];
    const exprs: [3]ExprNode = [
        ExprNode{ tag: .Call, parent: ParentNode{ Stmt: StmtId{ raw: 1 } } },
        ExprNode{ tag: .Call, parent: ParentNode{ Expr: ExprId{ raw: 2 } } },
        ExprNode{ tag: .UnaryTest, parent: ParentNode{ Stmt: StmtId{ raw: 0 } } },
    ];
    const decls: [0]VarDeclNode = undefined;
    const holders: [0]HolderEntry = undefined;
    std.testing.expect(isOnlyTested(exprs[0..], stmts[0..], ExprId{ raw: 0 }))?;
    std.testing.expect(isOnlyTested(exprs[0..], stmts[0..], ExprId{ raw: 1 }))?;
    const use_kind = findLoadedObjectUse(exprs[0..], stmts[0..], decls[0..0], holders[0..0], ExprId{ raw: 0 }, false);
    switch (use_kind) {
        .OnlyRead => {},
        else => return error.ExpectedOnlyRead,
    }
}

pub fn testNoteWhatSpyMayReachAndMockEveryModule()! {
    let imports = ReplacementImports.init(std.testing.allocator);
    const mod_ref = ModuleRef{ File: FileId{ raw: 1 } };
    imports.bindings.append(NamedBinding{
        symbol: SymbolId{ raw: 7 },
        binding: PendingBinding{ Namespace: mod_ref },
        visible_to_eval: false,
    })?;
    const exprs: [2]ExprNode = [
        ExprNode{ tag: .Call, parent: ParentNode{ None: {} } },
        ExprNode{
            tag: .Ident,
            parent: ParentNode{ Expr: ExprId{ raw: 0 } },
            binding: BindingKind{ Symbol: SymbolId{ raw: 7 } },
            is_evaluated_ident: true,
        },
    ];
    const spies: [1]SpyCall = [
        SpyCall{ call: ExprId{ raw: 0 }, object: ExprId{ raw: 1 }, name: AtomId{ raw: 42 } },
    ];
    noteWhatSpyMayReach(std.testing.allocator, &imports, exprs[0..], spies[0..], false, true)?;
    std.testing.expectEqual(@as(usize, 1), imports.replaced_names.items.len)?;
    std.testing.expectEqual(@as(u32, 42), imports.replaced_names.items[0].name.raw)?;

    const compiled: [2]FileId = [FileId{ raw: 1 }, FileId{ raw: 2 }];
    imports.mockEveryModule(compiled[0..])?;
    imports.mockEveryModule(compiled[0..])?;
    std.testing.expect(imports.mocks_any_module)?;
    std.testing.expectEqual(@as(usize, 2), imports.mocked_modules.items.len)?;
}

pub fn testAsksForOriginalBesideMock()! {
    const sites: [2]ImportSite = [
        ImportSite{
            kind: .MockModule,
            call: ExprId{ raw: 0 },
            stmt: StmtId{ raw: 0 },
            is_dead: false,
            is_export_flag: false,
            has_namespace: false,
            namespace_symbol: SymbolId{ raw: 0xFFFF_FFFF },
            is_plugin_module_call: false,
            arg_count: 2,
            factory_takes_nothing: true,
        },
        ImportSite{
            kind: .Import,
            call: ExprId{ raw: 1 },
            stmt: StmtId{ raw: 1 },
            is_dead: false,
            is_export_flag: false,
            has_namespace: true,
            namespace_symbol: SymbolId{ raw: 3 },
            is_plugin_module_call: false,
            arg_count: 0,
            factory_takes_nothing: false,
        },
    ];
    const is_runner: [2]bool = [false, true];
    std.testing.expect(!asksForOriginalBesideMock(sites[0..], is_runner[0..], false))?;
    std.testing.expect(asksForOriginalBesideMock(sites[0..], is_runner[0..], true))?;
}
