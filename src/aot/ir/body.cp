// Source: bun-v1.5.0 src/aot/ir/body.rs | Eco: standalone

import body_decode from "./body_decode.cp";
import body_walk from "./body_walk.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";
import references from "./references.cp";

pub const Body = gen.Body;
pub const BlockFrequency = gen.BlockFrequency;
pub const BlockRole = gen.BlockRole;
pub const InternalErrorKind = gen.InternalErrorKind;
pub const Opcode = gen.Opcode;
pub const TerminatorKind = gen.TerminatorKind;
pub const BlockId = ids.BlockId;
pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;
pub const IdMap = references.IdMap;
pub const Reference = references.Reference;
pub const ReferenceKind = references.ReferenceKind;
pub const WELL_FORMED: string = "the stream is well formed";

pub struct Words {
    slice: []const u32,
    static fn fromSlice(slice: []const u32): Words { return Words{ slice: slice }; }
    fn get(at: usize): u32? { return if (at < _.slice.len) _.slice[at] else null; }
    fn len(): usize { return _.slice.len; }
}

pub struct MutWords {
    slice: []u32,
    static fn fromSlice(slice: []u32): MutWords { return MutWords{ slice: slice }; }
    fn get(at: usize): u32? { return if (at < _.slice.len) _.slice[at] else null; }
    fn set(*_, at: usize, value: u32) { _.slice[at] = value; }
    fn len(): usize { return _.slice.len; }
}

pub union(enum) FieldWord {
    Operand,
    Reference: ReferenceKind,
    fn eql(other: FieldWord): bool {
        return switch (_) {
            .Operand => switch (other) { .Operand => true, .Reference => false },
            .Reference kind => switch (other) { .Operand => false, .Reference ok => kind == ok },
        };
    }
}

pub struct StreamError {
    kind: InternalErrorKind,
    block: BlockId?,
    value: ValueId?,
    fn eql(other: StreamError): bool {
        if (_.kind != other.kind) return false;
        const b_eq = if (a := _.block) (if (b := other.block) a.toWord() == b.toWord() else false) else other.block == null;
        if (!b_eq) return false;
        return if (a := _.value) (if (b := other.value) a.toWord() == b.toWord() else false) else other.value == null;
    }
}

pub union(enum) StreamCheckResult {
    Ok,
    Err: StreamError,
    fn isOk(): bool { return switch (_) { .Ok => true, .Err => false }; }
}

pub struct BlockIter {
    rest: []const u32,
    next_id: u32,
    block_count: u32,
    next_value: u32,
    fn next(*_): BlockView? {
        if (_.next_id >= _.block_count) return null;
        const id = BlockId.fromWord(_.next_id);
        _.next_id += 1;
        const decoded = switch (body_decode.readBlock(_.rest, id, _.next_value)) {
            .Ok pair => pair,
            .Err => @panic(WELL_FORMED),
        };
        _.rest = decoded.rest;
        _.next_value = decoded.block.firstValue().toWord() + decoded.block.value_count;
        return decoded.block;
    }
}

pub fn bodyBlocks(body: Body): BlockIter {
    return BlockIter{ rest: body.code.items, next_id: 0, block_count: body.block_count, next_value: 0 };
}

pub fn checkBodyStream(body: Body): StreamCheckResult {
    let rest: []const u32 = body.code.items;
    let next_value: u32 = 0;
    let id: u32 = 0;
    while (id < body.block_count) : (id += 1) {
        const decoded = switch (body_decode.readBlock(rest, BlockId.fromWord(id), next_value)) {
            .Ok pair => pair,
            .Err stream_err => return StreamCheckResult{ Err: stream_err },
        };
        rest = decoded.rest;
        next_value = decoded.block.firstValue().toWord() + decoded.block.value_count;
    }
    if (rest.len == 0 && next_value == body.value_count) return .Ok;
    return StreamCheckResult{ Err: StreamError{ kind: .ListOutOfBounds, block: null, value: null } };
}

pub fn forEachBodyReference(body: Body, ctx: auto, comptime visit: fn (@TypeOf(ctx), Reference)) {
    const words = body.code.items;
    const State = struct {
        words: []const u32,
        ctx: @TypeOf(ctx),
        fn onField(st: *@This(), field: FieldWord, at: usize) {
            switch (field) {
                .Operand => {},
                .Reference kind => {
                    if (item_ref := Reference.fromWord(kind, st.words[at])) visit(st.ctx, item_ref);
                },
            }
        }
    };
    let state = State{ words: words, ctx: ctx };
    body_walk.walkBody(words, body.block_count, &state, State.onField);
}

