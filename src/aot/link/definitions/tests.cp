// Source: bun-v1.5.0 src/aot/link/definitions/tests.rs | Eco: decouple

pub enum ProjectId: u8 {
    Application = 0,
    Runtime = 1,
}

pub enum LayoutKind: u8 {
    Record = 0,
    Container = 1,
    Instance = 2,
    Environment = 3,
}

pub enum LayoutKeyKind: u8 {
    ObjectType = 0,
    UntypedLiteral = 1,
    Container = 2,
    ClassLayout = 3,
    ConstructorFunction = 4,
    Environment = 5,
}

pub enum ExportWriter: u8 {
    Loader = 0,
    Facade = 1,
    Capture = 2,
    Body = 3,
}

pub enum VariableInitialization: u8 {
    Uninitialized = 0,
    Undefined = 1,
}

pub const TYPE_ANYTHING: u32 = 13;
pub const TYPE_ANYTHING_OR_ABSENT: u32 = 16;

pub struct DefinitionSite {
    unit: u32,
    index: u32,

    fn eql(other: DefinitionSite): bool {
        return _.unit == other.unit && _.index == other.index;
    }
}

pub struct LayoutKey {
    kind: LayoutKeyKind,
    file_id: u32,
    identity: u64,

    static fn objectType(identity: u64): LayoutKey {
        return LayoutKey{ kind: .ObjectType, file_id: 0, identity: identity };
    }

    static fn untypedLiteral(file_id: u32, identity: u64): LayoutKey {
        return LayoutKey{ kind: .UntypedLiteral, file_id: file_id, identity: identity };
    }

    static fn container(file_id: u32, symbol_id: u64): LayoutKey {
        return LayoutKey{ kind: .Container, file_id: file_id, identity: symbol_id };
    }

    static fn classLayout(file_id: u32, class_id: u64): LayoutKey {
        return LayoutKey{ kind: .ClassLayout, file_id: file_id, identity: class_id };
    }

    static fn constructorFunction(file_id: u32, fn_id: u64): LayoutKey {
        return LayoutKey{ kind: .ConstructorFunction, file_id: file_id, identity: fn_id };
    }

    static fn environment(file_id: u32, env_id: u64): LayoutKey {
        return LayoutKey{ kind: .Environment, file_id: file_id, identity: env_id };
    }

    fn homeFile(): u32? {
        if (_.kind == .ClassLayout) return _.file_id;
        return null;
    }

    fn eql(other: LayoutKey): bool {
        return _.kind == other.kind && _.file_id == other.file_id && _.identity == other.identity;
    }
}

pub struct LayoutDef {
    kind: LayoutKind,
    position: u32,
    object_type_id: u64?,
}

pub fn emptyLayout(key: LayoutKey): LayoutDef {
    const kind: LayoutKind = switch (key.kind) {
        .ObjectType, .UntypedLiteral => .Record,
        .Container => .Container,
        .ClassLayout, .ConstructorFunction => .Instance,
        .Environment => .Environment,
    };
    return LayoutDef{ kind: kind, position: 0, object_type_id: null };
}

pub struct SyntheticExportVar {
    name_id: u32,
    module_id: u32,
    declared_type: u32,
    initialization: VariableInitialization,
    is_known_member: bool,
    writer: ExportWriter,

    fn eql(other: SyntheticExportVar): bool {
        return _.name_id == other.name_id &&
            _.module_id == other.module_id &&
            _.declared_type == other.declared_type &&
            _.initialization == other.initialization;
    }
}

pub fn syntheticExportVariable(
    name_id: u32,
    module_id: u32,
    writer: ExportWriter,
    is_known_member: bool,
): SyntheticExportVar {
    if (writer == .Body) {
        return SyntheticExportVar{
            name_id: name_id,
            module_id: module_id,
            declared_type: TYPE_ANYTHING,
            initialization: .Undefined,
            is_known_member: is_known_member,
            writer: writer,
        };
    }
    const may_be_empty = (writer == .Loader && !is_known_member) || writer == .Facade || writer == .Capture;
    return SyntheticExportVar{
        name_id: name_id,
        module_id: module_id,
        declared_type: if (may_be_empty) TYPE_ANYTHING_OR_ABSENT else TYPE_ANYTHING,
        initialization: .Uninitialized,
        is_known_member: is_known_member,
        writer: writer,
    };
}

