// Source: bun-v1.5.0 src/aot/ir/tests/builder.rs | Eco: decouple

import declared from "../declared.cp";
import gen from "../generated.cp";
import ids from "../ids.cp";
import types from "../types.cp";

pub const DeclaredType = declared.DeclaredType;
pub const FunctionFlags = gen.FunctionFlags;
pub const Opcode = gen.Opcode;
pub const TerminatorKind = gen.TerminatorKind;
pub const BlockId = ids.BlockId;
pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;
pub const VariableId = ids.VariableId;
pub const ABSENT_WORD = ids.ABSENT_WORD;
pub const TypeTable = types.TypeTable;

pub const MAX_SPARE_VALUES: usize = 4096;
pub const MAX_SPARE_FIELD_WORDS: usize = 8192;
pub const VALUE_HEAD_WORDS: usize = 2;

pub struct ValueEntry {
    id: ValueId,
    opcode: Opcode,
    position: u32?,
    word_start: usize,
    word_len: usize,
}

pub struct EdgeTarget {
    block: BlockId,
    arg_count: usize,
    arg0: ValueId?,
}

pub struct BlockEntry {
    id: BlockId,
    sealed: bool,
    open: bool,
    has_predecessors: bool,
    is_handler: bool,
    is_loop_header: bool,
    handler: BlockId?,
    first_parameter: ValueId,
    param_count: usize,
    terminator_kind: TerminatorKind?,
    terminator_position: u32?,
    terminator_field0: u32,
    terminator_has_field: bool,
    target_count: usize,
    target0: EdgeTarget?,
}

pub struct BuilderScratch {
    values: std.array_list.Managed(ValueEntry),
    words: std.array_list.Managed(u32),

    static fn init(allocator: std.mem.Allocator): BuilderScratch {
        return BuilderScratch{
            values: std.array_list.Managed(ValueEntry).init(allocator),
            words: std.array_list.Managed(u32).init(allocator),
        };
    }

    ~init() {
        _.values.deinit();
        _.words.deinit();
    }
}

pub struct BuiltBody {
    block_count: u32,
    value_count: u32,
    entry_terminator: TerminatorKind,
    entry_term_pos: u32?,
    entry_term_field0: u32,
    entry_target_count: usize,
}

pub struct FunctionBuilder {
    allocator: std.mem.Allocator,
    flags: FunctionFlags,
    captures_count: usize,
    params_count: usize,
    current_block_idx: usize,
    position: u32?,
    next_value_id: u32,
    values: std.array_list.Managed(ValueEntry),
    words: std.array_list.Managed(u32),
    blocks: std.array_list.Managed(BlockEntry),
    entry_param_types: std.array_list.Managed(TypeId?),
    var_values: std.array_list.Managed(ValueId?),

    static fn init(
        allocator: std.mem.Allocator,
        flags: FunctionFlags,
        captures: []const TypeId,
        params: []const TypeId,
        this_ty: TypeId,
    ): FunctionBuilder! {
        let b = FunctionBuilder{
            allocator: allocator,
            flags: flags,
            captures_count: captures.len,
            params_count: params.len,
            current_block_idx: 0,
            position: null,
            next_value_id: 0,
            values: std.array_list.Managed(ValueEntry).init(allocator),
            words: std.array_list.Managed(u32).init(allocator),
            blocks: std.array_list.Managed(BlockEntry).init(allocator),
            entry_param_types: std.array_list.Managed(TypeId?).init(allocator),
            var_values: std.array_list.Managed(ValueId?).init(allocator),
        };
        for (c of captures) {
            b.entry_param_types.append(c)?;
            b.next_value_id += 1;
        }
        if (flags.contains(FunctionFlags.HAS_THIS)) {
            b.entry_param_types.append(this_ty)?;
            b.next_value_id += 1;
        }
        if (flags.contains(FunctionFlags.HAS_CALLEE)) {
            b.entry_param_types.append(TypeTable.FUNCTION)?;
            b.next_value_id += 1;
        }
        if (flags.contains(FunctionFlags.HAS_NEW_TARGET)) {
            b.entry_param_types.append(TypeTable.ANYTHING)?;
            b.next_value_id += 1;
        }
        if (flags.contains(FunctionFlags.HAS_ARGUMENT_COUNT)) {
            b.entry_param_types.append(TypeTable.UINT32)?;
            b.next_value_id += 1;
        }
        for (p of params) {
            b.entry_param_types.append(p)?;
            b.next_value_id += 1;
        }
        if (flags.contains(FunctionFlags.HAS_HIDDEN_REST)) {
            b.entry_param_types.append(TypeTable.ARRAY)?;
            b.next_value_id += 1;
        }
        b.blocks.append(BlockEntry{
            id: BlockId.new(0),
            sealed: true,
            open: true,
            has_predecessors: true,
            is_handler: false,
            is_loop_header: false,
            handler: null,
            first_parameter: ValueId.new(0),
            param_count: b.entry_param_types.items.len,
            terminator_kind: null,
            terminator_position: null,
            terminator_field0: ABSENT_WORD,
            terminator_has_field: false,
            target_count: 0,
            target0: null,
        })?;
        return b;
    }

