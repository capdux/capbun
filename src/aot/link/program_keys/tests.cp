// Source: bun-v1.5.0 src/aot/link/program_keys/tests.rs | Eco: decouple

pub enum ProjectId: u8 {
    Application = 0,
    Runtime = 1,
}

pub enum RuntimeModule: u8 {
    NodeBuffer = 0,
    NodePath = 1,
}

pub struct ProgramFile {
    project: ProjectId,
    file: u32,

    fn cmp(other: ProgramFile): std.math.Order {
        const p_ord = std.math.order(@intFromEnum(_.project), @intFromEnum(other.project));
        if (p_ord != .eq) return p_ord;
        return std.math.order(_.file, other.file);
    }

    fn eql(other: ProgramFile): bool {
        return _.project == other.project && _.file == other.file;
    }
}

pub enum ProgramModuleKind: u8 {
    File = 0,
    Inner = 1,
    Facade = 2,
    Check = 3,
    Runtime = 4,
    External = 5,
}

pub struct ProgramModule {
    kind: ProgramModuleKind,
    file: ProgramFile,
    callback: u32,
    runtime_mod: RuntimeModule,
    specifier: []const u8,

    static fn ofFile(project: ProjectId, file_id: u32): ProgramModule {
        return ProgramModule{
            kind: .File,
            file: ProgramFile{ project: project, file: file_id },
            callback: 0,
            runtime_mod: .NodeBuffer,
            specifier: "",
        };
    }

    static fn ofInner(project: ProjectId, file_id: u32, callback: u32): ProgramModule {
        return ProgramModule{
            kind: .Inner,
            file: ProgramFile{ project: project, file: file_id },
            callback: callback,
            runtime_mod: .NodeBuffer,
            specifier: "",
        };
    }

    static fn ofFacade(project: ProjectId, file_id: u32): ProgramModule {
        return ProgramModule{
            kind: .Facade,
            file: ProgramFile{ project: project, file: file_id },
            callback: 0,
            runtime_mod: .NodeBuffer,
            specifier: "",
        };
    }

    static fn ofCheck(project: ProjectId, file_id: u32): ProgramModule {
        return ProgramModule{
            kind: .Check,
            file: ProgramFile{ project: project, file: file_id },
            callback: 0,
            runtime_mod: .NodeBuffer,
            specifier: "",
        };
    }

    static fn ofRuntime(rm: RuntimeModule): ProgramModule {
        return ProgramModule{
            kind: .Runtime,
            file: ProgramFile{ project: .Runtime, file: 0 },
            callback: 0,
            runtime_mod: rm,
            specifier: "",
        };
    }

    static fn ofExternal(importer: ProgramFile, spec: []const u8): ProgramModule {
        return ProgramModule{
            kind: .External,
            file: importer,
            callback: 0,
            runtime_mod: .NodeBuffer,
            specifier: spec,
        };
    }

    fn isFileFamily(): bool {
        return _.kind == .File || _.kind == .Inner || _.kind == .Facade || _.kind == .Check;
    }

    fn groupRank(): u8 {
        if (_.isFileFamily()) return 0;
        if (_.kind == .Runtime) return 1;
        return 2;
    }

    fn cmp(other: ProgramModule): std.math.Order {
        const g_ord = std.math.order(_.groupRank(), other.groupRank());
        if (g_ord != .eq) return g_ord;
        if (_.isFileFamily()) {
            const f_ord = _.file.cmp(other.file);
            if (f_ord != .eq) return f_ord;
            const k_ord = std.math.order(@intFromEnum(_.kind), @intFromEnum(other.kind));
            if (k_ord != .eq) return k_ord;
            return std.math.order(_.callback, other.callback);
        }
        if (_.kind == .Runtime) {
            return std.math.order(@intFromEnum(_.runtime_mod), @intFromEnum(other.runtime_mod));
        }
        const imp_ord = _.file.cmp(other.file);
        if (imp_ord != .eq) return imp_ord;
        return std.mem.order(u8, _.specifier, other.specifier);
    }

    fn eql(other: ProgramModule): bool {
        return _.cmp(other) == .eq;
    }
}

pub struct ProjectKey {
    project: ProjectId,
    rank: u8,
    file: u32,
    item: u32,

    fn cmp(other: ProjectKey): std.math.Order {
        const p_ord = std.math.order(@intFromEnum(_.project), @intFromEnum(other.project));
        if (p_ord != .eq) return p_ord;
        const r_ord = std.math.order(_.rank, other.rank);
        if (r_ord != .eq) return r_ord;
        const f_ord = std.math.order(_.file, other.file);
        if (f_ord != .eq) return f_ord;
        return std.math.order(_.item, other.item);
    }

