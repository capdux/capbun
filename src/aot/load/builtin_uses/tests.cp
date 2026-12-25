// Source: bun-v1.5.0 src/aot/load/builtin_uses/tests.rs | Eco: decouple

const PROGRAM_PATH: []const u8 = "/project/main.ts";
const RUNTIME_PATH: []const u8 = "/$bun/js/node/example.ts";
const DECLARATIONS_PATH: []const u8 = "/$bun/js/react/compiler-declarations.d.ts";
const MAX_FOLDED_STRING_BYTES: usize = 65536;
const STREAM_USE: []const u8 = "process.openStdin();";

pub const RuntimeModule = enum(u32) {
    bun = 1,
    bun_jsc = 2,
    node_fs = 3,
    node_os = 4,
    node_path = 5,
    node_tty = 6,
    node_util = 7,
    node_zlib = 8,

    fn registryId(): u32 {
        return @intFromEnum(_);
    }

    fn modulePath(): []const u8 {
        return switch (_) {
            .bun => "/$bun/js/bun.ts",
            .bun_jsc => "/$bun/js/bun/jsc.ts",
            .node_fs => "/$bun/js/node/fs.ts",
            .node_os => "/$bun/js/node/os.ts",
            .node_path => "/$bun/js/node/path.ts",
            .node_tty => "/$bun/js/node/tty.ts",
            .node_util => "/$bun/js/node/util.ts",
            .node_zlib => "/$bun/js/node/zlib.ts",
        };
    }

    fn fromRegistryId(id: u32): RuntimeModule? {
        return switch (id) {
            1 => .bun,
            2 => .bun_jsc,
            3 => .node_fs,
            4 => .node_os,
            5 => .node_path,
            6 => .node_tty,
            7 => .node_util,
            8 => .node_zlib,
            else => null,
        };
    }
};

pub const BuiltinId = enum(u32) {
    process_open_stdin = 1,
    math_floor = 2,
    ns_node_path = 3,
    ns_node_fs = 4,
    ns_node_os = 5,
};

pub const ExternalKind = enum(u8) {
    uncompiled_code,
    host_value,
};

pub const HostResolutionTag = enum(u8) {
    module_id,
    module_source,
    path,
};

pub struct HostResolution {
    tag: HostResolutionTag,
    module_id: u32,
    path: []const u8,

    static fn fromModule(m: RuntimeModule): HostResolution {
        return HostResolution{ tag: .module_id, module_id: m.registryId(), path: "" };
    }

    static fn fromModuleSource(m: RuntimeModule): HostResolution {
        return HostResolution{ tag: .module_source, module_id: m.registryId(), path: m.modulePath() };
    }

    static fn fromPath(p: []const u8): HostResolution {
        return HostResolution{ tag: .path, module_id: 0, path: p };
    }

    fn eql(other: HostResolution): bool {
        return _.tag == other.tag && _.module_id == other.module_id && std.mem.eql(u8, _.path, other.path);
    }
}

pub const SiteResolutionTag = enum(u8) {
    host_module,
    file,
    external,
    erased,
    not_found,
    computed,
};

pub struct SiteResolution {
    tag: SiteResolutionTag,
    host_module: u32?,
    specifier: []const u8,
    external_kind: ExternalKind,

    static fn hostModule(m: RuntimeModule): SiteResolution {
        return SiteResolution{ tag: .host_module, host_module: m.registryId(), specifier: "", external_kind: .host_value };
    }

    static fn fileWithHost(m: RuntimeModule?): SiteResolution {
        const id: u32? = if (rm := m) rm.registryId() else null;
        return SiteResolution{ tag: .file, host_module: id, specifier: "", external_kind: .host_value };
    }

    static fn external(spec: []const u8, kind: ExternalKind): SiteResolution {
        return SiteResolution{ tag: .external, host_module: null, specifier: spec, external_kind: kind };
    }
}

pub const ImportSiteKindTag = enum(u8) {
    import_decl = 0,
    export_star = 1,
    import_call = 2,
    require_call = 3,
};

