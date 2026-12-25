// Source: bun-v1.5.0 src/aot/ir/references.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import builtins_id from "../builtins/id.cp";

pub const FunctionReferenceKind = gen.FunctionReferenceKind;
pub const ModuleReferenceKind = gen.ModuleReferenceKind;
pub const BuiltinId = builtins_id.BuiltinId;

pub const DataId = ids.DataId;
pub const EvalScopeId = ids.EvalScopeId;
pub const ExpectedResultId = ids.ExpectedResultId;
pub const FunctionId = ids.FunctionId;
pub const LayoutId = ids.LayoutId;
pub const ModuleFailureId = ids.ModuleFailureId;
pub const ModuleId = ids.ModuleId;
pub const PropertyKeyId = ids.PropertyKeyId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const TypeSiteId = ids.TypeSiteId;
pub const VariableId = ids.VariableId;

pub struct ModuleRef {
    id: ModuleId,
    role: ModuleReferenceKind,
}

pub struct FunctionRef {
    id: FunctionId,
    role: FunctionReferenceKind,
}

pub union(enum) ReferenceKind {
    String: void,
    PropertyKey: void,
    Type: void,
    TypeSite: void,
    ExpectedResult: void,
    Layout: void,
    Variable: void,
    Module: ModuleReferenceKind,
    ModuleFailure: void,
    EvalScope: void,
    Function: FunctionReferenceKind,
    Data: void,
    Builtin: void,
}

pub union(enum) Reference {
    String: StringId,
    PropertyKey: PropertyKeyId,
    Type: TypeId,
    TypeSite: TypeSiteId,
    ExpectedResult: ExpectedResultId,
    Layout: LayoutId,
    Variable: VariableId,
    Module: ModuleRef,
    ModuleFailure: ModuleFailureId,
    EvalScope: EvalScopeId,
    Function: FunctionRef,
    Data: DataId,
    Builtin: BuiltinId,

    static fn fromWord(kind: ReferenceKind, word: u32): Reference? {
        return switch (kind) {
            .String => Reference{ String: StringId.fromWord(word) },
            .PropertyKey => Reference{ PropertyKey: PropertyKeyId.fromWord(word) },
            .Type => Reference{ Type: TypeId.fromWord(word) },
            .TypeSite => Reference{ TypeSite: TypeSiteId.fromWord(word) },
            .ExpectedResult => Reference{ ExpectedResult: ExpectedResultId.fromWord(word) },
            .Layout => Reference{ Layout: LayoutId.fromWord(word) },
            .Variable => Reference{ Variable: VariableId.fromWord(word) },
            .Module role => Reference{ Module: ModuleRef{ id: ModuleId.fromWord(word), role: role } },
            .ModuleFailure => Reference{ ModuleFailure: ModuleFailureId.fromWord(word) },
            .EvalScope => Reference{ EvalScope: EvalScopeId.fromWord(word) },
            .Function role => Reference{ Function: FunctionRef{ id: FunctionId.fromWord(word), role: role } },
            .Data => Reference{ Data: DataId.fromWord(word) },
            .Builtin => blk: {
                if (b := BuiltinId.fromWire(word)) break :blk Reference{ Builtin: b };
                return null;
            },
        };
    }
}

pub struct IdMap {
    strings: []const StringId?,
    property_keys: []const PropertyKeyId?,
    types: []const TypeId?,
    type_sites: []const TypeSiteId?,
    expected_results: []const ExpectedResultId?,
    layouts: []const LayoutId?,
    variables: []const VariableId?,
    modules: []const ModuleId?,
    module_failures: []const ModuleFailureId?,
    eval_scopes: []const EvalScopeId?,
    functions: []const FunctionId?,
    data: []const DataId?,

    fn remapWord(kind: ReferenceKind, word: u32): u32 {
        return switch (kind) {
            .String => remapWordOf(StringId, word, _.strings),
            .PropertyKey => remapWordOf(PropertyKeyId, word, _.property_keys),
            .Type => remapWordOf(TypeId, word, _.types),
            .TypeSite => remapWordOf(TypeSiteId, word, _.type_sites),
            .ExpectedResult => remapWordOf(ExpectedResultId, word, _.expected_results),
            .Layout => remapWordOf(LayoutId, word, _.layouts),
            .Variable => remapWordOf(VariableId, word, _.variables),
            .Module => remapWordOf(ModuleId, word, _.modules),
            .ModuleFailure => remapWordOf(ModuleFailureId, word, _.module_failures),
            .EvalScope => remapWordOf(EvalScopeId, word, _.eval_scopes),
            .Function => remapWordOf(FunctionId, word, _.functions),
            .Data => remapWordOf(DataId, word, _.data),
            .Builtin => word,
        };
    }
}

fn panicOnMissingRecord(comptime I: type, id: I): noreturn {
    std.debug.panic("a record that is moved names one that the program lacks: {s} {d}", .{ @typeName(I), id.index() });
}

pub fn remap(comptime I: type, id: *I, map: []const I?) {
    const idx = id.index();
    if (idx >= map.len) panicOnMissingRecord(I, id.*);
    if (program_id := map[idx]) {
        id.* = program_id;
    } else {
        panicOnMissingRecord(I, id.*);
    }
}

pub fn remapOptional(comptime I: type, id: *I?, map: []const I?) {
    if (v := id.*) {
        let local = v;
        remap(I, &local, map);
        id.* = local;
    }
}

fn remapWordOf(comptime I: type, word: u32, map: []const I?): u32 {
    let id = I.fromWord(word);
    remap(I, &id, map);
    return id.toWord();
}
