// Source: bun-v1.5.0 src/aot/ir/tests/references.rs | Eco: decouple

import refs from "../references.cp";

pub const BuiltinId = refs.BuiltinId;
pub const FunctionReferenceKind = refs.FunctionReferenceKind;
pub const ModuleReferenceKind = refs.ModuleReferenceKind;
pub const DataId = refs.DataId;
pub const EvalScopeId = refs.EvalScopeId;
pub const ExpectedResultId = refs.ExpectedResultId;
pub const FunctionId = refs.FunctionId;
pub const LayoutId = refs.LayoutId;
pub const ModuleFailureId = refs.ModuleFailureId;
pub const ModuleId = refs.ModuleId;
pub const PropertyKeyId = refs.PropertyKeyId;
pub const StringId = refs.StringId;
pub const TypeId = refs.TypeId;
pub const TypeSiteId = refs.TypeSiteId;
pub const VariableId = refs.VariableId;
pub const IdMap = refs.IdMap;
pub const Reference = refs.Reference;
pub const ReferenceKind = refs.ReferenceKind;

pub struct RefPair {
    kind: ReferenceKind,
    ref_val: Reference,
}

pub struct IdMapStorage {
    strings: std.array_list.Managed(StringId?),
    property_keys: std.array_list.Managed(PropertyKeyId?),
    types: std.array_list.Managed(TypeId?),
    type_sites: std.array_list.Managed(TypeSiteId?),
    expected_results: std.array_list.Managed(ExpectedResultId?),
    layouts: std.array_list.Managed(LayoutId?),
    variables: std.array_list.Managed(VariableId?),
    modules: std.array_list.Managed(ModuleId?),
    module_failures: std.array_list.Managed(ModuleFailureId?),
    eval_scopes: std.array_list.Managed(EvalScopeId?),
    functions: std.array_list.Managed(FunctionId?),
    data: std.array_list.Managed(DataId?),

    static fn init(allocator: std.mem.Allocator, count: usize, step: usize): IdMapStorage! {
        let storage = IdMapStorage{
            strings: std.array_list.Managed(StringId?).init(allocator),
            property_keys: std.array_list.Managed(PropertyKeyId?).init(allocator),
            types: std.array_list.Managed(TypeId?).init(allocator),
            type_sites: std.array_list.Managed(TypeSiteId?).init(allocator),
            expected_results: std.array_list.Managed(ExpectedResultId?).init(allocator),
            layouts: std.array_list.Managed(LayoutId?).init(allocator),
            variables: std.array_list.Managed(VariableId?).init(allocator),
            modules: std.array_list.Managed(ModuleId?).init(allocator),
            module_failures: std.array_list.Managed(ModuleFailureId?).init(allocator),
            eval_scopes: std.array_list.Managed(EvalScopeId?).init(allocator),
            functions: std.array_list.Managed(FunctionId?).init(allocator),
            data: std.array_list.Managed(DataId?).init(allocator),
        };
        let i: usize = 0;
        while (i < count) : (i += 1) {
            const base = @as(u32, @intCast(i));
            const s = @as(u32, @intCast(step));
            storage.strings.append(StringId{ raw: base + s * 1 })?;
            storage.property_keys.append(PropertyKeyId{ raw: base + s * 2 })?;
            storage.types.append(TypeId{ raw: base + s * 3 })?;
            storage.type_sites.append(TypeSiteId{ raw: base + s * 4 })?;
            storage.expected_results.append(ExpectedResultId{ raw: base + s * 5 })?;
            storage.layouts.append(LayoutId{ raw: base + s * 6 })?;
            storage.variables.append(VariableId{ raw: base + s * 7 })?;
            storage.modules.append(ModuleId{ raw: base + s * 8 })?;
            storage.module_failures.append(ModuleFailureId{ raw: base + s * 9 })?;
            storage.eval_scopes.append(EvalScopeId{ raw: base + s * 10 })?;
            storage.functions.append(FunctionId{ raw: base + s * 11 })?;
            storage.data.append(DataId{ raw: base + s * 12 })?;
        }
        return move storage;
    }

    ~init() {
        _.strings.deinit();
        _.property_keys.deinit();
        _.types.deinit();
        _.type_sites.deinit();
        _.expected_results.deinit();
        _.layouts.deinit();
        _.variables.deinit();
        _.modules.deinit();
        _.module_failures.deinit();
        _.eval_scopes.deinit();
        _.functions.deinit();
        _.data.deinit();
    }

    fn asIdMap(): IdMap {
        return IdMap{
            strings: _.strings.items,
            property_keys: _.property_keys.items,
            types: _.types.items,
            type_sites: _.type_sites.items,
            expected_results: _.expected_results.items,
            layouts: _.layouts.items,
            variables: _.variables.items,
            modules: _.modules.items,
            module_failures: _.module_failures.items,
            eval_scopes: _.eval_scopes.items,
            functions: _.functions.items,
            data: _.data.items,
        };
    }
}

const WORD: u32 = 3;

