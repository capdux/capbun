// Source: bun-v1.5.0 src/aot/link/program_keys.rs | Eco: decouple

import builtins_id from "../builtins/id.cp";
import ir_keys from "../ir/keys.cp";
import load_proj from "../load/project.cp";

pub const RuntimeModule = builtins_id.RuntimeModule;
pub const FunctionKey = ir_keys.FunctionKey;
pub const LayoutKey = ir_keys.LayoutKey;
pub const VariableKey = ir_keys.VariableKey;
pub const ProgramFile = load_proj.ProgramFile;
pub const ProjectId = load_proj.ProjectId;
pub const FileId = load_proj.FileId;

pub struct Atom { raw: u32 = 0, fn eql(other: Atom): bool { return _.raw == other.raw; } }
pub struct FnId { raw: u32 = 0, fn eql(other: FnId): bool { return _.raw == other.raw; } }
pub enum Loader: u8 { Js = 0, Jsx = 1, Ts = 2, Tsx = 3, Json = 4, Text = 5, Base64 = 6, DataUrl = 7, File = 8, Binary = 9, Wasm = 10, Toml = 11 }
pub struct AtomInterner {
    ctx: *!?,
    bytes_fn: *const fn (*!?, Atom): []const u8,
    fn bytes(atom: Atom): []const u8 { return _.bytes_fn(_.ctx, atom); }
}

pub fn InProject(comptime K: type): type {
    return struct {
        project: ProjectId,
        key: K,

        fn eql(other: @This()): bool {
            return _.project.eql(other.project) && _.key.eql(other.key);
        }
    };
}

pub const ProgramFunctionKey = InProject(FunctionKey);
pub const ProgramLayoutKey = InProject(LayoutKey);

pub struct InnerModuleInfo { file: ProgramFile, callback: FnId }
pub struct ExternalModuleInfo { importer: ProgramFile, specifier: Atom, type_attribute: Loader? }
pub struct ModuleRefInner { file: FileId, callback: FnId }
pub struct ModuleRefExternal { importer: FileId, specifier: Atom, type_attribute: Loader? }
pub union(enum) ModuleRef { File: FileId, Inner: ModuleRefInner, Facade: FileId, Check: FileId, Runtime: RuntimeModule, External: ModuleRefExternal }
pub struct ProjectModuleRef { project: ProjectId, module: ModuleRef }
pub struct SyntheticExportRef { module: ModuleRef, name: Atom }
pub struct ProgramModuleName { module: ProgramModule, name: Atom }

pub union(enum) ProgramModule {
    File: ProgramFile,
    Inner: InnerModuleInfo,
    Facade: ProgramFile,
    Check: ProgramFile,
    Runtime: RuntimeModule,
    External: ExternalModuleInfo,

    fn file(): ProgramFile? {
        if (ord := orderInFile(_)) {
            return ord.file;
        }
        return null;
    }

    fn inOwnProject(): ProjectModuleRef? {
        return switch (_) {
            .File f => ProjectModuleRef{ project: f.project, module: ModuleRef{ File: f.file } },
            .Inner info => ProjectModuleRef{
                project: info.file.project,
                module: ModuleRef{ Inner: ModuleRefInner{ file: info.file.file, callback: info.callback } },
            },
            .Facade f => ProjectModuleRef{ project: f.project, module: ModuleRef{ Facade: f.file } },
            .Check f => ProjectModuleRef{ project: f.project, module: ModuleRef{ Check: f.file } },
            .Runtime => null,
            .External => null,
        };
    }

    fn bodyKey(): ProgramFunctionKey? {
        return switch (_) {
            .Inner info => ProgramFunctionKey{
                project: info.file.project,
                key: FunctionKey{ Source: .{ file: info.file.file, function: info.callback } },
            },
            .Facade f => ProgramFunctionKey{
                project: f.project,
                key: FunctionKey{ FacadeBody: f.file },
            },
            .Check f => ProgramFunctionKey{
                project: f.project,
                key: FunctionKey{ CheckBody: f.file },
            },
            .File => null,
            .Runtime => null,
            .External => null,
        };
    }

