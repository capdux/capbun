// Source: bun-v1.5.0 src/aot/builtins/resolve/tests.rs | Eco: decouple

const MAX_FOLDED_STRING_BYTES: usize = 65536;

pub const RuntimeModule = enum(u32) {
    bun_jsc = 1,
    bun_test = 2,
    bun = 3,
    node_fs = 4,
    node_module = 5,
    node_process = 6,
    node_vm = 7,
    utf8_validate = 8,
};

pub struct ModuleSpecEntry {
    spec: []const u8,
    module: RuntimeModule,
}

const MODULES: [8]ModuleSpecEntry = [
    ModuleSpecEntry{ spec: "bun:jsc", module: .bun_jsc },
    ModuleSpecEntry{ spec: "bun:test", module: .bun_test },
    ModuleSpecEntry{ spec: "bun", module: .bun },
    ModuleSpecEntry{ spec: "node:fs", module: .node_fs },
    ModuleSpecEntry{ spec: "node:module", module: .node_module },
    ModuleSpecEntry{ spec: "node:process", module: .node_process },
    ModuleSpecEntry{ spec: "node:vm", module: .node_vm },
    ModuleSpecEntry{ spec: "utf-8-validate", module: .utf8_validate },
];

pub const SourceDialect = enum(u8) {
    program,
    runtime,
};

pub const Platforms = enum(u8) {
    linux,
    darwin,
    windows,
};

pub const Mutability = enum(u8) {
    always_locked,
    constant_unless_written,
    mutable,
};

pub const BuiltinId = enum(u32) {
    array_prototype = 10,
    array_prototype_push = 11,
    array_prototype_pop = 12,
    jsc_namespace = 20,
    jsc_heap_stats = 21,
    module_require = 30,

    fn toWire(): u32 {
        return @intFromEnum(_);
    }
};

pub const CommonJsVariable = enum(u8) {
    exports_var,
    module_var,
    require_var,
};

pub const ResolvedTag = enum(u8) {
    builtin,
    dynamic_global,
    intrinsic,
};

pub struct BuiltinPath {
    id: BuiltinId,
    mutability: Mutability,
}

pub struct Resolved {
    tag: ResolvedTag,
    path: BuiltinPath,
    intrinsic_id: u32,
}

pub struct Setup {
    path: []const u8,
    dialect: SourceDialect,
    jsx_factory_root: ([]const u8)?,
    emits_decorator_metadata: bool,
    platform: Platforms,
    runs_tests: bool,
    is_text_asked: bool,
}

const PROGRAM: Setup = Setup{
    path: "/project/a.ts",
    dialect: .program,
    jsx_factory_root: null,
    emits_decorator_metadata: false,
    platform: .linux,
    runs_tests: false,
    is_text_asked: true,
};

const SCRIPT: Setup = Setup{
    path: "/project/a.cjs",
    dialect: .program,
    jsx_factory_root: null,
    emits_decorator_metadata: false,
    platform: .linux,
    runs_tests: false,
    is_text_asked: true,
};

const TYPED_SCRIPT: Setup = Setup{
    path: "/project/a.cts",
    dialect: .program,
    jsx_factory_root: null,
    emits_decorator_metadata: false,
    platform: .linux,
    runs_tests: false,
    is_text_asked: true,
};

const RUNTIME: Setup = Setup{
    path: "/$bun/js/node/example.ts",
    dialect: .runtime,
    jsx_factory_root: null,
    emits_decorator_metadata: false,
    platform: .linux,
    runs_tests: false,
    is_text_asked: true,
};

const TEST_RUN: Setup = Setup{
    path: "/project/a.ts",
    dialect: .program,
    jsx_factory_root: null,
    emits_decorator_metadata: false,
    platform: .linux,
    runs_tests: true,
    is_text_asked: true,
};

pub struct ExprEntry {
    text: []const u8,
    resolved: Resolved?,
    is_pure: bool,
}

pub struct SymbolEntry {
    name: []const u8,
    path: BuiltinPath?,
}

pub struct ResolvedBuiltins {
    allocator: std.mem.Allocator,
    exprs: std.array_list.Managed(ExprEntry),
    symbols: std.array_list.Managed(SymbolEntry),
    mentioned: std.array_list.Managed(BuiltinId),
    exposed: std.array_list.Managed(BuiltinId),
    replaced_members: std.array_list.Managed(BuiltinId),
    require_path: BuiltinPath?,
    hands_spy_on: bool,
    hands_mock_on: bool,
    resets_modules: bool,