    fn eql(other: ProjectKey): bool {
        return _.cmp(other) == .eq;
    }
}

pub enum ProgramVarKeyKind: u8 {
    Declared = 0,
    SyntheticExport = 1,
    Copy = 2,
    MockOfRuntimeModule = 3,
}

pub struct ProgramVariableKey {
    kind: ProgramVarKeyKind,
    declared: ProjectKey,
    module: ProgramModule,
    name: []const u8,
    runtime_mod: RuntimeModule,

    static fn ofDeclared(pk: ProjectKey): ProgramVariableKey {
        return ProgramVariableKey{
            kind: .Declared,
            declared: pk,
            module: ProgramModule.ofFile(.Application, 0),
            name: "",
            runtime_mod: .NodeBuffer,
        };
    }

    static fn ofSyntheticExport(m: ProgramModule, name: []const u8): ProgramVariableKey {
        return ProgramVariableKey{
            kind: .SyntheticExport,
            declared: ProjectKey{ project: .Application, rank: 0, file: 0, item: 0 },
            module: m,
            name: name,
            runtime_mod: .NodeBuffer,
        };
    }

    static fn ofCopy(m: ProgramModule, name: []const u8): ProgramVariableKey {
        return ProgramVariableKey{
            kind: .Copy,
            declared: ProjectKey{ project: .Application, rank: 0, file: 0, item: 0 },
            module: m,
            name: name,
            runtime_mod: .NodeBuffer,
        };
    }

    static fn ofMockRuntime(rm: RuntimeModule): ProgramVariableKey {
        return ProgramVariableKey{
            kind: .MockOfRuntimeModule,
            declared: ProjectKey{ project: .Application, rank: 0, file: 0, item: 0 },
            module: ProgramModule.ofRuntime(rm),
            name: "",
            runtime_mod: rm,
        };
    }

    fn cmp(other: ProgramVariableKey): std.math.Order {
        const k_ord = std.math.order(@intFromEnum(_.kind), @intFromEnum(other.kind));
        if (k_ord != .eq) return k_ord;
        if (_.kind == .Declared) return _.declared.cmp(other.declared);
        if (_.kind == .MockOfRuntimeModule) {
            return std.math.order(@intFromEnum(_.runtime_mod), @intFromEnum(other.runtime_mod));
        }
        const m_ord = _.module.cmp(other.module);
        if (m_ord != .eq) return m_ord;
        return std.mem.order(u8, _.name, other.name);
    }

    fn eql(other: ProgramVariableKey): bool {
        return _.cmp(other) == .eq;
    }
}

pub const FUNCTION_VARIANT_COUNT: usize = 18;
pub const LAYOUT_VARIANT_COUNT: usize = 15;
pub const VARIABLE_VARIANT_COUNT: usize = 22;

pub fn testEqualKeysOfTwoProjectsDifferAndOrder()! {
    const app_fn = ProjectKey{ project: .Application, rank: 5, file: 3, item: 1 };
    const rt_fn = ProjectKey{ project: .Runtime, rank: 5, file: 3, item: 1 };
    std.testing.expect(!app_fn.eql(rt_fn))?;

    const app_mod = ProgramModule.ofFile(.Application, 3);
    const rt_mod = ProgramModule.ofFile(.Runtime, 3);
    std.testing.expect(!app_mod.eql(rt_mod))?;

    const app_hi = ProjectKey{ project: .Application, rank: 5, file: 9, item: 0 };
    const rt_lo = ProjectKey{ project: .Runtime, rank: 5, file: 0, item: 0 };
    std.testing.expect(app_hi.file > rt_lo.file)?;
    std.testing.expectEqual(std.math.Order.lt, app_hi.cmp(rt_lo))?;
}

pub fn testBunModulesSyntheticExportsAndExternals()! {
    const path_source = ProgramModule.ofFile(.Runtime, 10);
    std.testing.expect(path_source.eql(ProgramModule.ofFile(.Runtime, 10)))?;

    const native_buf = ProgramModule.ofRuntime(.NodeBuffer);
    std.testing.expectEqual(ProgramModuleKind.Runtime, native_buf.kind)?;
    std.testing.expectEqual(RuntimeModule.NodeBuffer, native_buf.runtime_mod)?;

    const shared_app = ProgramVariableKey.ofSyntheticExport(path_source, "shared");
    const shared_rt = ProgramVariableKey.ofSyntheticExport(path_source, "shared");
    const own_rt = ProgramVariableKey.ofSyntheticExport(path_source, "own");
    std.testing.expect(shared_app.eql(shared_rt))?;
    std.testing.expect(!own_rt.eql(shared_app))?;

    const ext_app = ProgramModule.ofExternal(ProgramFile{ project: .Application, file: 4 }, "package");
    const ext_rt = ProgramModule.ofExternal(ProgramFile{ project: .Runtime, file: 4 }, "package");
    std.testing.expect(!ext_app.eql(ext_rt))?;
    std.testing.expectEqual(ProjectId.Application, ext_app.file.project)?;
    std.testing.expectEqual(ProjectId.Runtime, ext_rt.file.project)?;
}