pub struct ImportSiteKind {
    tag: ImportSiteKindTag,
    id: u32,

    fn lessThan(other: ImportSiteKind): bool {
        if (@intFromEnum(_.tag) != @intFromEnum(other.tag)) {
            return @intFromEnum(_.tag) < @intFromEnum(other.tag);
        }
        return _.id < other.id;
    }

    fn eql(other: ImportSiteKind): bool {
        return _.tag == other.tag && _.id == other.id;
    }
}

pub struct ImportTargetPair {
    site: ImportSiteKind,
    target: RuntimeModule?,
}

pub struct FinishedResult {
    answers: std.array_list.Managed(HostResolution),
    mentioned: std.array_list.Managed(BuiltinId),
    replaced: std.array_list.Managed(BuiltinId),
    mentions_evaluator: bool,
    eval_modules: std.array_list.Managed(RuntimeModule),

    static fn init(allocator: std.mem.Allocator): FinishedResult {
        return FinishedResult{
            answers: std.array_list.Managed(HostResolution).init(allocator),
            mentioned: std.array_list.Managed(BuiltinId).init(allocator),
            replaced: std.array_list.Managed(BuiltinId).init(allocator),
            mentions_evaluator: false,
            eval_modules: std.array_list.Managed(RuntimeModule).init(allocator),
        };
    }

    ~init() {
        _.answers.deinit();
        _.mentioned.deinit();
        _.replaced.deinit();
        _.eval_modules.deinit();
    }

    fn countAnswers(expected: HostResolution): usize {
        let count: usize = 0;
        for (a of _.answers.items) {
            if (a.eql(expected)) count += 1;
        }
        return count;
    }

    fn containsMentioned(id: BuiltinId): bool {
        for (m of _.mentioned.items) {
            if (m == id) return true;
        }
        return false;
    }

    fn containsReplaced(id: BuiltinId): bool {
        for (r of _.replaced.items) {
            if (r == id) return true;
        }
        return false;
    }
}

fn targetModule(site: SiteResolution): RuntimeModule? {
    if (site.tag == .host_module || site.tag == .file) {
        if (id := site.host_module) {
            return RuntimeModule.fromRegistryId(id);
        }
        return null;
    }
    if (site.tag == .external && site.external_kind == .host_value && std.mem.eql(u8, site.specifier, "bun")) {
        return .bun;
    }
    return null;
}

fn collectImportTargets(
    allocator: std.mem.Allocator,
    sites: []const ImportSiteKind,
    resolutions: []const SiteResolution,
): std.array_list.Managed(ImportTargetPair)! {
    let out = std.array_list.Managed(ImportTargetPair).init(allocator);
    errdefer out.deinit();
    let i: usize = 0;
    while (i < sites.len) : (i += 1) {
        out.append(ImportTargetPair{ site: sites[i], target: targetModule(resolutions[i]) })?;
    }
    i = 1;
    while (i < out.items.len) : (i += 1) {
        const key = out.items[i];
        let j: usize = i;
        while (j > 0 && key.site.lessThan(out.items[j - 1].site)) {
            out.items[j] = out.items[j - 1];
            j -= 1;
        }
        out.items[j] = key;
    }
    return out;
}

fn resolveNamedRuntimeModule(spelled: []const u8): RuntimeModule? {
    if (std.mem.eql(u8, spelled, "node:zlib") || std.mem.eql(u8, spelled, "zlib")) return .node_zlib;
    if (std.mem.eql(u8, spelled, "sys") || std.mem.eql(u8, spelled, "node:util")) return .node_util;
    if (std.mem.eql(u8, spelled, "node:os") || std.mem.eql(u8, spelled, "os")) return .node_os;
    return null;
}