    ~init() {
        _.values.deinit();
        _.words.deinit();
        _.blocks.deinit();
        _.entry_param_types.deinit();
        _.var_values.deinit();
    }

    fn currentBlock(): BlockId {
        return BlockId.new(_.current_block_idx);
    }

    fn isOpen(): bool {
        return _.blocks.items[_.current_block_idx].open;
    }

    fn isUnreachable(): bool {
        const blk = _.blocks.items[_.current_block_idx];
        if (!blk.open) return true;
        return blk.sealed && !blk.has_predecessors;
    }

    fn createBlock(*_, handler: BlockId?): BlockId! {
        const idx = _.blocks.items.len;
        _.blocks.append(BlockEntry{
            id: BlockId.new(idx),
            sealed: false,
            open: true,
            has_predecessors: false,
            is_handler: false,
            is_loop_header: false,
            handler: handler,
            first_parameter: ValueId.new(_.next_value_id),
            param_count: 0,
            terminator_kind: null,
            terminator_position: null,
            terminator_field0: ABSENT_WORD,
            terminator_has_field: false,
            target_count: 0,
            target0: null,
        })?;
        return BlockId.new(idx);
    }

    fn createCatchHandler(*_): BlockId! {
        const id = _.createBlock(null)?;
        _.blocks.items[id.index()].is_handler = true;
        _.blocks.items[id.index()].has_predecessors = true;
        return id;
    }

    fn addParameter(*_, block: BlockId): ValueId! {
        const blk = &_.blocks.items[block.index()];
        if (blk.is_handler) return error.HandlerHasVariableParamsOnly;
        if (blk.sealed || blk.has_predecessors) return error.ExplicitParamAfterEdge;
        const vid = ValueId.new(_.next_value_id);
        _.next_value_id += 1;
        blk.param_count += 1;
        return vid;
    }

    fn seal(*_, block: BlockId) {
        _.blocks.items[block.index()].sealed = true;
    }

    fn switchTo(*_, block: BlockId) {
        _.current_block_idx = block.index();
    }

    fn declareLoopHeader(*_, header: BlockId)! {
        if (_.blocks.items[header.index()].sealed) return error.LoopHeaderAfterSeal;
        _.blocks.items[header.index()].is_loop_header = true;
    }

    fn emit(*_, op: Opcode, field_words: []const u32): ValueId! {
        if (op == .Add && field_words.len != 2) return error.InvalidWireForm;
        if (op == .Strcat && (field_words.len == 0 || field_words[0] + 1 > field_words.len)) {
            return error.InvalidWireForm;
        }
        if (!_.isOpen()) return error.EmittedIntoClosedBlock;
        const start = _.words.items.len;
        let i: usize = 0;
        while (i < VALUE_HEAD_WORDS) : (i += 1) {
            _.words.append(0)?;
        }
        for (w of field_words) {
            _.words.append(w)?;
        }
        const vid = ValueId.new(_.next_value_id);
        _.next_value_id += 1;
        _.values.append(ValueEntry{
            id: vid,
            opcode: op,
            position: _.position,
            word_start: start,
            word_len: VALUE_HEAD_WORDS + field_words.len,
        })?;
        return vid;
    }

    fn jump(*_, target: BlockId, arg: ValueId?)! {
        const cur = &_.blocks.items[_.current_block_idx];
        if (!cur.open) return;
        if (cur.sealed && !cur.has_predecessors) {
            cur.open = false;
            cur.terminator_kind = .Unreachable;
            cur.target_count = 0;
            return;
        }
        if (target.index() == 0) return error.EdgeToEntryBlock;
        const dst = &_.blocks.items[target.index()];
        if (dst.is_handler) return error.EdgeToHandlerBlock;
        if (dst.sealed) return error.EdgeToSealedBlock;
        const supplied: usize = if (arg != null) 1 else 0;
        if (supplied != dst.param_count) return error.EdgeArgumentCountMismatch;
        dst.has_predecessors = true;
        cur.open = false;
        cur.terminator_kind = .Jump;
        cur.terminator_position = _.position;
        cur.target_count = 1;
        cur.target0 = EdgeTarget{ block: target, arg_count: supplied, arg0: arg };
    }