    fn exportsVariableKey(): ProgramVariableKey? {
        return switch (_) {
            .File f => ProgramVariableKey{
                Declared: InProject(VariableKey){
                    project: f.project,
                    key: VariableKey{ ModuleExports: f.file },
                },
            },
            .Inner info => ProgramVariableKey{
                Declared: InProject(VariableKey){
                    project: info.file.project,
                    key: VariableKey{ InnerModuleExports: .{ file: info.file.file, function: info.callback } },
                },
            },
            else => null,
        };
    }

    fn eql(other: ProgramModule): bool {
        return std.meta.eql(_, other);
    }
}

pub union(enum) ProgramVariableKey {
    Declared: InProject(VariableKey),
    SyntheticExport: ProgramModuleName,
    Copy: ProgramModuleName,
    MockOfRuntimeModule: RuntimeModule,

    fn eql(other: ProgramVariableKey): bool {
        return std.meta.eql(_, other);
    }
}

pub struct GraphKeyLookup {
    ctx: *!?,
    synthetic_export_fn: *const fn (*!?, u32): SyntheticExportRef,
    importer_of_external_fn: *const fn (*!?, FileId, Atom): FileId,

    fn syntheticExport(id: u32): SyntheticExportRef {
        return _.synthetic_export_fn(_.ctx, id);
    }

    fn importerOfExternal(importer: FileId, specifier: Atom): FileId {
        return _.importer_of_external_fn(_.ctx, importer, specifier);
    }
}

pub struct RuntimeSourcesLookup {
    ctx: *!?,
    runtime_module_file_fn: *const fn (*!?, RuntimeModule): FileId?,

    fn runtimeModuleFile(module: RuntimeModule): FileId? {
        return _.runtime_module_file_fn(_.ctx, module);
    }
}

pub struct KeyContext {
    project: ProjectId,
    graph: GraphKeyLookup,
    runtime_sources: RuntimeSourcesLookup,

    fn functionKey(key: FunctionKey): ProgramFunctionKey {
        return ProgramFunctionKey{ project: _.project, key: key };
    }

    fn layoutKey(key: LayoutKey): ProgramLayoutKey {
        return switch (key) {
            .Library decl => switch (decl) {
                .Class cls => ProgramLayoutKey{
                    project: .Runtime,
                    key: LayoutKey{ Class: cls },
                },
                .Function func => ProgramLayoutKey{
                    project: .Runtime,
                    key: LayoutKey{ ConstructorFunction: func },
                },
            },
            else => ProgramLayoutKey{ project: _.project, key: key },
        };
    }

    fn variableKey(key: VariableKey): ProgramVariableKey {
        return switch (key) {
            .SyntheticExport id => blk: {
                const export_ref = _.graph.syntheticExport(id.raw);
                break :blk ProgramVariableKey{
                    SyntheticExport: ProgramModuleName{
                        module: _.module(export_ref.module),
                        name: export_ref.name,
                    },
                };
            },
            .Copy id => blk: {
                const export_ref = _.graph.syntheticExport(id.raw);
                break :blk ProgramVariableKey{
                    Copy: ProgramModuleName{
                        module: _.module(export_ref.module),
                        name: export_ref.name,
                    },
                };
            },
            .MockOfRuntimeModule m => ProgramVariableKey{ MockOfRuntimeModule: m },
            else => ProgramVariableKey{
                Declared: InProject(VariableKey){ project: _.project, key: key },
            },
        };
    }

