// Source: bun-v1.5.0 src/aot/ir/keys.rs | Eco: standalone

import builtins from "../builtins/mod.cp";
import modules from "../modules/mod.cp";
import sema_aot from "../../sema/check/aot/queries.cp";
import sema_bind from "../../sema/bind/runtime.cp";
import sema_hir from "../../sema/check/aot/queries.cp";
import sema_program from "../../sema/check/aot/class_shape.cp";

pub const CommonJsVariable = sema_bind.CommonJsVariable;
pub const ClassDeclaration = sema_aot.ClassDeclaration;
pub const ClassRef = sema_aot.ClassRef;
pub const FunctionRef = sema_aot.FunctionRef;
pub const ObjectOrigin = sema_aot.ObjectOrigin;
pub const TypeIdentity = sema_aot.TypeIdentity;
pub const ExprId = sema_hir.ExprId;
pub const FnId = sema_hir.FnId;
pub const MemberId = sema_hir.MemberId;
pub const FileId = sema_program.FileId;
pub const Sym = sema_program.Sym;
pub const RuntimeModule = builtins.RuntimeModule;
pub const SyntheticExportId = modules.SyntheticExportId;

pub struct FileMemberKey {
    file: FileId,
    member: MemberId,
}

pub struct FileCallKey {
    file: FileId,
    call: ExprId,
}

pub struct CopiedGetterKey {
    file: FileId,
    helper: FnId,
    getter: FnId,
}

pub union(enum) FunctionKey {
    ModuleBody: FileId,
    WrappedModuleBody: FileId,
    FacadeBody: FileId,
    CheckBody: FileId,
    Instantiation: FileId,
    Source: FunctionRef,
    Signature: FunctionRef,
    ClassSignature: ClassRef,
    ImplicitConstructor: ClassRef,
    InstanceInitializer: ClassRef,
    StaticInitializer: ClassRef,
    AccessorGetter: FileMemberKey,
    AccessorSetter: FileMemberKey,
    PrivateNameTest: FileMemberKey,
    ModuleRequest: FileCallKey,
    CopiedGetter: CopiedGetterKey,
    PrototypeMaker: Sym,
    ExportSetter: FileCallKey,

    fn homeFile(): FileId {
        return switch (_) {
            .ModuleBody file => file,
            .WrappedModuleBody file => file,
            .FacadeBody file => file,
            .CheckBody file => file,
            .Instantiation file => file,
            .AccessorGetter info => info.file,
            .AccessorSetter info => info.file,
            .PrivateNameTest info => info.file,
            .ModuleRequest info => info.file,
            .CopiedGetter info => info.file,
            .ExportSetter info => info.file,
            .PrototypeMaker variable => variable.file,
            .Source function => function.file,
            .Signature function => function.file,
            .ClassSignature cls => cls.file,
            .ImplicitConstructor cls => cls.file,
            .InstanceInitializer cls => cls.file,
            .StaticInitializer cls => cls.file,
        };
    }

    fn eql(other: FunctionKey): bool {
        return std.meta.eql(_, other);
    }
}

pub struct ObjectTypeKey {
    origin: ObjectOrigin,
    instantiation: TypeIdentity,
}

pub struct UntypedLiteralKey {
    file: FileId,
    members: TypeIdentity,
}

pub struct CreatedObjectKey {
    file: FileId,
    call: u32,
}

pub struct EnvironmentKey {
    file: FileId,
    environment: u32,
}

pub struct MorePrivateNamesKey {
    cls: ClassRef,
    first: MemberId,
}

pub union(enum) LayoutKey {
    Class: ClassRef,
    ConstructorFunction: FunctionRef,
    Library: ClassDeclaration,
    ObjectType: ObjectTypeKey,
    UntypedLiteral: UntypedLiteralKey,
    CreatedObject: CreatedObjectKey,
    PrototypeMaker: Sym,
    Container: Sym,
    Environment: EnvironmentKey,
    ModuleInstance: FileId,
    MorePrivateNames: MorePrivateNamesKey,

    fn hasUnitedDefinitions(): bool {
        return switch (_) {
            .ObjectType info => switch (info.origin) {
                .Computed => true,
                else => false,
            },
            else => false,
        };
    }