pub fn remapBodyIds(body: *Body, map: IdMap) {
    const words = body.code.items;
    const State = struct {
        words: []u32,
        map: IdMap,
        fn onField(st: *@This(), field: FieldWord, at: usize) {
            switch (field) {
                .Operand => {},
                .Reference kind => { st.words[at] = st.map.remapWord(kind, st.words[at]); },
            }
        }
    };
    let state = State{ words: words, map: map };
    body_walk.walkBodyMut(words, body.block_count, &state, State.onField);
}

pub struct ParameterTypeIter {
    words: []const u32,
    index: usize,
    fn len(): usize { return _.words.len - _.index; }
    fn next(*_): (TypeId?)? {
        if (_.index >= _.words.len) return null;
        const word = _.words[_.index];
        _.index += 1;
        return ids.optionalIdFromWord(TypeId, word);
    }
}

pub struct ValueIter {
    rest: []const u32,
    next_value: u32,
    fn next(*_): ValueView? {
        if (_.rest.len == 0) return null;
        const id = ValueId.fromWord(_.next_value);
        const decoded = switch (body_decode.readValue(_.rest, id)) {
            .Ok pair => pair,
            .Err => @panic(WELL_FORMED),
        };
        _.rest = decoded.rest;
        _.next_value += 1;
        return decoded.value;
    }
}

pub struct BlockView {
    id: BlockId,
    first_parameter: ValueId,
    role: BlockRole,
    frequency: BlockFrequency,
    subject: ValueId?,
    parameter_types: []const u32,
    handler: []const u32,
    value_count: u32,
    values: []const u32,
    terminator: []const u32,
    fn parameterCount(): usize { return _.parameter_types.len; }
    fn parameterTypes(): ParameterTypeIter { return ParameterTypeIter{ words: _.parameter_types, index: 0 }; }
    fn firstValue(): ValueId {
        return ValueId.fromWord(_.first_parameter.toWord() + @as(u32, @intCast(_.parameter_types.len)));
    }
    fn valueCount(): usize { return @as(usize, _.value_count); }
    fn handlerView(): TargetView? {
        if (_.handler.len == 0) return null;
        const decoded = switch (body_decode.readTarget(_.handler)) {
            .Ok pair => pair,
            .Err => @panic(WELL_FORMED),
        };
        return decoded.target;
    }
    fn valuesIter(): ValueIter { return ValueIter{ rest: _.values, next_value: _.firstValue().toWord() }; }
    fn terminatorView(): TerminatorView {
        const decoded = switch (body_decode.readTerminator(_.terminator)) {
            .Ok pair => pair,
            .Err => @panic(WELL_FORMED),
        };
        return decoded.terminator;
    }
}

pub struct ValueView {
    id: ValueId,
    opcode: Opcode,
    position: u32?,
    second_position: u32?,
    fields: []const u32,
}

pub struct TargetIter {
    rest: []const u32,
    fn next(*_): TargetView? {
        if (_.rest.len == 0) return null;
        const decoded = switch (body_decode.readTarget(_.rest)) {
            .Ok pair => pair,
            .Err => @panic(WELL_FORMED),
        };
        _.rest = decoded.rest;
        return decoded.target;
    }
}

pub struct TerminatorView {
    kind: TerminatorKind,
    position: u32?,
    fields: []const u32,
    target_count: u32,
    targets: []const u32,
    fn targetCount(): usize { return @as(usize, _.target_count); }
    fn targetsIter(): TargetIter { return TargetIter{ rest: _.targets }; }
}

pub struct ArgumentIter {
    words: []const u32,
    index: usize,
    fn len(): usize { return _.words.len - _.index; }
    fn next(*_): ValueId? {
        if (_.index >= _.words.len) return null;
        const word = _.words[_.index];
        _.index += 1;
        return ValueId.fromWord(word);
    }
}

pub struct TargetView {
    block: BlockId,
    arguments: []const u32,
    proofs: []const u32,
    fn argumentsIter(): ArgumentIter { return ArgumentIter{ words: _.arguments, index: 0 }; }
}