    fn module(mod_ref: ModuleRef): ProgramModule {
        return switch (mod_ref) {
            .File f => ProgramModule{ File: ProgramFile{ project: _.project, file: f } },
            .Inner info => ProgramModule{
                Inner: InnerModuleInfo{
                    file: ProgramFile{ project: _.project, file: info.file },
                    callback: info.callback,
                },
            },
            .Facade f => ProgramModule{ Facade: ProgramFile{ project: _.project, file: f } },
            .Check f => ProgramModule{ Check: ProgramFile{ project: _.project, file: f } },
            .Runtime m => blk: {
                if (file := _.runtime_sources.runtimeModuleFile(m)) {
                    break :blk ProgramModule{ File: ProgramFile{ project: .Runtime, file: file } };
                }
                break :blk ProgramModule{ Runtime: m };
            },
            .External info => ProgramModule{
                External: ExternalModuleInfo{
                    importer: ProgramFile{
                        project: _.project,
                        file: _.graph.importerOfExternal(info.importer, info.specifier),
                    },
                    specifier: info.specifier,
                    type_attribute: info.type_attribute,
                },
            },
        };
    }
}

struct FileOrder {
    file: ProgramFile,
    tag: u8,
    callback: u32,
}

fn orderInFile(module: ProgramModule): FileOrder? {
    return switch (module) {
        .File f => FileOrder{ file: f, tag: 0, callback: 0 },
        .Inner info => FileOrder{ file: info.file, tag: 1, callback: info.callback.raw },
        .Facade f => FileOrder{ file: f, tag: 2, callback: 0 },
        .Check f => FileOrder{ file: f, tag: 3, callback: 0 },
        .Runtime => null,
        .External => null,
    };
}

fn compareBytes(a: []const u8, b: []const u8): std.math.Order {
    return std.mem.order(u8, a, b);
}

fn compareOptLoader(a: Loader?, b: Loader?): std.math.Order {
    const av: u16 = if (x := a) @as(u16, @intFromEnum(x)) + 1 else 0;
    const bv: u16 = if (x := b) @as(u16, @intFromEnum(x)) + 1 else 0;
    return std.math.order(av, bv);
}

pub fn compareProgramModules(a: ProgramModule, b: ProgramModule, atoms: AtomInterner): std.math.Order {
    const a_ext = switch (a) { .External e => e, else => null };
    const b_ext = switch (b) { .External e => e, else => null };
    if (ae := a_ext) {
        if (be := b_ext) {
            const o1 = ae.importer.order(be.importer);
            if (o1 != .eq) return o1;
            const o2 = compareBytes(atoms.bytes(ae.specifier), atoms.bytes(be.specifier));
            if (o2 != .eq) return o2;
            return compareOptLoader(ae.type_attribute, be.type_attribute);
        }
        return .gt;
    }
    if (b_ext != null) return .lt;

    const a_rt = switch (a) { .Runtime r => r, else => null };
    const b_rt = switch (b) { .Runtime r => r, else => null };
    if (ar := a_rt) {
        if (br := b_rt) return std.math.order(@intFromEnum(ar), @intFromEnum(br));
        return .gt;
    }
    if (b_rt != null) return .lt;

    const oa = orderInFile(a).?;
    const ob = orderInFile(b).?;
    const ofile = oa.file.order(ob.file);
    if (ofile != .eq) return ofile;
    const otag = std.math.order(oa.tag, ob.tag);
    if (otag != .eq) return otag;
    return std.math.order(oa.callback, ob.callback);
}

fn orderOfVariant(key: ProgramVariableKey): u8 {
    return switch (key) {
        .Declared => 0,
        .SyntheticExport => 1,
        .Copy => 2,
        .MockOfRuntimeModule => 3,
    };
}