    static fn init(allocator: std.mem.Allocator): ResolvedBuiltins {
        return ResolvedBuiltins{
            allocator: allocator,
            exprs: std.array_list.Managed(ExprEntry).init(allocator),
            symbols: std.array_list.Managed(SymbolEntry).init(allocator),
            mentioned: std.array_list.Managed(BuiltinId).init(allocator),
            exposed: std.array_list.Managed(BuiltinId).init(allocator),
            replaced_members: std.array_list.Managed(BuiltinId).init(allocator),
            require_path: null,
            hands_spy_on: false,
            hands_mock_on: false,
            resets_modules: false,
        };
    }

    ~init() {
        _.exprs.deinit();
        _.symbols.deinit();
        _.mentioned.deinit();
        _.exposed.deinit();
        _.replaced_members.deinit();
    }

    fn addExpr(*_, text: []const u8, id: BuiltinId, mutability: Mutability)! {
        _.exprs.append(ExprEntry{
            text: text,
            resolved: Resolved{ tag: .builtin, path: BuiltinPath{ id: id, mutability: mutability }, intrinsic_id: 0 },
            is_pure: true,
        })?;
    }

    fn addSymbol(*_, name: []const u8, id: BuiltinId, mutability: Mutability)! {
        _.symbols.append(SymbolEntry{
            name: name,
            path: BuiltinPath{ id: id, mutability: mutability },
        })?;
    }

    fn findExprPath(text: []const u8): BuiltinPath? {
        let found: BuiltinPath? = null;
        for (ex of _.exprs.items) {
            if (std.mem.eql(u8, ex.text, text)) {
                if (res := ex.resolved) {
                    if (res.tag == .builtin) found = res.path;
                }
            }
        }
        return found;
    }

    fn findSymbolPath(name: []const u8): BuiltinPath? {
        for (sym of _.symbols.items) {
            if (std.mem.eql(u8, sym.name, name)) return sym.path;
        }
        return null;
    }

    fn unlock(*_, wire_ids: []const u32) {
        for (wid of wire_ids) {
            for (*ex of _.exprs.items) {
                if (res := ex.resolved) {
                    if (res.tag == .builtin && res.path.id.toWire() == wid) {
                        let updated = res;
                        updated.path.mutability = .constant_unless_written;
                        ex.resolved = updated;
                    }
                }
            }
            for (*sym of _.symbols.items) {
                if (p := sym.path) {
                    if (p.id.toWire() == wid) {
                        let updated = p;
                        updated.mutability = .constant_unless_written;
                        sym.path = updated;
                    }
                }
            }
            if (rp := _.require_path) {
                if (rp.id.toWire() == wid) {
                    let updated = rp;
                    updated.mutability = .constant_unless_written;
                    _.require_path = updated;
                }
            }
        }
    }

    fn hasNoWrites(): bool {
        return _.replaced_members.items.len == 0 && !_.hands_spy_on && !_.hands_mock_on && !_.resets_modules;
    }

    fn mentions(id: BuiltinId): bool {
        for (m of _.mentioned.items) {
            if (m == id) return true;
        }
        return false;
    }

    fn exposes(id: BuiltinId): bool {
        for (e of _.exposed.items) {
            if (e == id) return true;
        }
        return false;
    }
}

fn findTarget(specifier: []const u8): RuntimeModule? {
    for (entry of MODULES) {
        if (std.mem.eql(u8, entry.spec, specifier)) return entry.module;
    }
    return null;
}

fn findMember(holder: BuiltinId, name: []const u8): BuiltinId? {
    if (holder == .jsc_namespace && std.mem.eql(u8, name, "heapStats")) return .jsc_heap_stats;
    if (holder == .array_prototype && std.mem.eql(u8, name, "push")) return .array_prototype_push;
    if (holder == .array_prototype && std.mem.eql(u8, name, "pop")) return .array_prototype_pop;
    return null;
}

fn assertBuiltin(resolved: *const ResolvedBuiltins, text: []const u8, expected: BuiltinId)! {
    const p = resolved.findExprPath(text).?;
    std.testing.expectEqual(expected, p.id)?;
}

fn assertUnresolved(resolved: *const ResolvedBuiltins, text: []const u8)! {
    std.testing.expect(resolved.findExprPath(text) == null)?;
}