fn referencesOfWord(allocator: std.mem.Allocator): std.array_list.Managed(RefPair)! {
    let out = std.array_list.Managed(RefPair).init(allocator);
    errdefer out.deinit();
    out.append(RefPair{ kind: .String, ref_val: Reference{ .String = StringId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .PropertyKey, ref_val: Reference{ .PropertyKey = PropertyKeyId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .Type, ref_val: Reference{ .Type = TypeId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .TypeSite, ref_val: Reference{ .TypeSite = TypeSiteId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .ExpectedResult, ref_val: Reference{ .ExpectedResult = ExpectedResultId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .Layout, ref_val: Reference{ .Layout = LayoutId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .Variable, ref_val: Reference{ .Variable = VariableId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .ModuleFailure, ref_val: Reference{ .ModuleFailure = ModuleFailureId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .EvalScope, ref_val: Reference{ .EvalScope = EvalScopeId{ raw: WORD } } })?;
    out.append(RefPair{ kind: .Data, ref_val: Reference{ .Data = DataId{ raw: WORD } } })?;
    for (role of ModuleReferenceKind.ALL) {
        out.append(RefPair{
            kind: ReferenceKind{ .Module = role },
            ref_val: Reference{ .Module = refs.ModuleRef{ id: ModuleId{ raw: WORD }, role: role } },
        })?;
    }
    for (role of FunctionReferenceKind.ALL) {
        out.append(RefPair{
            kind: ReferenceKind{ .Function = role },
            ref_val: Reference{ .Function = refs.FunctionRef{ id: FunctionId{ raw: WORD }, role: role } },
        })?;
    }
    const builtin = BuiltinId.from_wire(WORD).?;
    out.append(RefPair{ kind: .Builtin, ref_val: Reference{ .Builtin = builtin } })?;
    return out;
}

fn sliceOf(kind: ReferenceKind): usize? {
    switch (kind) {
        .String => return 0,
        .PropertyKey => return 1,
        .Type => return 2,
        .TypeSite => return 3,
        .ExpectedResult => return 4,
        .Layout => return 5,
        .Variable => return 6,
        .Module => return 7,
        .ModuleFailure => return 8,
        .EvalScope => return 9,
        .Function => return 10,
        .Data => return 11,
        .Builtin => return null,
    }
}

pub fn testFromWordGivesTheReferenceOfTheKind(allocator: std.mem.Allocator)! {
    let list = referencesOfWord(allocator)?;
    defer list.deinit();
    std.testing.expectEqual(@as(usize, 17), list.items.len)?;
    for (pair of list.items) {
        const found = Reference.fromWord(pair.kind, WORD);
        std.testing.expect(found != null)?;
        std.testing.expectEqual(pair.ref_val, found.?)?;
    }
}

pub fn testBuiltinWordPastTableIsNoReference()! {
    const last = BuiltinId.COUNT - 1;
    const found = Reference.fromWord(.Builtin, last);
    std.testing.expect(found != null)?;
    std.testing.expect(Reference.fromWord(.Builtin, BuiltinId.COUNT) == null)?;
    std.testing.expect(Reference.fromWord(.Builtin, std.math.maxInt(u32)) == null)?;
}

pub fn testRemapReplacesIdByMapEntry()! {
    const map: [3]LayoutId? = [ LayoutId{ raw: 7 }, null, LayoutId{ raw: 0 } ];
    let first = LayoutId{ raw: 0 };
    refs.remap(LayoutId, &first, map[0..]);
    std.testing.expectEqual(@as(u32, 7), first.raw)?;
    let last = LayoutId{ raw: 2 };
    refs.remap(LayoutId, &last, map[0..]);
    std.testing.expectEqual(@as(u32, 0), last.raw)?;
}

pub fn testRemapOptionalKeepsAbsentId()! {
    const map: [1]StringId? = [ StringId{ raw: 4 } ];
    let present: StringId? = StringId{ raw: 0 };
    refs.remapOptional(StringId, &present, map[0..]);
    std.testing.expect(present != null)?;
    std.testing.expectEqual(@as(u32, 4), present.?.raw)?;
    let absent: StringId? = null;
    refs.remapOptional(StringId, &absent, map[0..]);
    std.testing.expect(absent == null)?;
    let empty_map: [0]StringId? = undefined;
    refs.remapOptional(StringId, &absent, empty_map[0..0]);
    std.testing.expect(absent == null)?;
}

pub fn testRemapWordUsesSliceOfKind(allocator: std.mem.Allocator)! {
    const storage = IdMapStorage.init(allocator, @as(usize, WORD) + 1, 10)?;
    const id_map = storage.asIdMap();
    let list = referencesOfWord(allocator)?;
    defer list.deinit();
    for (pair of list.items) {
        const offset: u32 = if (sl := sliceOf(pair.kind)) @as(u32, @intCast(10 * (sl + 1))) else 0;
        std.testing.expectEqual(WORD + offset, id_map.remapWord(pair.kind, WORD))?;
    }
}

pub fn testRemapWordKeepsBuiltinPastEverySlice(allocator: std.mem.Allocator)! {
    const storage = IdMapStorage.init(allocator, 0, 0)?;
    const word = BuiltinId.COUNT - 1;
    std.testing.expectEqual(word, storage.asIdMap().remapWord(.Builtin, word))?;
}