pub struct UnitFunctionDef {
    unit: u32,
    file_id: u32,
    home_file: u32,
    param_count: usize,
    site: DefinitionSite,
}

pub struct UnitLayoutEntry {
    key: LayoutKey,
    unit: u32,
    file_id: u32,
    index: u32,
    position: u32,
    object_type_id: u64?,
}

pub struct SupertypeEdge {
    below: u32,
    above: u32,
}

pub struct RuntimeRootEntry {
    runtime_id: u32,
    file_id: u32,
    fn_index: u32,
}

pub struct SyntheticKeyEntry {
    project: ProjectId,
    name: []const u8,
    is_copy: bool,
    is_known_member: bool,
    writer: ExportWriter,
}

pub struct DefinitionChooser {
    allocator: std.mem.Allocator,
    fn_defs: std.array_list.Managed(UnitFunctionDef),
    layout_defs: std.array_list.Managed(UnitLayoutEntry),
    supertypes: std.array_list.Managed(SupertypeEdge),
    runtime_roots: std.array_list.Managed(RuntimeRootEntry),
    synthetic_keys: std.array_list.Managed(SyntheticKeyEntry),

    static fn init(allocator: std.mem.Allocator): DefinitionChooser {
        return DefinitionChooser{
            allocator: allocator,
            fn_defs: std.array_list.Managed(UnitFunctionDef).init(allocator),
            layout_defs: std.array_list.Managed(UnitLayoutEntry).init(allocator),
            supertypes: std.array_list.Managed(SupertypeEdge).init(allocator),
            runtime_roots: std.array_list.Managed(RuntimeRootEntry).init(allocator),
            synthetic_keys: std.array_list.Managed(SyntheticKeyEntry).init(allocator),
        };
    }

    ~init() {
        _.fn_defs.deinit();
        _.layout_defs.deinit();
        _.supertypes.deinit();
        _.runtime_roots.deinit();
        _.synthetic_keys.deinit();
    }

    fn chooseHomeFunction(home_file: u32): u32? {
        for (def of _.fn_defs.items) {
            if (def.file_id == home_file) return def.file_id;
        }
        return null;
    }

    fn chooseFirstWithParameters(): u32? {
        let best_unit: u32? = null;
        let best_file: u32 = std.math.maxInt(u32);
        for (def of _.fn_defs.items) {
            if (def.param_count > 0 && def.file_id < best_file) {
                best_file = def.file_id;
                best_unit = def.unit;
            }
        }
        if (best_unit != null) return best_unit;
        for (def of _.fn_defs.items) {
            if (def.file_id < best_file) {
                best_file = def.file_id;
                best_unit = def.unit;
            }
        }
        return best_unit;
    }

    fn chooseLayoutFile(key: LayoutKey): u32? {
        if (home := key.homeFile()) {
            for (entry of _.layout_defs.items) {
                if (entry.key.eql(key) && entry.file_id == home) {
                    return home;
                }
            }
        }
        let lowest_file: u32? = null;
        for (entry of _.layout_defs.items) {
            if (!entry.key.eql(key)) continue;
            if (cur := lowest_file) {
                if (entry.file_id < cur) lowest_file = entry.file_id;
            } else {
                lowest_file = entry.file_id;
            }
        }
        return lowest_file;
    }

    fn collectDeduplicatedSites(key: LayoutKey): std.array_list.Managed(DefinitionSite)! {
        let out = std.array_list.Managed(DefinitionSite).init(_.allocator);
        errdefer out.deinit();
        let seen_ids = std.array_list.Managed(u64).init(_.allocator);
        defer seen_ids.deinit();
        let saw_none = false;

        for (entry of _.layout_defs.items) {
            if (!entry.key.eql(key)) continue;
            if (oid := entry.object_type_id) {
                let duplicate = false;
                for (s of seen_ids.items) {
                    if (s == oid) {
                        duplicate = true;
                        break;
                    }
                }
                if (duplicate) continue;
                seen_ids.append(oid)?;
                out.append(DefinitionSite{ unit: entry.unit, index: entry.index })?;
            } else {
                if (!saw_none) {
                    saw_none = true;
                    out.append(DefinitionSite{ unit: entry.unit, index: entry.index })?;
                }
            }
        }
        return out;
    }