    fn differsInFilesAlone(other: LayoutKey): bool {
        return switch (_) {
            .ObjectType a => switch (other) {
                .ObjectType b => switch (a.origin) {
                    .Computed => switch (b.origin) {
                        .Computed => a.instantiation.words[0] == b.instantiation.words[0],
                        else => false,
                    },
                    else => false,
                },
                else => false,
            },
            .UntypedLiteral a => switch (other) {
                .UntypedLiteral b => std.meta.eql(a.file, b.file) && a.members.words[0] == b.members.words[0],
                else => false,
            },
            else => false,
        };
    }

    fn homeFile(): FileId? {
        return switch (_) {
            .Class cls => cls.file,
            .MorePrivateNames info => info.cls.file,
            .ConstructorFunction function => function.file,
            .Library => null,
            .ObjectType info => switch (info.origin) {
                .Symbol symbol => symbol.file,
                .TypeLiteral lit => lit.file,
                .MappedType mapped => mapped.file,
                .ObjectLiteral lit => lit.file,
                .Computed => null,
            },
            .UntypedLiteral info => info.file,
            .CreatedObject info => info.file,
            .Environment info => info.file,
            .ModuleInstance file => file,
            .Container symbol => symbol.file,
            .PrototypeMaker symbol => symbol.file,
        };
    }

    fn eql(other: LayoutKey): bool {
        return std.meta.eql(_, other);
    }
}

pub union(enum) ClassSlot {
    ClassObject,
    ClassToken,
    ComputedKey: MemberId,
    StaticField: MemberId,
    PrivateMethod: MemberId,
    DecoratorState,
    TokenOfMorePrivateNames: MemberId,

    fn eql(other: ClassSlot): bool {
        return std.meta.eql(_, other);
    }
}

pub enum PrivateStatePart: u8 {
    Collection,
    Token,
}

pub struct ClassSlotKey {
    cls: ClassRef,
    slot: ClassSlot,
}

pub struct ModulePathKey {
    file: FileId,
    variable: CommonJsVariable,
}

pub struct PrivateStateKey {
    state: Sym,
    part: PrivateStatePart,
}

pub union(enum) VariableKey {
    Symbol: Sym,
    SyntheticExport: SyntheticExportId,
    Copy: SyntheticExportId,
    ModuleExports: FileId,
    InnerModuleExports: FunctionRef,
    ClassSlot: ClassSlotKey,
    ModulePath: ModulePathKey,
    PrivateState: PrivateStateKey,
    RequiredAnswer: Sym,
    MockOf: FileId,
    InstantiationState: FileId,
    EnvironmentMadeAhead: FileId,
    MockOfRuntimeModule: RuntimeModule,
    RequiresMadeForOwnFile: FileId,
    RequiresMadeForOtherFolders: FileId,
    RequiresMadeForPaths: FileId,
    InstanceOf: FileId,
    InstanceAllocator: FileId,
    HasSeveralInstances: FileId,
    EvaluationMark: FileId,
    AddedStatic: Sym,
    PrototypeMaker: Sym,

    fn homeFile(): FileId? {
        return switch (_) {
            .Symbol symbol => symbol.file,
            .ClassSlot info => info.cls.file,
            .ModuleExports file => file,
            .ModulePath info => info.file,
            .MockOf file => file,
            .InstantiationState file => file,
            .EvaluationMark file => file,
            .RequiresMadeForOwnFile file => file,
            .RequiresMadeForOtherFolders file => file,
            .RequiresMadeForPaths file => file,
            .EnvironmentMadeAhead file => file,
            .InstanceOf file => file,
            .InstanceAllocator file => file,
            .HasSeveralInstances file => file,
            .InnerModuleExports callback => callback.file,
            .PrivateState info => info.state.file,
            .RequiredAnswer holder => holder.file,
            .AddedStatic symbol => symbol.file,
            .PrototypeMaker symbol => symbol.file,
            .SyntheticExport => null,
            .Copy => null,
            .MockOfRuntimeModule => null,
        };
    }