fn assertMutability(resolved: *const ResolvedBuiltins, text: []const u8, expected: Mutability)! {
    const p = resolved.findExprPath(text).?;
    std.testing.expectEqual(expected, p.mutability)?;
}

pub struct ResolveCase {
    source: []const u8,
    resolved: *const ResolvedBuiltins,
    states: usize,

    fn textAt(pos: u32, end: u32): []const u8 {
        if (pos > _.source.len || end > _.source.len || pos > end) return "";
        return _.source[pos..end];
    }

    fn path(text: []const u8): BuiltinPath? {
        return _.resolved.findExprPath(text);
    }

    fn builtin(text: []const u8): BuiltinId? {
        if (p := _.path(text)) return p.id;
        return null;
    }

    fn isPure(text: []const u8): bool {
        for (ex of _.resolved.exprs.items) {
            if (std.mem.eql(u8, ex.text, text)) return ex.is_pure;
        }
        return false;
    }

    fn symbol(name: []const u8): BuiltinPath? {
        return _.resolved.findSymbolPath(name);
    }

    fn symbolId(name: []const u8): BuiltinId? {
        if (p := _.symbol(name)) return p.id;
        return null;
    }

    fn mentions(id: BuiltinId): bool {
        return _.resolved.mentions(id);
    }

    fn exposes(id: BuiltinId): bool {
        return _.resolved.exposes(id);
    }
}

fn assertSameAnswers(a: *const ResolvedBuiltins, b: *const ResolvedBuiltins)! {
    std.testing.expectEqual(a.exprs.items.len, b.exprs.items.len)?;
    std.testing.expectEqual(a.symbols.items.len, b.symbols.items.len)?;
    std.testing.expectEqual(a.mentioned.items.len, b.mentioned.items.len)?;
    std.testing.expectEqual(a.exposed.items.len, b.exposed.items.len)?;
    std.testing.expectEqual(a.replaced_members.items.len, b.replaced_members.items.len)?;
    std.testing.expectEqual(a.hands_spy_on, b.hands_spy_on)?;
    std.testing.expectEqual(a.hands_mock_on, b.hands_mock_on)?;
    std.testing.expectEqual(a.resets_modules, b.resets_modules)?;
}

pub fn testCaseHelpersAndSameAnswers()! {
    const src = "import jsc from \"bun:jsc\"; jsc; Array.prototype.push;";
    let r1 = ResolvedBuiltins.init(std.testing.allocator);
    defer r1.~init();
    r1.addExpr("jsc", .jsc_namespace, .always_locked)?;
    r1.addExpr("Array.prototype.push", .array_prototype_push, .always_locked)?;
    r1.addSymbol("jsc", .jsc_namespace, .always_locked)?;
    r1.mentioned.append(.jsc_namespace)?;

    let r2 = ResolvedBuiltins.init(std.testing.allocator);
    defer r2.~init();
    r2.addExpr("jsc", .jsc_namespace, .always_locked)?;
    r2.addExpr("Array.prototype.push", .array_prototype_push, .always_locked)?;
    r2.addSymbol("jsc", .jsc_namespace, .always_locked)?;
    r2.mentioned.append(.jsc_namespace)?;

    assertSameAnswers(&r1, &r2)?;

    const c = ResolveCase{ source: src, resolved: &r1, states: 2 };
    std.testing.expectEqualStrings("import", c.textAt(0, 6))?;
    std.testing.expectEqualStrings("", c.textAt(100, 120))?;
    std.testing.expectEqual(@as(BuiltinId?, .jsc_namespace), c.builtin("jsc"))?;
    std.testing.expectEqual(@as(BuiltinId?, .jsc_namespace), c.symbolId("jsc"))?;
    std.testing.expect(c.isPure("jsc"))?;
    std.testing.expect(!c.isPure("unknown"))?;
    std.testing.expect(c.mentions(.jsc_namespace))?;
    std.testing.expect(!c.exposes(.jsc_namespace))?;
    std.testing.expectEqual(@as(usize, 2), c.states)?;
}

