// Source: bun-v1.5.0 src/aot/ir/tests/entry_parameters.rs | Eco: decouple

import declared from "../declared.cp";
import ep from "../entry_parameters.cp";
import gen from "../generated.cp";
import ids from "../ids.cp";
import types from "../types.cp";

pub const DeclaredType = declared.DeclaredType;
pub const EntryPosition = ep.EntryPosition;
pub const EntryParameter = gen.EntryParameter;
pub const Function = gen.Function;
pub const FunctionFlags = gen.FunctionFlags;
pub const TypeId = ids.TypeId;
pub const TypeTable = types.TypeTable;

fn makeFunction(allocator: std.mem.Allocator, flags: FunctionFlags, params: []const TypeId): Function! {
    let param_list = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer param_list.deinit();
    for (ty of params) {
        let dt = DeclaredType.untyped();
        dt.ty = ty;
        param_list.append(dt)?;
    }
    let captures = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer captures.deinit();
    let func = Function.empty(flags);
    func.parameters = param_list.toOwnedSlice()?;
    func.captures = captures.toOwnedSlice()?;
    return func;
}

fn createFunction(allocator: std.mem.Allocator, flags: FunctionFlags): Function! {
    const parameters: [2]TypeId = [ TypeTable.BOOLEAN, TypeTable.BIGINT ];
    const captures_ty: [2]TypeId = [ TypeTable.NUMBER, TypeTable.STRING ];
    let func = makeFunction(allocator, flags, parameters[0..])?;
    let cap_list = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer cap_list.deinit();
    for (ty of captures_ty) {
        let dt = DeclaredType.untyped();
        dt.ty = ty;
        cap_list.append(dt)?;
    }
    func.captures = cap_list.toOwnedSlice()?;
    let this_dt = DeclaredType.untyped();
    this_dt.ty = TypeTable.OBJECT;
    func.this_type = this_dt;
    return func;
}

fn createConstructor(allocator: std.mem.Allocator): Function! {
    return createFunction(allocator, FunctionFlags.HAS_THIS.merge(FunctionFlags.HAS_NEW_TARGET));
}

fn positionsOf(allocator: std.mem.Allocator, func: Function): std.array_list.Managed(EntryPosition)! {
    let out = std.array_list.Managed(EntryPosition).init(allocator);
    errdefer out.deinit();
    const count = ep.entryParameterCount(func);
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        if (pos := ep.entryParameter(func, idx)) {
            out.append(pos)?;
        } else {
            return error.MissingEntryParameter;
        }
    }
    return out;
}

pub fn testEntryParametersAreOrdered(allocator: std.mem.Allocator)! {
    const func = createFunction(allocator, FunctionFlags.ALL)?;
    const expected: [9]EntryPosition = [
        EntryPosition.init(.Capture, 0),
        EntryPosition.init(.Capture, 1),
        EntryPosition.single(.This),
        EntryPosition.single(.Callee),
        EntryPosition.single(.NewTarget),
        EntryPosition.single(.ArgumentCount),
        EntryPosition.init(.Parameter, 0),
        EntryPosition.init(.Parameter, 1),
        EntryPosition.single(.HiddenRest),
    ];
    std.testing.expectEqual(expected.len, ep.entryParameterCount(func))?;
    let positions = positionsOf(allocator, func)?;
    defer positions.deinit();
    std.testing.expectEqualSlices(EntryPosition, expected[0..], positions.items)?;
    std.testing.expect(ep.entryParameter(func, expected.len) == null)?;
}

pub fn testParametersWithoutFlagAreAbsent(allocator: std.mem.Allocator)! {
    const expected: [6]EntryPosition = [
        EntryPosition.init(.Capture, 0),
        EntryPosition.init(.Capture, 1),
        EntryPosition.single(.This),
        EntryPosition.single(.NewTarget),
        EntryPosition.init(.Parameter, 0),
        EntryPosition.init(.Parameter, 1),
    ];
    const ctor = createConstructor(allocator)?;
    let ctor_pos = positionsOf(allocator, ctor)?;
    defer ctor_pos.deinit();
    std.testing.expectEqualSlices(EntryPosition, expected[0..], ctor_pos.items)?;

    const no_entry = FunctionFlags.IS_ASYNC.merge(FunctionFlags.IS_GENERATOR).merge(FunctionFlags.IS_SLOPPY).merge(FunctionFlags.HAS_REST_PARAMETER).merge(FunctionFlags.IS_CHECKED);
    const func = createFunction(allocator, no_entry)?;
    std.testing.expectEqual(@as(usize, 4), ep.entryParameterCount(func))?;
    let empty_params: [0]TypeId = undefined;
    const bare = makeFunction(allocator, FunctionFlags.EMPTY, empty_params[0..0])?;
    std.testing.expectEqual(@as(usize, 0), ep.entryParameterCount(bare))?;
}