    fn eql(other: VariableKey): bool {
        return std.meta.eql(_, other);
    }
}

pub fn runKeysSelfTests(
    file: FileId,
    other_file: FileId,
    member: MemberId,
    identity: TypeIdentity,
    symbol: Sym,
    cls: ClassRef,
    function: FunctionRef,
    expr_id: ExprId,
    fn1: FnId,
    fn2: FnId,
    synth_id: SyntheticExportId,
) {
    const fn_keys: [17]FunctionKey = [
        FunctionKey{ ModuleBody: file },
        FunctionKey{ WrappedModuleBody: file },
        FunctionKey{ FacadeBody: file },
        FunctionKey{ CheckBody: file },
        FunctionKey{ Instantiation: file },
        FunctionKey{ Source: function },
        FunctionKey{ Signature: function },
        FunctionKey{ ClassSignature: cls },
        FunctionKey{ ImplicitConstructor: cls },
        FunctionKey{ InstanceInitializer: cls },
        FunctionKey{ StaticInitializer: cls },
        FunctionKey{ AccessorGetter: FileMemberKey{ file: file, member: member } },
        FunctionKey{ AccessorSetter: FileMemberKey{ file: file, member: member } },
        FunctionKey{ PrivateNameTest: FileMemberKey{ file: file, member: member } },
        FunctionKey{ ModuleRequest: FileCallKey{ file: file, call: expr_id } },
        FunctionKey{ CopiedGetter: CopiedGetterKey{ file: file, helper: fn1, getter: fn2 } },
        FunctionKey{ ExportSetter: FileCallKey{ file: file, call: expr_id } },
    ];
    for (key of fn_keys) {
        std.debug.assert(std.meta.eql(key.homeFile(), file));
    }

    const layout_keys: [7]LayoutKey = [
        LayoutKey{ Class: cls },
        LayoutKey{ ConstructorFunction: function },
        LayoutKey{ UntypedLiteral: UntypedLiteralKey{ file: file, members: identity } },
        LayoutKey{ Container: symbol },
        LayoutKey{ Environment: EnvironmentKey{ file: file, environment: 0 } },
        LayoutKey{ ModuleInstance: file },
        LayoutKey{ MorePrivateNames: MorePrivateNamesKey{ cls: cls, first: member } },
    ];
    for (key of layout_keys) {
        std.debug.assert(std.meta.eql(key.homeFile(), file));
    }
    const computed = LayoutKey{
        ObjectType: ObjectTypeKey{
            origin: .Computed,
            instantiation: identity,
        },
    };
    std.debug.assert(computed.homeFile() == null);
    std.debug.assert(computed.hasUnitedDefinitions());

    const slots: [7]ClassSlot = [
        .ClassObject,
        .ClassToken,
        ClassSlot{ ComputedKey: member },
        ClassSlot{ StaticField: member },
        ClassSlot{ PrivateMethod: member },
        .DecoratorState,
        ClassSlot{ TokenOfMorePrivateNames: member },
    ];
    for (slot of slots) {
        const vk = VariableKey{ ClassSlot: ClassSlotKey{ cls: cls, slot: slot } };
        std.debug.assert(std.meta.eql(vk.homeFile(), file));
    }
    std.debug.assert(std.meta.eql((VariableKey{ Symbol: symbol }).homeFile(), file));
    std.debug.assert(std.meta.eql((VariableKey{ ModuleExports: file }).homeFile(), file));
    std.debug.assert(std.meta.eql((VariableKey{ InnerModuleExports: function }).homeFile(), file));
    std.debug.assert(std.meta.eql((VariableKey{ RequiredAnswer: symbol }).homeFile(), file));
    std.debug.assert((VariableKey{ SyntheticExport: synth_id }).homeFile() == null);
    std.debug.assert((VariableKey{ Copy: synth_id }).homeFile() == null);

    const first_lit = LayoutKey{ UntypedLiteral: UntypedLiteralKey{ file: file, members: identity } };
    const second_lit = LayoutKey{ UntypedLiteral: UntypedLiteralKey{ file: other_file, members: identity } };
    std.debug.assert(!first_lit.eql(second_lit));
}