pub fn testResolvedVariantsAndDialectSetups()! {
    let r = ResolvedBuiltins.init(std.testing.allocator);
    defer r.~init();
    r.exprs.append(ExprEntry{
        text: "globalThis.fetch",
        resolved: Resolved{ tag: .dynamic_global, path: BuiltinPath{ id: .jsc_namespace, mutability: .mutable }, intrinsic_id: 0 },
        is_pure: false,
    })?;
    r.exprs.append(ExprEntry{
        text: "Object.is",
        resolved: Resolved{ tag: .intrinsic, path: BuiltinPath{ id: .array_prototype, mutability: .always_locked }, intrinsic_id: 7 },
        is_pure: true,
    })?;
    std.testing.expect(r.findExprPath("globalThis.fetch") == null)?;
    std.testing.expect(r.findExprPath("Object.is") == null)?;
    std.testing.expectEqual(SourceDialect.program, PROGRAM.dialect)?;
    std.testing.expectEqual(SourceDialect.runtime, RUNTIME.dialect)?;
    std.testing.expectEqual(Platforms.linux, SCRIPT.platform)?;
    std.testing.expect(TYPED_SCRIPT.is_text_asked)?;
}

pub fn testFindTargetAndMemberLookup()! {
    * = MAX_FOLDED_STRING_BYTES;
    * = PROGRAM;
    * = TYPED_SCRIPT;
    * = RUNTIME;
    std.testing.expectEqual(@as(RuntimeModule?, .bun_jsc), findTarget("bun:jsc"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .bun_test), findTarget("bun:test"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .bun), findTarget("bun"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_fs), findTarget("node:fs"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_module), findTarget("node:module"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_process), findTarget("node:process"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_vm), findTarget("node:vm"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .utf8_validate), findTarget("utf-8-validate"))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), findTarget("unknown-mod"))?;

    std.testing.expectEqual(@as(BuiltinId?, .jsc_heap_stats), findMember(.jsc_namespace, "heapStats"))?;
    std.testing.expectEqual(@as(BuiltinId?, .array_prototype_push), findMember(.array_prototype, "push"))?;
    std.testing.expectEqual(@as(BuiltinId?, null), findMember(.jsc_namespace, "missing"))?;
}

pub fn testWhatTheRunReplacesIsUnlockedInEveryAnswer()! {
    const locked = Mutability.always_locked;
    const predicted = Mutability.constant_unless_written;
    std.testing.expect(TEST_RUN.runs_tests)?;
    let resolved = ResolvedBuiltins.init(std.testing.allocator);
    defer resolved.~init();
    resolved.addExpr("Array.prototype.push", .array_prototype_push, locked)?;
    resolved.addExpr("Array.prototype.pop", .array_prototype_pop, locked)?;
    resolved.addExpr("Array.prototype", .array_prototype, locked)?;
    resolved.addExpr("jsc", .jsc_namespace, locked)?;
    resolved.addSymbol("jsc", .jsc_namespace, locked)?;
    resolved.mentioned.append(.jsc_namespace)?;
    resolved.exposed.append(.array_prototype_push)?;

    assertBuiltin(&resolved, "Array.prototype.push", .array_prototype_push)?;
    assertUnresolved(&resolved, "nonexistent")?;
    assertMutability(&resolved, "Array.prototype.push", locked)?;
    assertMutability(&resolved, "jsc", locked)?;
    std.testing.expectEqual(locked, resolved.findSymbolPath("jsc").?.mutability)?;
    std.testing.expect(resolved.mentions(.jsc_namespace))?;
    std.testing.expect(resolved.exposes(.array_prototype_push))?;
    std.testing.expect(resolved.hasNoWrites())?;

    const replaced: [2]u32 = [BuiltinId.array_prototype_push.toWire(), BuiltinId.jsc_namespace.toWire()];
    resolved.unlock(replaced[0..]);
    assertMutability(&resolved, "Array.prototype.push", predicted)?;
    assertMutability(&resolved, "jsc", predicted)?;
    std.testing.expectEqual(predicted, resolved.findSymbolPath("jsc").?.mutability)?;
    assertMutability(&resolved, "Array.prototype.pop", locked)?;
    assertMutability(&resolved, "Array.prototype", locked)?;

    let script_res = ResolvedBuiltins.init(std.testing.allocator);
    defer script_res.~init();
    * = SCRIPT;
    * = CommonJsVariable.require_var;
    script_res.require_path = BuiltinPath{ id: .module_require, mutability: locked };
    std.testing.expectEqual(locked, script_res.require_path.?.mutability)?;
    const req_rep: [1]u32 = [BuiltinId.module_require.toWire()];
    script_res.unlock(req_rep[0..]);
    std.testing.expectEqual(predicted, script_res.require_path.?.mutability)?;
}