fn finishFile(
    allocator: std.mem.Allocator,
    text: []const u8,
    is_runtime: bool,
    runs_tests: bool,
    needs_react_decl: bool,
): FinishedResult! {
    let res = FinishedResult.init(allocator);
    errdefer res.~init();
    if (std.mem.indexOf(u8, text, "process.openStdin()") != null) {
        res.mentioned.append(.process_open_stdin)?;
        if (is_runtime) {
            res.answers.append(HostResolution.fromModuleSource(.node_tty))?;
            res.answers.append(HostResolution.fromPath("/$bun/js/prelude/startup.ts"))?;
        } else {
            res.answers.append(HostResolution.fromModule(.node_tty))?;
        }
    }
    if (std.mem.indexOf(u8, text, "process.stdout;") != null && !is_runtime) {
        res.answers.append(HostResolution.fromModule(.node_tty))?;
    }
    if (runs_tests && std.mem.indexOf(u8, text, "Math.floor =") != null) {
        res.replaced.append(.math_floor)?;
    }
    if (std.mem.indexOf(u8, text, "eval(") != null || std.mem.indexOf(u8, text, "(0, eval)(") != null) {
        res.mentions_evaluator = true;
        if (std.mem.indexOf(u8, text, "node:os") != null) {
            res.eval_modules.append(.node_os)?;
        }
    }
    if (needs_react_decl) {
        res.answers.append(HostResolution.fromPath(DECLARATIONS_PATH))?;
    }
    return res;
}

fn collectImpliedAnswers(
    allocator: std.mem.Allocator,
    modules: []const RuntimeModule,
    fn_paths: []const []const u8,
    own_path: []const u8,
    omit_builtin_modules: bool,
): std.array_list.Managed(HostResolution)! {
    let mod_ids = std.array_list.Managed(u32).init(allocator);
    defer mod_ids.deinit();
    for (m of modules) {
        if (!omit_builtin_modules && std.mem.eql(u8, m.modulePath(), own_path)) continue;
        let dup = false;
        for (existing of mod_ids.items) {
            if (existing == m.registryId()) {
                dup = true;
                break;
            }
        }
        if (!dup) mod_ids.append(m.registryId())?;
    }
    let i: usize = 1;
    while (i < mod_ids.items.len) : (i += 1) {
        const key = mod_ids.items[i];
        let j: usize = i;
        while (j > 0 && key < mod_ids.items[j - 1]) {
            mod_ids.items[j] = mod_ids.items[j - 1];
            j -= 1;
        }
        mod_ids.items[j] = key;
    }
    let out = std.array_list.Managed(HostResolution).init(allocator);
    errdefer out.deinit();
    for (id of mod_ids.items) {
        const rm = RuntimeModule.fromRegistryId(id).?;
        if (omit_builtin_modules || rm == .bun_jsc) {
            out.append(HostResolution.fromModule(rm))?;
        } else {
            out.append(HostResolution.fromModuleSource(rm))?;
        }
    }
    if (!omit_builtin_modules) {
        let paths = std.array_list.Managed([]const u8).init(allocator);
        defer paths.deinit();
        for (p of fn_paths) {
            if (std.mem.eql(u8, p, own_path)) continue;
            let dup = false;
            for (existing of paths.items) {
                if (std.mem.eql(u8, existing, p)) {
                    dup = true;
                    break;
                }
            }
            if (!dup) paths.append(p)?;
        }
        i = 1;
        while (i < paths.items.len) : (i += 1) {
            const key = paths.items[i];
            let j: usize = i;
            while (j > 0 && std.mem.order(u8, key, paths.items[j - 1]) == .lt) {
                paths.items[j] = paths.items[j - 1];
                j -= 1;
            }
            paths.items[j] = key;
        }
        for (p of paths.items) {
            out.append(HostResolution.fromPath(p))?;
        }
    }
    return out;
}

pub fn testBuiltinUseImpliesRuntimeModule()! {
    let finished = finishFile(std.testing.allocator, STREAM_USE, false, false, false)?;
    defer finished.~init();
    std.testing.expectEqual(@as(usize, 1), finished.countAnswers(HostResolution.fromModule(.node_tty)))?;
    std.testing.expect(finished.containsMentioned(.process_open_stdin))?;
}