    fn collectOrderedPositions(key: LayoutKey): std.array_list.Managed(u32)! {
        let out = std.array_list.Managed(u32).init(_.allocator);
        errdefer out.deinit();
        for (entry of _.layout_defs.items) {
            if (!entry.key.eql(key)) continue;
            out.append(entry.position)?;
        }
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            let j: usize = i + 1;
            while (j < out.items.len) : (j += 1) {
                if (out.items[j] < out.items[i]) {
                    const tmp = out.items[i];
                    out.items[i] = out.items[j];
                    out.items[j] = tmp;
                }
            }
        }
        return out;
    }

    fn addSupertype(*_, below: u32, above: u32)! {
        for (edge of _.supertypes.items) {
            if (edge.below == below && edge.above == above) return;
        }
        _.supertypes.append(SupertypeEdge{ below: below, above: above })?;
    }

    fn supertypesOf(layout_id: u32): std.array_list.Managed(u32)! {
        let out = std.array_list.Managed(u32).init(_.allocator);
        errdefer out.deinit();
        for (edge of _.supertypes.items) {
            if (edge.below == layout_id) {
                out.append(edge.above)?;
            }
        }
        let i: usize = 0;
        while (i < out.items.len) : (i += 1) {
            let j: usize = i + 1;
            while (j < out.items.len) : (j += 1) {
                if (out.items[j] < out.items[i]) {
                    const tmp = out.items[i];
                    out.items[i] = out.items[j];
                    out.items[j] = tmp;
                }
            }
        }
        return out;
    }

    fn sortRuntimeRoots(*_) {
        let i: usize = 0;
        while (i < _.runtime_roots.items.len) : (i += 1) {
            let j: usize = i + 1;
            while (j < _.runtime_roots.items.len) : (j += 1) {
                if (_.runtime_roots.items[j].runtime_id < _.runtime_roots.items[i].runtime_id) {
                    const tmp = _.runtime_roots.items[i];
                    _.runtime_roots.items[i] = _.runtime_roots.items[j];
                    _.runtime_roots.items[j] = tmp;
                }
            }
        }
    }

    fn isKnownAcrossProjects(name: []const u8): bool {
        let found_any = false;
        for (entry of _.synthetic_keys.items) {
            if (std.mem.eql(u8, entry.name, name)) {
                found_any = true;
                if (!entry.is_known_member) return false;
            }
        }
        return found_any;
    }
}

pub fn testHomeDefinitionIsChosen(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.fn_defs.append(UnitFunctionDef{
        unit: 0,
        file_id: 2,
        home_file: 2,
        param_count: 0,
        site: DefinitionSite{ unit: 0, index: 0 },
    })?;
    std.testing.expectEqual(@as(u32?, 2), chooser.chooseHomeFunction(2))?;
    std.testing.expectEqual(@as(u32?, null), chooser.chooseHomeFunction(3))?;
}

pub fn testFunctionTypeIsDefinedByFirstFileWithParameters(allocator: std.mem.Allocator)! {
    const param_cases: [4][3]usize = [
        [0, 1, 1],
        [0, 0, 1],
        [0, 0, 0],
        [1, 0, 1],
    ];
    const expected_units: [4]u32 = [1, 2, 0, 0];
    for (ci of 0..4) {
        let chooser = DefinitionChooser.init(allocator);
        for (u of 0..3) {
            chooser.fn_defs.append(UnitFunctionDef{
                unit: @as(u32, @intCast(u)),
                file_id: @as(u32, @intCast(u + 1)),
                home_file: 1,
                param_count: param_cases[ci][u],
                site: DefinitionSite{ unit: @as(u32, @intCast(u)), index: 0 },
            })?;
        }
        std.testing.expectEqual(@as(u32?, expected_units[ci]), chooser.chooseFirstWithParameters())?;
    }
}

