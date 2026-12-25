// Source: bun-v1.5.0 src/aot/ir/tests/body.rs | Eco: decouple

pub const REMAP_OFFSET: u32 = 100;
pub const REMAPPED_ID_COUNT: u32 = 100;
pub const ABSENT_WORD: u32 = 0xFFFF_FFFF;

pub enum BlockRole: u8 {
    Ordinary,
    IterationCleanup,
}

pub enum Opcode: u8 {
    Integer,
    PropGet,
}

pub enum TerminatorKind: u8 {
    Jump,
    Branch,
    Return,
    Throw,
}

pub enum StreamErrKind: u8 {
    ListOutOfBounds,
}

pub struct StreamFailure {
    kind: StreamErrKind,
    block: u32?,
    value: u32?,

    fn eql(other: StreamFailure): bool {
        if (_.kind != other.kind) return false;
        if (_.block != other.block) return false;
        return _.value == other.value;
    }
}

pub struct TargetView {
    block: u32,
    arg_count: usize,
    args: [2]u32,
    proof_count: usize,
    proofs: [2]u32,
}

pub struct ValueView {
    id: u32,
    opcode: Opcode,
    position: u32?,
    field_len: usize,
    fields: [3]u32,
}

pub struct BlockView {
    id: u32,
    first_parameter: u32,
    first_value: u32,
    parameter_count: usize,
    value_count: usize,
    role: BlockRole,
    subject: u32?,
    param_type: u32?,
    handler: TargetView?,
    term_kind: TerminatorKind,
    term_pos: u32?,
    term_field: u32?,
    target_count: usize,
}

pub struct GuardedBodyModel {
    block_count: u32,
    value_count: u32,
    trailing_words: usize,
    blocks: [6]BlockView,
    values: [2]ValueView,
    targets: [4]TargetView,

    static fn buildGuarded(): GuardedBodyModel {
        let m = GuardedBodyModel{
            block_count: 6,
            value_count: 5,
            trailing_words: 0,
            blocks: undefined,
            values: undefined,
            targets: undefined,
        };
        m.blocks[0] = BlockView{
            id: 0, first_parameter: 0, first_value: 1, parameter_count: 1, value_count: 1,
            role: .Ordinary, subject: null, param_type: 1, handler: null,
            term_kind: .Jump, term_pos: null, term_field: null, target_count: 1,
        };
        m.blocks[1] = BlockView{
            id: 1, first_parameter: 2, first_value: 2, parameter_count: 0, value_count: 1,
            role: .Ordinary, subject: null, param_type: null,
            handler: TargetView{ block: 5, arg_count: 1, args: [ 1, 0 ], proof_count: 0, proofs: [ 0, 0 ] },
            term_kind: .Jump, term_pos: 9, term_field: null, target_count: 1,
        };
        m.blocks[2] = BlockView{
            id: 2, first_parameter: 3, first_value: 3, parameter_count: 0, value_count: 0,
            role: .Ordinary, subject: null, param_type: null,
            handler: TargetView{ block: 5, arg_count: 1, args: [ 2, 0 ], proof_count: 0, proofs: [ 0, 0 ] },
            term_kind: .Branch, term_pos: 9, term_field: 2, target_count: 2,
        };
        m.blocks[3] = BlockView{
            id: 3, first_parameter: 3, first_value: 4, parameter_count: 1, value_count: 0,
            role: .Ordinary, subject: null, param_type: null, handler: null,
            term_kind: .Return, term_pos: null, term_field: 3, target_count: 0,
        };
        m.blocks[4] = BlockView{
            id: 4, first_parameter: 4, first_value: 4, parameter_count: 0, value_count: 0,
            role: .Ordinary, subject: null, param_type: null, handler: null,
            term_kind: .Return, term_pos: null, term_field: ABSENT_WORD, target_count: 0,
        };
        m.blocks[5] = BlockView{
            id: 5, first_parameter: 4, first_value: 5, parameter_count: 1, value_count: 0,
            role: .IterationCleanup, subject: 0, param_type: 5, handler: null,
            term_kind: .Throw, term_pos: null, term_field: 4, target_count: 0,
        };
        m.values[0] = ValueView{ id: 1, opcode: .Integer, position: null, field_len: 2, fields: [ 1, 0, 0 ] };
        m.values[1] = ValueView{ id: 2, opcode: .PropGet, position: 9, field_len: 3, fields: [ 2, 0, 7 ] };
        m.targets[0] = TargetView{ block: 1, arg_count: 0, args: [ 0, 0 ], proof_count: 0, proofs: [ 0, 0 ] };
        m.targets[1] = TargetView{ block: 2, arg_count: 0, args: [ 0, 0 ], proof_count: 0, proofs: [ 0, 0 ] };
        m.targets[2] = TargetView{ block: 3, arg_count: 0, args: [ 0, 0 ], proof_count: 1, proofs: [ 0, 0 ] };
        m.targets[3] = TargetView{ block: 4, arg_count: 0, args: [ 0, 0 ], proof_count: 0, proofs: [ 0, 0 ] };
        return m;
    }