pub fn testModulesOrderByVariantProjectFile()! {
    const modules_in_order: [14]ProgramModule = [
        ProgramModule.ofFile(.Application, 0),
        ProgramModule.ofInner(.Application, 0, 1),
        ProgramModule.ofInner(.Application, 0, 4),
        ProgramModule.ofFacade(.Application, 0),
        ProgramModule.ofCheck(.Application, 0),
        ProgramModule.ofFile(.Application, 9),
        ProgramModule.ofFile(.Runtime, 0),
        ProgramModule.ofFile(.Runtime, 1),
        ProgramModule.ofRuntime(.NodeBuffer),
        ProgramModule.ofRuntime(.NodePath),
        ProgramModule.ofExternal(ProgramFile{ project: .Application, file: 2 }, "a"),
        ProgramModule.ofExternal(ProgramFile{ project: .Application, file: 2 }, "b"),
        ProgramModule.ofExternal(ProgramFile{ project: .Application, file: 3 }, "a"),
        ProgramModule.ofExternal(ProgramFile{ project: .Runtime, file: 0 }, "a"),
    ];
    let li: usize = 0;
    while (li < modules_in_order.len) : (li += 1) {
        let ri: usize = 0;
        while (ri < modules_in_order.len) : (ri += 1) {
            const expected = std.math.order(li, ri);
            std.testing.expectEqual(expected, modules_in_order[li].cmp(modules_in_order[ri]))?;
        }
    }
}

pub fn testVariantRanksFollowDeclarations()! {
    const counts: [3]usize = [ FUNCTION_VARIANT_COUNT, LAYOUT_VARIANT_COUNT, VARIABLE_VARIANT_COUNT ];
    for (n of counts) {
        let li: usize = 0;
        while (li < n) : (li += 1) {
            const left = ProjectKey{ project: .Application, rank: @as(u8, @intCast(li)), file: 1, item: 1 };
            let ri: usize = 0;
            while (ri < n) : (ri += 1) {
                const right = ProjectKey{ project: .Application, rank: @as(u8, @intCast(ri)), file: 1, item: 1 };
                std.testing.expectEqual(std.math.order(li, ri), left.cmp(right))?;
            }
        }
    }
}

pub fn testVariableKeysOrderIndependentOfInternOrder()! {
    const f0 = ProgramModule.ofFile(.Application, 0);
    const f1 = ProgramModule.ofFile(.Application, 1);
    const ext_a = ProgramModule.ofExternal(ProgramFile{ project: .Application, file: 0 }, "apple");
    const ext_p = ProgramModule.ofExternal(ProgramFile{ project: .Application, file: 0 }, "pear");

    const keys_in_order: [13]ProgramVariableKey = [
        ProgramVariableKey.ofDeclared(ProjectKey{ project: .Application, rank: 0, file: 1, item: 1 }),
        ProgramVariableKey.ofDeclared(ProjectKey{ project: .Application, rank: 0, file: 2, item: 2 }),
        ProgramVariableKey.ofDeclared(ProjectKey{ project: .Runtime, rank: 0, file: 0, item: 0 }),
        ProgramVariableKey.ofSyntheticExport(f0, "apple"),
        ProgramVariableKey.ofSyntheticExport(f0, "pear"),
        ProgramVariableKey.ofSyntheticExport(f1, "apple"),
        ProgramVariableKey.ofSyntheticExport(ext_a, "pear"),
        ProgramVariableKey.ofSyntheticExport(ext_p, "apple"),
        ProgramVariableKey.ofCopy(f0, "apple"),
        ProgramVariableKey.ofCopy(f0, "pear"),
        ProgramVariableKey.ofCopy(f1, "apple"),
        ProgramVariableKey.ofMockRuntime(.NodeBuffer),
        ProgramVariableKey.ofMockRuntime(.NodePath),
    ];
    let li: usize = 0;
    while (li < keys_in_order.len) : (li += 1) {
        let ri: usize = 0;
        while (ri < keys_in_order.len) : (ri += 1) {
            std.testing.expectEqual(std.math.order(li, ri), keys_in_order[li].cmp(keys_in_order[ri]))?;
        }
    }
}