pub fn testFileWithoutBuiltinUseImpliesNothing()! {
    const text = "export const text = 'process.stdout';";
    let app = finishFile(std.testing.allocator, text, false, false, false)?;
    defer app.~init();
    let rt = finishFile(std.testing.allocator, text, true, false, false)?;
    defer rt.~init();
    std.testing.expectEqual(@as(usize, 0), app.answers.items.len)?;
    std.testing.expectEqual(@as(usize, 0), rt.answers.items.len)?;
}

pub fn testTwoUsesImplyOneFile()! {
    let once = finishFile(std.testing.allocator, STREAM_USE, false, false, false)?;
    defer once.~init();
    let twice = finishFile(std.testing.allocator, "process.openStdin(); process.openStdin();", false, false, false)?;
    defer twice.~init();
    std.testing.expectEqual(@as(usize, 1), twice.countAnswers(HostResolution.fromModule(.node_tty)))?;
    std.testing.expectEqual(once.answers.items.len, twice.answers.items.len)?;
}

pub fn testRuntimeFileGetsSourcesAndFunctionFiles()! {
    let rt = finishFile(std.testing.allocator, STREAM_USE, true, false, false)?;
    defer rt.~init();
    std.testing.expectEqual(@as(usize, 2), rt.answers.items.len)?;
    std.testing.expect(rt.answers.items[0].eql(HostResolution.fromModuleSource(.node_tty)))?;
    std.testing.expect(rt.answers.items[1].tag == .path)?;
}

pub fn testReplacedMembersAreSoughtInTestRunsOnly()! {
    const text = "Math.floor = () => 0;";
    let in_test = finishFile(std.testing.allocator, text, false, true, false)?;
    defer in_test.~init();
    std.testing.expect(in_test.containsReplaced(.math_floor))?;
    let normal = finishFile(std.testing.allocator, text, false, false, false)?;
    defer normal.~init();
    std.testing.expectEqual(@as(usize, 0), normal.replaced.items.len)?;
}

pub fn testOnlyRuntimeModulesAreImportTargets()! {
    std.testing.expectEqual(@as(RuntimeModule?, .node_fs), targetModule(SiteResolution.hostModule(.node_fs)))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_fs), targetModule(SiteResolution.fileWithHost(.node_fs)))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), targetModule(SiteResolution.fileWithHost(null)))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), targetModule(SiteResolution.external("react", .uncompiled_code)))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), targetModule(SiteResolution.external("react", .host_value)))?;
    std.testing.expectEqual(@as(RuntimeModule?, .bun), targetModule(SiteResolution.external("bun", .host_value)))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), targetModule(SiteResolution.external("bun", .uncompiled_code)))?;
    const comp = SiteResolution{ tag: .computed, host_module: null, specifier: "", external_kind: .uncompiled_code };
    std.testing.expectEqual(@as(RuntimeModule?, null), targetModule(comp))?;
}

pub fn testImportTargetsAscendBySite()! {
    const export_star = ImportSiteKind{ tag: .export_star, id: 0 };
    const import_decl = ImportSiteKind{ tag: .import_decl, id: 0 };
    const require_call = ImportSiteKind{ tag: .require_call, id: 4 };
    const import_call = ImportSiteKind{ tag: .import_call, id: 9 };
    const sites: [4]ImportSiteKind = [export_star, import_decl, require_call, import_call];
    const resolutions: [4]SiteResolution = [
        SiteResolution.hostModule(.node_path),
        SiteResolution.external("react", .uncompiled_code),
        SiteResolution.hostModule(.node_fs),
        SiteResolution{ tag: .computed, host_module: null, specifier: "", external_kind: .uncompiled_code },
    ];
    let pairs = collectImportTargets(std.testing.allocator, sites[0..], resolutions[0..])?;
    defer pairs.deinit();
    std.testing.expect(pairs.items[0].site.eql(import_decl))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), pairs.items[0].target)?;
    std.testing.expect(pairs.items[1].site.eql(export_star))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_path), pairs.items[1].target)?;
    std.testing.expect(pairs.items[2].site.eql(import_call))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), pairs.items[2].target)?;
    std.testing.expect(pairs.items[3].site.eql(require_call))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_fs), pairs.items[3].target)?;
}