    fn returnValue(*_, val: ValueId?) {
        const cur = &_.blocks.items[_.current_block_idx];
        if (!cur.open) return;
        cur.open = false;
        cur.terminator_kind = .Return;
        cur.terminator_position = _.position;
        cur.terminator_has_field = true;
        if (v := val) {
            cur.terminator_field0 = v.raw;
        } else {
            cur.terminator_field0 = ABSENT_WORD;
        }
    }

    fn terminateBranch(*_, fields: []const u32)! {
        if (fields.len == 0) return error.InvalidWireForm;
        _.blocks.items[_.current_block_idx].open = false;
        _.blocks.items[_.current_block_idx].terminator_kind = .Branch;
    }

    fn finish(*_): BuiltBody! {
        for (blk of _.blocks.items) {
            if (!blk.sealed) return error.UnsealedBlock;
        }
        const entry = _.blocks.items[0];
        const term = entry.terminator_kind ?? TerminatorKind.Unreachable;
        return BuiltBody{
            block_count: @intCast(_.blocks.items.len),
            value_count: _.next_value_id,
            entry_terminator: term,
            entry_term_pos: entry.terminator_position,
            entry_term_field0: entry.terminator_field0,
            entry_target_count: entry.target_count,
        };
    }
}

pub fn testEntryParametersAndFlags(allocator: std.mem.Allocator)! {
    const flags = FunctionFlags.HAS_THIS
        .merge(FunctionFlags.HAS_NEW_TARGET)
        .merge(FunctionFlags.HAS_ARGUMENT_COUNT)
        .merge(FunctionFlags.HAS_HIDDEN_REST);
    const caps: [2]TypeId = [ TypeTable.BOOLEAN, TypeTable.SYMBOL ];
    const params: [2]TypeId = [ TypeTable.NUMBER, TypeTable.STRING ];
    let b = FunctionBuilder.init(allocator, flags, caps[0..], params[0..], TypeTable.OBJECT)?;
    std.testing.expectEqual(@as(usize, 8), b.entry_param_types.items.len)?;
    std.testing.expectEqual(@as(u32, 0), b.currentBlock().raw)?;
    std.testing.expect(b.isOpen())?;
    std.testing.expect(!b.isUnreachable())?;
    std.testing.expectEqual(@as(TypeId?, TypeTable.BOOLEAN), b.entry_param_types.items[0])?;
    std.testing.expectEqual(@as(TypeId?, TypeTable.OBJECT), b.entry_param_types.items[2])?;
    std.testing.expectEqual(@as(TypeId?, TypeTable.UINT32), b.entry_param_types.items[4])?;
    std.testing.expectEqual(@as(TypeId?, TypeTable.ARRAY), b.entry_param_types.items[7])?;

    const single_param: [1]TypeId = [ TypeTable.NUMBER ];
    const empty_caps: [0]TypeId = undefined;
    let plain = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], single_param[0..], TypeTable.ANYTHING)?;
    std.testing.expectEqual(@as(usize, 1), plain.entry_param_types.items.len)?;
}

pub fn testEmitPositionAndTerminators(allocator: std.mem.Allocator)! {
    const any_param: [1]TypeId = [ TypeTable.ANYTHING ];
    const empty_caps: [0]TypeId = undefined;
    let b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], any_param[0..], TypeTable.ANYTHING)?;
    std.testing.expect(b.position == null)?;
    const empty_u32: [0]u32 = undefined;
    const call_w: [1]u32 = [ 0 ];
    const u = b.emit(.Undefined, empty_u32[0..0])?;
    b.position = 7;
    const called = b.emit(.Call, call_w[0..])?;
    b.returnValue(called);
    const body = b.finish()?;
    std.testing.expectEqual(@as(u32, 1), u.raw)?;
    std.testing.expectEqual(@as(u32, 2), called.raw)?;
    std.testing.expectEqual(TerminatorKind.Return, body.entry_terminator)?;
    std.testing.expectEqual(@as(u32?, 7), body.entry_term_pos)?;
    std.testing.expectEqual(@as(u32, 2), body.entry_term_field0)?;

    let empty_b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], empty_caps[0..0], TypeTable.ANYTHING)?;
    empty_b.returnValue(null);
    const empty_body = empty_b.finish()?;
    std.testing.expectEqual(ABSENT_WORD, empty_body.entry_term_field0)?;

    let open_b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], empty_caps[0..0], TypeTable.ANYTHING)?;
    const open_body = open_b.finish()?;
    std.testing.expectEqual(TerminatorKind.Unreachable, open_body.entry_terminator)?;
}