pub fn testDeclaringFilesLayoutStands(allocator: std.mem.Allocator)! {
    const pairs: [2][2]u32 = [ [1, 2], [2, 1] ];
    for (pair of pairs) {
        const home = pair[0];
        const importer = pair[1];
        const key = LayoutKey.classLayout(home, 0);
        let chooser = DefinitionChooser.init(allocator);
        chooser.layout_defs.append(UnitLayoutEntry{
            key: key,
            unit: 0,
            file_id: importer,
            index: 0,
            position: 0,
            object_type_id: null,
        })?;
        chooser.layout_defs.append(UnitLayoutEntry{
            key: key,
            unit: 1,
            file_id: home,
            index: 0,
            position: 0,
            object_type_id: null,
        })?;
        std.testing.expectEqual(@as(u32?, home), chooser.chooseLayoutFile(key))?;
    }
}

pub fn testFirstUnitStandsWithoutHomeDefinition(allocator: std.mem.Allocator)! {
    const keys: [2]LayoutKey = [
        LayoutKey.objectType(1),
        LayoutKey.classLayout(0, 0),
    ];
    for (key of keys) {
        let chooser = DefinitionChooser.init(allocator);
        chooser.layout_defs.append(UnitLayoutEntry{
            key: key,
            unit: 0,
            file_id: 2,
            index: 0,
            position: 0,
            object_type_id: null,
        })?;
        chooser.layout_defs.append(UnitLayoutEntry{
            key: key,
            unit: 1,
            file_id: 1,
            index: 0,
            position: 0,
            object_type_id: null,
        })?;
        std.testing.expectEqual(@as(u32?, 1), chooser.chooseLayoutFile(key))?;
    }
}

pub fn testWhatIsSaidAgainOfATypeIsDropped(allocator: std.mem.Allocator)! {
    const key = LayoutKey.objectType(1);
    let chooser = DefinitionChooser.init(allocator);
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 0, file_id: 1, index: 0, position: 0, object_type_id: 1 })?;
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 0, file_id: 1, index: 1, position: 0, object_type_id: 2 })?;
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 1, file_id: 2, index: 0, position: 0, object_type_id: 2 })?;
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 1, file_id: 2, index: 1, position: 0, object_type_id: 3 })?;
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 1, file_id: 2, index: 2, position: 0, object_type_id: 1 })?;
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 1, file_id: 2, index: 3, position: 0, object_type_id: null })?;
    chooser.layout_defs.append(UnitLayoutEntry{ key: key, unit: 1, file_id: 2, index: 4, position: 0, object_type_id: null })?;

    let sites = chooser.collectDeduplicatedSites(key)?;
    defer sites.deinit();
    std.testing.expectEqual(@as(usize, 4), sites.items.len)?;
    std.testing.expect(sites.items[0].eql(DefinitionSite{ unit: 0, index: 0 }))?;
    std.testing.expect(sites.items[1].eql(DefinitionSite{ unit: 0, index: 1 }))?;
    std.testing.expect(sites.items[2].eql(DefinitionSite{ unit: 1, index: 1 }))?;
    std.testing.expect(sites.items[3].eql(DefinitionSite{ unit: 1, index: 3 }))?;
}

