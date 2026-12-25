// Source: bun-v1.5.0 src/aot/ir/testing.rs | Eco: decouple

import ids from "./ids.cp";
import declared from "./declared.cp";

pub const BlockId = ids.BlockId;
pub const LayoutId = ids.LayoutId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const DeclaredType = declared.DeclaredType;

pub const TYPE_NUMBER: TypeId = TypeId{ raw: 1 };
pub const TYPE_STRING: TypeId = TypeId{ raw: 2 };

pub const FLAG_NONE: u32 = 0;
pub const FLAG_IS_ASYNC: u32 = 1;

pub struct TestFunction {
    flags: u32,
    this_type: DeclaredType,
    parameters: std.array_list.Managed(DeclaredType),
    results: std.array_list.Managed(DeclaredType),
    captures_len: usize,
    block_count: u32,
    value_count: u32,
    code: std.array_list.Managed(u32),

    ~init() {
        _.parameters.deinit();
        _.results.deinit();
        _.code.deinit();
    }
}

pub fn layout(index: usize): LayoutId {
    return LayoutId{ raw: @as(u32, @intCast(index)) };
}

pub fn stringId(index: usize): StringId {
    return StringId{ raw: @as(u32, @intCast(index)) };
}

pub fn functionWithParameters(allocator: std.mem.Allocator, flags: u32, parameters: []const TypeId): TestFunction! {
    let params = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer params.deinit();
    for (ty of parameters) {
        let dt = DeclaredType.untyped();
        dt.ty = ty;
        params.append(dt)?;
    }
    let results = std.array_list.Managed(DeclaredType).init(allocator);
    errdefer results.deinit();
    results.append(DeclaredType.untyped())?;
    return TestFunction{
        flags: flags,
        this_type: DeclaredType.untyped(),
        parameters: move params,
        results: move results,
        captures_len: 0,
        block_count: 0,
        value_count: 0,
        code: std.array_list.Managed(u32).init(allocator),
    };
}

pub fn testFunctionWithParametersDeclaresHeaderOnly(allocator: std.mem.Allocator)! {
    const parameters: [2]TypeId = [ TYPE_NUMBER, TYPE_STRING ];
    const function = functionWithParameters(allocator, FLAG_IS_ASYNC, parameters[0..])?;
    std.testing.expectEqual(FLAG_IS_ASYNC, function.flags)?;
    std.testing.expectEqual(@as(usize, 2), function.parameters.items.len)?;
    std.testing.expectEqual(TYPE_NUMBER.raw, function.parameters.items[0].ty.raw)?;
    std.testing.expectEqual(TYPE_STRING.raw, function.parameters.items[1].ty.raw)?;
    std.testing.expectEqual(@as(usize, 1), function.results.items.len)?;
    std.testing.expectEqual(@as(usize, 0), function.captures_len)?;
    std.testing.expectEqual(@as(usize, 0), function.code.items.len)?;
}

pub fn testBuildFunctionFinishesFilledBody(allocator: std.mem.Allocator)! {
    const parameters: [1]TypeId = [ TYPE_NUMBER ];
    let function = functionWithParameters(allocator, FLAG_NONE, parameters[0..])?;
    function.block_count = 1;
    function.value_count = 1;
    function.code.append(1)?;
    std.testing.expectEqual(@as(usize, 1), function.parameters.items.len)?;
    std.testing.expectEqual(TYPE_NUMBER.raw, function.parameters.items[0].ty.raw)?;
    std.testing.expectEqual(@as(u32, 1), function.block_count)?;
    std.testing.expectEqual(@as(u32, 1), function.value_count)?;
    std.testing.expect(function.code.items.len > 0)?;
}