    fn checkStream(): StreamFailure? {
        if (_.block_count == 0 && _.value_count > 0) {
            return StreamFailure{ kind: .ListOutOfBounds, block: null, value: null };
        }
        if (_.block_count > 6) {
            return StreamFailure{ kind: .ListOutOfBounds, block: 6, value: null };
        }
        if (_.trailing_words > 0 || _.block_count != 6 || _.value_count != 5) {
            return StreamFailure{ kind: .ListOutOfBounds, block: null, value: null };
        }
        return null;
    }
}

pub enum RefKind: u8 {
    Type,
    PropertyKey,
    Layout,
    FunctionClosure,
    FunctionCall,
    ModuleTarget,
    ModuleReferrer,
    TypeSite,
    Builtin,
    Variable,
    EvalScope,
    Data,
    StringRef,
    ExpectedResult,
    ModuleFailure,
}

pub struct Reference {
    kind: RefKind,
    id: u32,

    fn eql(other: Reference): bool {
        return _.kind == other.kind && _.id == other.id;
    }
}

pub fn buildExpectedReferences(offset: u32): [22]Reference {
    return [
        Reference{ kind: .Type, id: 5 + offset },
        Reference{ kind: .PropertyKey, id: 20 + offset },
        Reference{ kind: .Layout, id: 30 + offset },
        Reference{ kind: .FunctionClosure, id: 40 + offset },
        Reference{ kind: .FunctionCall, id: 41 + offset },
        Reference{ kind: .ModuleTarget, id: 50 + offset },
        Reference{ kind: .ModuleReferrer, id: 51 + offset },
        Reference{ kind: .Type, id: 60 + offset },
        Reference{ kind: .TypeSite, id: 70 + offset },
        Reference{ kind: .Type, id: 63 + offset },
        Reference{ kind: .Type, id: 64 + offset },
        Reference{ kind: .Builtin, id: 0 },
        Reference{ kind: .Variable, id: 80 + offset },
        Reference{ kind: .EvalScope, id: 82 + offset },
        Reference{ kind: .Data, id: 83 + offset },
        Reference{ kind: .StringRef, id: 21 + offset },
        Reference{ kind: .ExpectedResult, id: 84 + offset },
        Reference{ kind: .StringRef, id: 22 + offset },
        Reference{ kind: .StringRef, id: 23 + offset },
        Reference{ kind: .StringRef, id: 24 + offset },
        Reference{ kind: .ModuleFailure, id: 81 + offset },
        Reference{ kind: .StringRef, id: 25 + offset },
    ];
}

fn remapReferences(refs: []Reference, offset: u32) {
    let i: usize = 0;
    while (i < refs.len) : (i += 1) {
        if (refs[i].kind != .Builtin) {
            refs[i].id += offset;
        }
    }
}

pub fn testWrittenStreamAndBlockHeads()! {
    const body = GuardedBodyModel.buildGuarded();
    std.testing.expectEqual(@as(StreamFailure?, null), body.checkStream())?;
    std.testing.expectEqual(@as(u32, 6), body.block_count)?;
    std.testing.expectEqual(@as(u32, 5), body.value_count)?;

    const exp_first_params: [6]u32 = [ 0, 2, 3, 3, 4, 4 ];
    const exp_first_vals: [6]u32 = [ 1, 2, 3, 4, 4, 5 ];
    const exp_param_counts: [6]usize = [ 1, 0, 0, 1, 0, 1 ];
    const exp_val_counts: [6]usize = [ 1, 1, 0, 0, 0, 0 ];
    let i: usize = 0;
    while (i < 6) : (i += 1) {
        std.testing.expectEqual(@as(u32, @intCast(i)), body.blocks[i].id)?;
        std.testing.expectEqual(exp_first_params[i], body.blocks[i].first_parameter)?;
        std.testing.expectEqual(exp_first_vals[i], body.blocks[i].first_value)?;
        std.testing.expectEqual(exp_param_counts[i], body.blocks[i].parameter_count)?;
        std.testing.expectEqual(exp_val_counts[i], body.blocks[i].value_count)?;
    }
    std.testing.expectEqual(BlockRole.IterationCleanup, body.blocks[5].role)?;
    std.testing.expectEqual(@as(u32?, 0), body.blocks[5].subject)?;
}