pub fn testOrderOfTypeDefinitionsInUnitChangesNothing(allocator: std.mem.Allocator)! {
    const key0 = LayoutKey.objectType(1);
    const key1 = LayoutKey.objectType(2);

    let c1 = DefinitionChooser.init(allocator);
    c1.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 0, position: 30, object_type_id: 3 })?;
    c1.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 1, position: 7, object_type_id: null })?;
    c1.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 2, position: 10, object_type_id: 1 })?;
    c1.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 3, position: 5, object_type_id: null })?;
    c1.layout_defs.append(UnitLayoutEntry{ key: key1, unit: 0, file_id: 0, index: 4, position: 20, object_type_id: 2 })?;
    c1.layout_defs.append(UnitLayoutEntry{ key: key1, unit: 0, file_id: 0, index: 5, position: 11, object_type_id: 1 })?;

    let c2 = DefinitionChooser.init(allocator);
    c2.layout_defs.append(UnitLayoutEntry{ key: key1, unit: 0, file_id: 0, index: 0, position: 11, object_type_id: 1 })?;
    c2.layout_defs.append(UnitLayoutEntry{ key: key1, unit: 0, file_id: 0, index: 1, position: 20, object_type_id: 2 })?;
    c2.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 2, position: 5, object_type_id: null })?;
    c2.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 3, position: 10, object_type_id: 1 })?;
    c2.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 4, position: 7, object_type_id: null })?;
    c2.layout_defs.append(UnitLayoutEntry{ key: key0, unit: 0, file_id: 0, index: 5, position: 30, object_type_id: 3 })?;

    let p10 = c1.collectOrderedPositions(key0)?;
    defer p10.deinit();
    let p20 = c2.collectOrderedPositions(key0)?;
    defer p20.deinit();
    const expected0: [4]u32 = [5, 7, 10, 30];
    std.testing.expectEqualSlices(u32, expected0[0..], p10.items)?;
    std.testing.expectEqualSlices(u32, expected0[0..], p20.items)?;

    let p11 = c1.collectOrderedPositions(key1)?;
    defer p11.deinit();
    let p21 = c2.collectOrderedPositions(key1)?;
    defer p21.deinit();
    const expected1: [2]u32 = [11, 20];
    std.testing.expectEqualSlices(u32, expected1[0..], p11.items)?;
    std.testing.expectEqualSlices(u32, expected1[0..], p21.items)?;
}

pub fn testLiteralsWrittenAlikeInTwoFilesAreTwoTypes()! {
    const one = LayoutKey.untypedLiteral(1, 42);
    const two = LayoutKey.untypedLiteral(2, 42);
    std.testing.expect(!one.eql(two))?;
}

pub fn testDeclaredLayoutWithoutDefinitionHasNoSite(allocator: std.mem.Allocator)! {
    const key = LayoutKey.objectType(1);
    let chooser = DefinitionChooser.init(allocator);
    std.testing.expectEqual(@as(u32?, null), chooser.chooseLayoutFile(key))?;
}

pub fn testOnlyLinkDefinesSyntheticExports(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Application,
        name: "a",
        is_copy: false,
        is_known_member: false,
        writer: .Body,
    })?;
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Application,
        name: "b",
        is_copy: false,
        is_known_member: false,
        writer: .Body,
    })?;
    std.testing.expectEqual(@as(usize, 2), chooser.synthetic_keys.items.len)?;
    std.testing.expectEqual(ExportWriter.Body, chooser.synthetic_keys.items[0].writer)?;
}

pub fn testCopyIsDefinedByFacade(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Application,
        name: "a",
        is_copy: true,
        is_known_member: false,
        writer: .Facade,
    })?;
    std.testing.expect(chooser.synthetic_keys.items[0].is_copy)?;
    std.testing.expectEqual(ExportWriter.Facade, chooser.synthetic_keys.items[0].writer)?;
}

pub fn testSyntheticExportKeysListApplicationBeforeRuntime(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Application,
        name: "shared",
        is_copy: false,
        is_known_member: false,
        writer: .Loader,
    })?;
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Runtime,
        name: "shared",
        is_copy: false,
        is_known_member: true,
        writer: .Loader,
    })?;
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Runtime,
        name: "own",
        is_copy: false,
        is_known_member: true,
        writer: .Loader,
    })?;
    std.testing.expectEqual(ProjectId.Application, chooser.synthetic_keys.items[0].project)?;
    std.testing.expectEqual(ProjectId.Runtime, chooser.synthetic_keys.items[1].project)?;
    std.testing.expectEqual(ProjectId.Runtime, chooser.synthetic_keys.items[2].project)?;
}

pub fn testNameRequiredByOneProjectIsTestedAtRuntime(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Application,
        name: "shared",
        is_copy: false,
        is_known_member: false,
        writer: .Loader,
    })?;
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Runtime,
        name: "shared",
        is_copy: false,
        is_known_member: true,
        writer: .Loader,
    })?;
    chooser.synthetic_keys.append(SyntheticKeyEntry{
        project: .Runtime,
        name: "optional",
        is_copy: false,
        is_known_member: true,
        writer: .Loader,
    })?;
    std.testing.expect(!chooser.isKnownAcrossProjects("shared"))?;
    std.testing.expect(chooser.isKnownAcrossProjects("optional"))?;
}