pub fn compareProgramVariableKeys(a: ProgramVariableKey, b: ProgramVariableKey, atoms: AtomInterner): std.math.Order {
    const oa = orderOfVariant(a);
    const ob = orderOfVariant(b);
    if (oa != ob) return std.math.order(oa, ob);
    return switch (a) {
        .Declared da => blk: {
            const db = switch (b) { .Declared d => d, else => unreachable };
            const op = da.project.order(db.project);
            if (op != .eq) break :blk op;
            break :blk std.math.order(rankProgramVariableKey(a), rankProgramVariableKey(b));
        },
        .SyntheticExport sa => blk: {
            const sb = switch (b) { .SyntheticExport s => s, else => unreachable };
            const om = compareProgramModules(sa.module, sb.module, atoms);
            if (om != .eq) break :blk om;
            break :blk compareBytes(atoms.bytes(sa.name), atoms.bytes(sb.name));
        },
        .Copy ca => blk: {
            const cb = switch (b) { .Copy c => c, else => unreachable };
            const om = compareProgramModules(ca.module, cb.module, atoms);
            if (om != .eq) break :blk om;
            break :blk compareBytes(atoms.bytes(ca.name), atoms.bytes(cb.name));
        },
        .MockOfRuntimeModule ma => blk: {
            const mb = switch (b) { .MockOfRuntimeModule m => m, else => unreachable };
            break :blk std.math.order(@intFromEnum(ma), @intFromEnum(mb));
        },
    };
}

fn numberOfPair(first: u32, second: u32): u64 {
    return (@as(u64, first) << 32) | @as(u64, second);
}

fn joinRank(project: ProjectId, variant: u32, words: [3]u32): u128 {
    const head: u32 = (@as(u32, @intFromEnum(project)) << 16) | variant;
    return (@as(u128, numberOfPair(head, words[0])) << 64) | @as(u128, numberOfPair(words[1], words[2]));
}

pub fn rankProgramFunctionKey(k: ProgramFunctionKey): u128 {
    let variant: u32 = 0;
    let first: u32 = 0;
    let second: u32 = 0;
    let third: u32 = 0;
    switch (k.key) {
        .ModuleBody file => { variant = 0; first = file.raw; },
        .WrappedModuleBody file => { variant = 1; first = file.raw; },
        .FacadeBody file => { variant = 2; first = file.raw; },
        .CheckBody file => { variant = 3; first = file.raw; },
        .Instantiation file => { variant = 4; first = file.raw; },
        .Source it => { variant = 5; first = it.file.raw; second = it.function.raw; },
        .Signature it => { variant = 6; first = it.file.raw; second = it.function.raw; },
        .ClassSignature it => { variant = 7; first = it.file.raw; second = it.cls.raw; },
        .ImplicitConstructor it => { variant = 8; first = it.file.raw; second = it.cls.raw; },
        .InstanceInitializer it => { variant = 9; first = it.file.raw; second = it.cls.raw; },
        .StaticInitializer it => { variant = 10; first = it.file.raw; second = it.cls.raw; },
        .AccessorGetter it => { variant = 11; first = it.file.raw; second = it.member.raw; },
        .AccessorSetter it => { variant = 12; first = it.file.raw; second = it.member.raw; },
        .PrivateNameTest it => { variant = 13; first = it.file.raw; second = it.member.raw; },
        .ModuleRequest it => { variant = 14; first = it.file.raw; second = it.call.raw; },
        .CopiedGetter it => { variant = 15; first = it.file.raw; second = it.helper.raw; third = it.getter.raw; },
        .PrototypeMaker it => { variant = 16; first = it.file.raw; second = it.id.raw; },
        .ExportSetter it => { variant = 17; first = it.file.raw; second = it.call.raw; },
    }
    return joinRank(k.project, variant, [ first, second, third ]);
}

fn highWord(number: u64): u32 {
    return @as(u32, @truncate(number >> 32));
}