pub fn testJumpDeadBlockAndHandlers(allocator: std.mem.Allocator)! {
    const num_param: [1]TypeId = [ TypeTable.NUMBER ];
    const empty_caps: [0]TypeId = undefined;
    let b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], num_param[0..], TypeTable.ANYTHING)?;
    const blk = b.createBlock(null)?;
    const param = b.addParameter(blk)?;
    std.testing.expect(!b.blocks.items[blk.index()].has_predecessors)?;
    b.jump(blk, ValueId.new(0))?;
    std.testing.expect(b.blocks.items[blk.index()].has_predecessors)?;
    b.seal(blk);
    b.switchTo(blk);
    b.returnValue(param);
    const body = b.finish()?;
    std.testing.expectEqual(@as(u32, 2), body.block_count)?;
    std.testing.expectEqual(@as(usize, 1), body.entry_target_count)?;

    let dead_b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], empty_caps[0..0], TypeTable.ANYTHING)?;
    const dead = dead_b.createBlock(null)?;
    const target = dead_b.createBlock(null)?;
    dead_b.switchTo(dead);
    std.testing.expect(!dead_b.isUnreachable())?;
    dead_b.seal(dead);
    std.testing.expect(dead_b.isOpen() && dead_b.isUnreachable())?;
    dead_b.jump(target, null)?;
    std.testing.expect(!dead_b.isOpen())?;
    std.testing.expectEqual(@as(TerminatorKind?, .Unreachable), dead_b.blocks.items[dead.index()].terminator_kind)?;
    std.testing.expect(!dead_b.blocks.items[target.index()].has_predecessors)?;

    let handler_b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], empty_caps[0..0], TypeTable.ANYTHING)?;
    const handler = handler_b.createCatchHandler()?;
    const covered = handler_b.createBlock(handler)?;
    const uncovered = handler_b.createBlock(null)?;
    std.testing.expect(handler_b.blocks.items[covered.index()].handler != null)?;
    std.testing.expect(handler_b.blocks.items[uncovered.index()].handler == null)?;
    std.testing.expect(handler_b.blocks.items[handler.index()].has_predecessors)?;
}

pub fn testBuilderDebugAssertions(allocator: std.mem.Allocator)! {
    const empty_caps: [0]TypeId = undefined;
    let b = FunctionBuilder.init(allocator, FunctionFlags.NONE, empty_caps[0..0], empty_caps[0..0], TypeTable.ANYTHING)?;
    const empty_u32: [0]u32 = undefined;
    const w1: [1]u32 = [ 0 ];
    const w3: [3]u32 = [ 0, 0, 0 ];
    const w_str: [2]u32 = [ 2, 0 ];
    std.testing.expectError(error.InvalidWireForm, b.emit(.Add, w1[0..]))?;
    std.testing.expectError(error.InvalidWireForm, b.emit(.Add, w3[0..]))?;
    std.testing.expectError(error.InvalidWireForm, b.emit(.Strcat, w_str[0..]))?;
    std.testing.expectError(error.InvalidWireForm, b.terminateBranch(empty_u32[0..0]))?;

    const blk = b.createBlock(null)?;
    b.seal(blk);
    std.testing.expectError(error.ExplicitParamAfterEdge, b.addParameter(blk))?;
    std.testing.expectError(error.EdgeToSealedBlock, b.jump(blk, null))?;
    std.testing.expectError(error.LoopHeaderAfterSeal, b.declareLoopHeader(blk))?;
    std.testing.expectError(error.EdgeToEntryBlock, b.jump(BlockId.new(0), null))?;

    const handler = b.createCatchHandler()?;
    std.testing.expectError(error.HandlerHasVariableParamsOnly, b.addParameter(handler))?;
    std.testing.expectError(error.EdgeToHandlerBlock, b.jump(handler, null))?;

    const unsealed = b.createBlock(null)?;
    * = b.addParameter(unsealed)?;
    std.testing.expectError(error.EdgeArgumentCountMismatch, b.jump(unsealed, null))?;
    std.testing.expectError(error.UnsealedBlock, b.finish())?;
}