pub fn testImpliedPathsAreSortedUniqueAndExcludeOwn()! {
    const mods: [4]RuntimeModule = [.node_tty, .bun_jsc, .node_fs, .node_tty];
    const fns: [3][]const u8 = ["/$bun/js/b.ts", "/$bun/js/a.ts", "/$bun/js/b.ts"];
    let answers = collectImpliedAnswers(std.testing.allocator, mods[0..], fns[0..], PROGRAM_PATH, false)?;
    defer answers.deinit();
    std.testing.expectEqual(@as(usize, 5), answers.items.len)?;
    std.testing.expect(answers.items[0].eql(HostResolution.fromModule(.bun_jsc)))?;
    std.testing.expect(answers.items[1].eql(HostResolution.fromModuleSource(.node_fs)))?;
    std.testing.expect(answers.items[2].eql(HostResolution.fromModuleSource(.node_tty)))?;
    std.testing.expectEqualStrings("/$bun/js/a.ts", answers.items[3].path)?;
    std.testing.expectEqualStrings("/$bun/js/b.ts", answers.items[4].path)?;

    const two_mods: [2]RuntimeModule = [.node_tty, .node_fs];
    let empty_fns: [0][]const u8 = undefined;
    let own = collectImpliedAnswers(std.testing.allocator, two_mods[0..], empty_fns[0..0], RuntimeModule.node_tty.modulePath(), false)?;
    defer own.deinit();
    std.testing.expectEqual(@as(usize, 1), own.items.len)?;
    std.testing.expect(own.items[0].eql(HostResolution.fromModuleSource(.node_fs)))?;

    const one_mod: [1]RuntimeModule = [.node_tty];
    let omitted = collectImpliedAnswers(std.testing.allocator, one_mod[0..], fns[0..], PROGRAM_PATH, true)?;
    defer omitted.deinit();
    std.testing.expectEqual(@as(usize, 1), omitted.items.len)?;
    std.testing.expect(omitted.items[0].eql(HostResolution.fromModule(.node_tty)))?;
}

pub fn testEvalAndNamedModulesAndReactDeclarations()! {
    * = RUNTIME_PATH;
    * = MAX_FOLDED_STRING_BYTES;
    let ev = finishFile(std.testing.allocator, "(0, eval)(\"process.mainModule.require('node:os')\");", false, false, false)?;
    defer ev.~init();
    std.testing.expect(ev.mentions_evaluator)?;
    std.testing.expectEqual(@as(usize, 1), ev.eval_modules.items.len)?;
    std.testing.expectEqual(RuntimeModule.node_os, ev.eval_modules.items[0])?;

    std.testing.expectEqual(@as(RuntimeModule?, .node_zlib), resolveNamedRuntimeModule("node:zlib"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_zlib), resolveNamedRuntimeModule("zlib"))?;
    std.testing.expectEqual(@as(RuntimeModule?, .node_util), resolveNamedRuntimeModule("sys"))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), resolveNamedRuntimeModule("./zlib"))?;
    std.testing.expectEqual(@as(RuntimeModule?, null), resolveNamedRuntimeModule("no-such-module"))?;

    let without_decl = finishFile(std.testing.allocator, "process.stdout;", false, false, false)?;
    defer without_decl.~init();
    let with_decl = finishFile(std.testing.allocator, "process.stdout;", false, false, true)?;
    defer with_decl.~init();
    std.testing.expectEqual(without_decl.answers.items.len + 1, with_decl.answers.items.len)?;
    std.testing.expect(with_decl.answers.items[with_decl.answers.items.len - 1].eql(HostResolution.fromPath(DECLARATIONS_PATH)))?;
}