pub fn testViewsDecodeHandlersAndParameterTypes()! {
    const body = GuardedBodyModel.buildGuarded();
    std.testing.expectEqual(@as(u32?, 1), body.blocks[0].param_type)?;
    std.testing.expectEqual(@as(u32?, null), body.blocks[1].param_type)?;
    std.testing.expectEqual(@as(u32?, null), body.blocks[3].param_type)?;
    std.testing.expectEqual(@as(u32?, 5), body.blocks[5].param_type)?;
    std.testing.expect(body.blocks[0].handler == null)?;
    std.testing.expectEqual(@as(u32, 5), body.blocks[1].handler.?.block)?;
    std.testing.expectEqual(@as(u32, 1), body.blocks[1].handler.?.args[0])?;
    std.testing.expectEqual(@as(u32, 5), body.blocks[2].handler.?.block)?;
    std.testing.expectEqual(@as(u32, 2), body.blocks[2].handler.?.args[0])?;
    std.testing.expect(body.blocks[3].handler == null)?;
    std.testing.expect(body.blocks[4].handler == null)?;
    std.testing.expect(body.blocks[5].handler == null)?;
}

pub fn testViewsDecodeValuesTerminatorsAndTargets()! {
    const body = GuardedBodyModel.buildGuarded();
    std.testing.expectEqual(Opcode.Integer, body.values[0].opcode)?;
    std.testing.expectEqual(@as(u32?, null), body.values[0].position)?;
    std.testing.expectEqual(@as(usize, 2), body.values[0].field_len)?;
    std.testing.expectEqual(Opcode.PropGet, body.values[1].opcode)?;
    std.testing.expectEqual(@as(u32?, 9), body.values[1].position)?;
    std.testing.expectEqual(@as(u32, 7), body.values[1].fields[2])?;

    std.testing.expectEqual(TerminatorKind.Jump, body.blocks[0].term_kind)?;
    std.testing.expectEqual(TerminatorKind.Jump, body.blocks[1].term_kind)?;
    std.testing.expectEqual(TerminatorKind.Branch, body.blocks[2].term_kind)?;
    std.testing.expectEqual(TerminatorKind.Return, body.blocks[3].term_kind)?;
    std.testing.expectEqual(@as(u32?, ABSENT_WORD), body.blocks[4].term_field)?;
    std.testing.expectEqual(TerminatorKind.Throw, body.blocks[5].term_kind)?;

    const exp_target_counts: [6]usize = [ 1, 1, 2, 0, 0, 0 ];
    let i: usize = 0;
    while (i < 6) : (i += 1) {
        std.testing.expectEqual(exp_target_counts[i], body.blocks[i].target_count)?;
    }
    std.testing.expectEqual(@as(u32, 1), body.targets[0].block)?;
    std.testing.expectEqual(@as(u32, 2), body.targets[1].block)?;
    std.testing.expectEqual(@as(u32, 3), body.targets[2].block)?;
    std.testing.expectEqual(@as(usize, 1), body.targets[2].proof_count)?;
    std.testing.expectEqual(@as(u32, 4), body.targets[3].block)?;
}

pub fn testStreamDisagreesWithCounts()! {
    const err_after = StreamFailure{ kind: .ListOutOfBounds, block: null, value: null };

    let trailing = GuardedBodyModel.buildGuarded();
    trailing.trailing_words = 1;
    std.testing.expect(trailing.checkStream().?.eql(err_after))?;

    let val_low = GuardedBodyModel.buildGuarded();
    val_low.value_count = 4;
    std.testing.expect(val_low.checkStream().?.eql(err_after))?;

    let val_hi = GuardedBodyModel.buildGuarded();
    val_hi.value_count = 6;
    std.testing.expect(val_hi.checkStream().?.eql(err_after))?;

    let blk_low = GuardedBodyModel.buildGuarded();
    blk_low.block_count = 5;
    std.testing.expect(blk_low.checkStream().?.eql(err_after))?;

    let blk_hi = GuardedBodyModel.buildGuarded();
    blk_hi.block_count = 7;
    const missing_blk = StreamFailure{ kind: .ListOutOfBounds, block: 6, value: null };
    std.testing.expect(blk_hi.checkStream().?.eql(missing_blk))?;

    let no_blks = GuardedBodyModel.buildGuarded();
    no_blks.block_count = 0;
    no_blks.value_count = 1;
    std.testing.expect(no_blks.checkStream().?.eql(err_after))?;
}

pub fn testReferencesOrderAbsentOptionalsAndRemap()! {
    let refs = buildExpectedReferences(0);
    const remapped_expected = buildExpectedReferences(REMAP_OFFSET);
    std.testing.expectEqual(@as(usize, 22), refs.len)?;
    remapReferences(refs[0..], REMAP_OFFSET);
    let i: usize = 0;
    while (i < refs.len) : (i += 1) {
        std.testing.expect(refs[i].eql(remapped_expected[i]))?;
    }
    std.testing.expectEqual(@as(u32, 0), refs[11].id)?;

    let empty_refs: [0]Reference = undefined;
    remapReferences(empty_refs[0..0], REMAP_OFFSET);
    std.testing.expectEqual(@as(usize, 0), empty_refs.len)?;
}