pub fn testEntryParameterTypesFollowDeclarations(allocator: std.mem.Allocator)! {
    const func = createFunction(allocator, FunctionFlags.ALL)?;
    let positions = positionsOf(allocator, func)?;
    defer positions.deinit();
    const expected: [9]TypeId = [
        TypeTable.NUMBER, TypeTable.STRING, TypeTable.OBJECT,
        TypeTable.FUNCTION, TypeTable.ANYTHING, TypeTable.UINT32,
        TypeTable.BOOLEAN, TypeTable.BIGINT, TypeTable.ARRAY,
    ];
    std.testing.expectEqual(expected.len, positions.items.len)?;
    let i: usize = 0;
    while (i < expected.len) : (i += 1) {
        std.testing.expectEqual(expected[i].raw, ep.entryParameterType(func, positions.items[i]).raw)?;
    }
}

pub fn testUndeclaredThisIsAnything(allocator: std.mem.Allocator)! {
    let empty_params: [0]TypeId = undefined;
    const func = makeFunction(allocator, FunctionFlags.HAS_THIS, empty_params[0..0])?;
    const this_pos = EntryPosition.single(.This);
    const found = ep.entryParameter(func, 0);
    std.testing.expect(found != null)?;
    std.testing.expectEqual(this_pos, found.?)?;
    std.testing.expectEqual(TypeTable.ANYTHING.raw, ep.entryParameterType(func, this_pos).raw)?;
}

pub fn testEntryParameterIndexInvertsEntryParameter(allocator: std.mem.Allocator)! {
    const funcs: [2]Function = [
        createFunction(allocator, FunctionFlags.ALL)?,
        createConstructor(allocator)?,
    ];
    for (func of funcs) {
        let positions = positionsOf(allocator, func)?;
        defer positions.deinit();
        let i: usize = 0;
        while (i < positions.items.len) : (i += 1) {
            std.testing.expectEqual(@as(usize?, i), ep.entryParameterIndex(func, positions.items[i]))?;
        }
    }
}

pub fn testAbsentEntryParameterHasNoIndex(allocator: std.mem.Allocator)! {
    const ctor = createConstructor(allocator)?;
    std.testing.expect(ep.entryParameterIndex(ctor, EntryPosition.init(.Callee, 0)) == null)?;
    std.testing.expect(ep.entryParameterIndex(ctor, EntryPosition.init(.ArgumentCount, 0)) == null)?;
    std.testing.expect(ep.entryParameterIndex(ctor, EntryPosition.init(.HiddenRest, 0)) == null)?;
    std.testing.expect(ep.entryParameterIndex(ctor, EntryPosition.init(.Capture, 2)) == null)?;
    std.testing.expect(ep.entryParameterIndex(ctor, EntryPosition.init(.Parameter, 2)) == null)?;
    std.testing.expect(ep.entryParameterIndex(ctor, EntryPosition.init(.This, 1)) == null)?;

    const plain = createFunction(allocator, FunctionFlags.EMPTY)?;
    std.testing.expectEqual(@as(usize, 4), ep.entryParameterCount(plain))?;
    std.testing.expect(ep.entryParameterIndex(plain, EntryPosition.init(.This, 0)) == null)?;
    std.testing.expect(ep.entryParameterIndex(plain, EntryPosition.init(.NewTarget, 0)) == null)?;
    std.testing.expectEqual(@as(usize?, 2), ep.entryParameterIndex(plain, EntryPosition.init(.Parameter, 0)))?;
}

pub fn testSingleParameterIsPresentWithFlag(allocator: std.mem.Allocator)! {
    let empty_params: [0]TypeId = undefined;
    for (kind of EntryParameter.ALL) {
        const flag = kind.presentWith();
        if (flag.isEmpty()) continue;
        const func = makeFunction(allocator, flag, empty_params[0..0])?;
        let positions = positionsOf(allocator, func)?;
        defer positions.deinit();
        std.testing.expectEqual(@as(usize, 1), positions.items.len)?;
        std.testing.expectEqual(EntryPosition.single(kind), positions.items[0])?;
    }
}
