// Source: bun-v1.5.0 src/aot/ir/entry_parameters.rs | Eco: standalone

import gen from "./generated.cp";
import ids from "./ids.cp";
import types from "./types.cp";

pub const EntryParameter = gen.EntryParameter;
pub const Function = gen.Function;
pub const TypeId = ids.TypeId;
pub const TypeTable = types.TypeTable;

pub struct EntryPosition {
    kind: EntryParameter,
    index: u32,

    static fn new(kind: EntryParameter, index: u32): EntryPosition {
        return EntryPosition{ kind: kind, index: index };
    }

    static fn single(kind: EntryParameter): EntryPosition {
        return EntryPosition{ kind: kind, index: 0 };
    }

    fn eql(other: EntryPosition): bool {
        return _.kind == other.kind && _.index == other.index;
    }
}

fn entryParameterCountOf(func: Function, kind: EntryParameter): usize {
    return switch (kind) {
        .Capture => func.captures.items.len,
        .Parameter => func.parameters.items.len,
        else => if (func.flags.contains(kind.presentWith())) @as(usize, 1) else @as(usize, 0),
    };
}

pub fn entryParameterCount(func: Function): usize {
    let count: usize = 0;
    for (kind of EntryParameter.ALL) {
        count += entryParameterCountOf(func, kind);
    }
    return count;
}

pub fn entryParameter(func: Function, index: usize): EntryPosition? {
    let first: usize = 0;
    for (kind of EntryParameter.ALL) {
        const count = entryParameterCountOf(func, kind);
        if (index < first + count) {
            return EntryPosition.new(kind, @intCast(index - first));
        }
        first += count;
    }
    return null;
}

pub fn entryParameterIndex(func: Function, position: EntryPosition): usize? {
    let first: usize = 0;
    for (kind of EntryParameter.ALL) {
        const count = entryParameterCountOf(func, kind);
        if (kind == position.kind) {
            const idx = @as(usize, position.index);
            if (idx < count) return first + idx;
            return null;
        }
        first += count;
    }
    return null;
}

pub fn entryParameterType(func: Function, position: EntryPosition): TypeId {
    const idx = @as(usize, position.index);
    return switch (position.kind) {
        .Capture => func.captures.items[idx].ty,
        .This => func.this_type.ty,
        .Callee => TypeTable.FUNCTION,
        .NewTarget => TypeTable.ANYTHING,
        .ArgumentCount => TypeTable.UINT32,
        .Parameter => func.parameters.items[idx].ty,
        .HiddenRest => TypeTable.ARRAY,
    };
}