pub fn testSupertypeEdgesOfAllUnitsAreUnited(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.addSupertype(1, 3)?;
    chooser.addSupertype(1, 2)?;
    chooser.addSupertype(1, 2)?;
    let sups_a = chooser.supertypesOf(1)?;
    defer sups_a.deinit();
    const expected: [2]u32 = [2, 3];
    std.testing.expectEqualSlices(u32, expected[0..], sups_a.items)?;
    let sups_b = chooser.supertypesOf(2)?;
    defer sups_b.deinit();
    std.testing.expectEqual(@as(usize, 0), sups_b.items.len)?;
    let sups_c = chooser.supertypesOf(3)?;
    defer sups_c.deinit();
    std.testing.expectEqual(@as(usize, 0), sups_c.items.len)?;
}

pub fn testRuntimeFunctionsAreSortedById(allocator: std.mem.Allocator)! {
    let chooser = DefinitionChooser.init(allocator);
    chooser.runtime_roots.append(RuntimeRootEntry{ runtime_id: 9, file_id: 1, fn_index: 0 })?;
    chooser.runtime_roots.append(RuntimeRootEntry{ runtime_id: 2, file_id: 1, fn_index: 1 })?;
    chooser.runtime_roots.append(RuntimeRootEntry{ runtime_id: 5, file_id: 2, fn_index: 0 })?;
    chooser.sortRuntimeRoots();
    std.testing.expectEqual(@as(u32, 2), chooser.runtime_roots.items[0].runtime_id)?;
    std.testing.expectEqual(@as(u32, 1), chooser.runtime_roots.items[0].file_id)?;
    std.testing.expectEqual(@as(u32, 5), chooser.runtime_roots.items[1].runtime_id)?;
    std.testing.expectEqual(@as(u32, 2), chooser.runtime_roots.items[1].file_id)?;
    std.testing.expectEqual(@as(u32, 9), chooser.runtime_roots.items[2].runtime_id)?;
    std.testing.expectEqual(@as(u32, 1), chooser.runtime_roots.items[2].file_id)?;
}

pub fn testEmptyLayoutHasKindOfItsKey()! {
    const keys: [6]LayoutKey = [
        LayoutKey.objectType(1),
        LayoutKey.untypedLiteral(1, 1),
        LayoutKey.container(1, 0),
        LayoutKey.classLayout(1, 0),
        LayoutKey.constructorFunction(1, 0),
        LayoutKey.environment(1, 0),
    ];
    const kinds: [6]LayoutKind = [
        .Record,
        .Record,
        .Container,
        .Instance,
        .Instance,
        .Environment,
    ];
    for (i of 0..6) {
        std.testing.expectEqual(kinds[i], emptyLayout(keys[i]).kind)?;
    }
}

pub fn testSyntheticExportVariableIsUntypedAndUninitialized()! {
    const writers: [4]ExportWriter = [.Loader, .Loader, .Facade, .Capture];
    const knowns: [4]bool = [true, false, true, true];
    const expected_types: [4]u32 = [
        TYPE_ANYTHING,
        TYPE_ANYTHING_OR_ABSENT,
        TYPE_ANYTHING_OR_ABSENT,
        TYPE_ANYTHING_OR_ABSENT,
    ];
    for (i of 0..4) {
        const v = syntheticExportVariable(3, 2, writers[i], knowns[i]);
        std.testing.expectEqual(@as(u32, 3), v.name_id)?;
        std.testing.expectEqual(@as(u32, 2), v.module_id)?;
        std.testing.expectEqual(expected_types[i], v.declared_type)?;
        std.testing.expectEqual(VariableInitialization.Uninitialized, v.initialization)?;
    }
}

pub fn testNameThatABodyStoresReadsUndefinedUntilThen()! {
    const v = syntheticExportVariable(3, 2, .Body, true);
    std.testing.expectEqual(@as(u32, 3), v.name_id)?;
    std.testing.expectEqual(@as(u32, 2), v.module_id)?;
    std.testing.expectEqual(TYPE_ANYTHING, v.declared_type)?;
    std.testing.expectEqual(VariableInitialization.Undefined, v.initialization)?;
}