pub fn rankProgramLayoutKey(k: ProgramLayoutKey): u128 {
    let variant: u32 = 0;
    let words: [3]u32 = [ 0, 0, 0 ];
    switch (k.key) {
        .Class it => { variant = 0x000; words = [ it.file.raw, it.cls.raw, 0 ]; },
        .ConstructorFunction it => { variant = 0x100; words = [ it.file.raw, it.function.raw, 0 ]; },
        .Library => { variant = 0x200; },
        .ObjectType info => {
            const first = info.instantiation.words[0];
            const second = info.instantiation.words[1];
            switch (info.origin) {
                .Symbol it => { variant = 0x300; words = [ it.file.raw, it.id.raw, highWord(first) ]; },
                .TypeLiteral it => { variant = 0x301; words = [ it.file.raw, it.node.raw, highWord(first) ]; },
                .MappedType it => { variant = 0x302; words = [ it.file.raw, it.node.raw, highWord(first) ]; },
                .ObjectLiteral it => { variant = 0x303; words = [ it.file.raw, it.expression.raw, highWord(first) ]; },
                .Computed => { variant = 0x304; words = [ highWord(first), @as(u32, @truncate(first)), highWord(second) ]; },
            }
        },
        .UntypedLiteral info => {
            const first = info.members.words[0];
            variant = 0x400;
            words = [ info.file.raw, highWord(first), @as(u32, @truncate(first)) ];
        },
        .CreatedObject info => { variant = 0x500; words = [ info.file.raw, info.call, 0 ]; },
        .PrototypeMaker it => { variant = 0x501; words = [ it.file.raw, it.id.raw, 0 ]; },
        .Container it => { variant = 0x600; words = [ it.file.raw, it.id.raw, 0 ]; },
        .Environment info => { variant = 0x700; words = [ info.file.raw, info.environment, 0 ]; },
        .ModuleInstance file => { variant = 0x800; words = [ file.raw, 0, 0 ]; },
        .MorePrivateNames info => { variant = 0x900; words = [ info.cls.file.raw, info.cls.cls.raw, info.first.raw ]; },
    }
    return joinRank(k.project, variant, words);
}

pub fn rankProgramVariableKey(k: ProgramVariableKey): u128 {
    const declared = switch (k) {
        .Declared d => d,
        else => return @as(u128, orderOfVariant(k)) << 120,
    };
    let variant: u32 = 0;
    let first: u32 = 0;
    let second: u32 = 0;
    switch (declared.key) {
        .Symbol it => { variant = 0; first = it.file.raw; second = it.id.raw; },
        .SyntheticExport id => { variant = 1; first = id.raw; },
        .Copy id => { variant = 2; first = id.raw; },
        .ModuleExports file => { variant = 3; first = file.raw; },
        .InnerModuleExports it => { variant = 4; first = it.file.raw; second = it.function.raw; },
        .ClassSlot info => { variant = 5; first = info.cls.file.raw; second = info.cls.cls.raw; },
        .ModulePath info => { variant = 6; first = info.file.raw; second = @as(u32, @intFromEnum(info.variable)); },
        .PrivateState info => { variant = 7; first = info.state.file.raw; second = info.state.id.raw; },
        .RequiredAnswer it => { variant = 8; first = it.file.raw; second = it.id.raw; },
        .MockOf file => { variant = 10; first = file.raw; },
        .InstantiationState file => { variant = 11; first = file.raw; },
        .EnvironmentMadeAhead file => { variant = 12; first = file.raw; },
        .MockOfRuntimeModule => { variant = 13; },
        .RequiresMadeForOwnFile file => { variant = 14; first = file.raw; },
        .RequiresMadeForOtherFolders file => { variant = 15; first = file.raw; },
        .RequiresMadeForPaths file => { variant = 16; first = file.raw; },
        .InstanceOf file => { variant = 17; first = file.raw; },
        .InstanceAllocator file => { variant = 18; first = file.raw; },
        .HasSeveralInstances file => { variant = 19; first = file.raw; },
        .EvaluationMark file => { variant = 20; first = file.raw; },
        .AddedStatic it => { variant = 21; first = it.file.raw; second = it.id.raw; },
        .PrototypeMaker it => { variant = 22; first = it.file.raw; second = it.id.raw; },
    }
    return joinRank(declared.project, variant, [ first, second, 0 ]);
}
