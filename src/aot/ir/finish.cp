// Source: bun-v1.5.0 src/aot/ir/finish.rs | Eco: standalone

import body_mod from "./body.cp";
import builder_mod from "./builder.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";
import ssa_mod from "./ssa.cp";

pub const FieldWord = body_mod.FieldWord;
pub const BuilderScratch = builder_mod.BuilderScratch;
pub const ENTRY_BLOCK = builder_mod.ENTRY_BLOCK;
pub const FunctionBuilder = builder_mod.FunctionBuilder;
pub const HandlerRole = builder_mod.HandlerRole;
pub const IS_PARAMETER = builder_mod.IS_PARAMETER;
pub const MAX_SPARE_BLOCKS = builder_mod.MAX_SPARE_BLOCKS;
pub const MAX_SPARE_FIELD_WORDS = builder_mod.MAX_SPARE_FIELD_WORDS;
pub const MAX_SPARE_VALUES = builder_mod.MAX_SPARE_VALUES;
pub const NO_VALUE = builder_mod.NO_VALUE;
pub const PendingBlock = builder_mod.PendingBlock;
pub const PendingTarget = builder_mod.PendingTarget;
pub const PendingTerminator = builder_mod.PendingTerminator;
pub const PendingValue = builder_mod.PendingValue;
pub const RangeU32 = builder_mod.RangeU32;
pub const pushWords = builder_mod.pushWords;
pub const recycleVector = builder_mod.recycleVector;

pub const BlockHead = gen.BlockHead;
pub const BlockRole = gen.BlockRole;
pub const Body = gen.Body;
pub const Function = gen.Function;
pub const Opcode = gen.Opcode;
pub const ParameterHead = gen.ParameterHead;
pub const STANDS_IN_TAIL_POSITION = gen.STANDS_IN_TAIL_POSITION;
pub const TargetHead = gen.TargetHead;
pub const TerminatorHead = gen.TerminatorHead;
pub const TerminatorKind = gen.TerminatorKind;
pub const ValueHead = gen.ValueHead;
pub const WRITTEN_POSITION_FOLLOWS = gen.WRITTEN_POSITION_FOLLOWS;
pub const WRITTEN_POSITION_IS_FOR_CALLERS = gen.WRITTEN_POSITION_IS_FOR_CALLERS;

pub const BlockId = ids.BlockId;
pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;
pub const SsaState = ssa_mod.SsaState;
pub const UnreadName = ssa_mod.UnreadName;

const MARKS: u32 =
    WRITTEN_POSITION_FOLLOWS | STANDS_IN_TAIL_POSITION | WRITTEN_POSITION_IS_FOR_CALLERS;
const IS_LOOP_HEAD: u32 = @as(u32, 1) << 31;

struct StackEntry {
    block: BlockId,
    unvisited: u32,
}

pub struct FinishScratch {
    is_reached: std.array_list.Managed(bool),
    block_numbers: std.array_list.Managed(BlockId?),
    numbers: std.array_list.Managed(u32),
    order: std.array_list.Managed(BlockId),
    stack: std.array_list.Managed(StackEntry),
    incoming: std.array_list.Managed(u32),
    goes_on_in_target: std.array_list.Managed(bool),
    places: std.array_list.Managed(u32),
    last_passed_by: std.array_list.Managed(BlockId?),

    static fn init(allocator: std.mem.Allocator): FinishScratch {
        return FinishScratch{
            is_reached: std.array_list.Managed(bool).init(allocator),
            block_numbers: std.array_list.Managed(BlockId?).init(allocator),
            numbers: std.array_list.Managed(u32).init(allocator),
            order: std.array_list.Managed(BlockId).init(allocator),
            stack: std.array_list.Managed(StackEntry).init(allocator),
            incoming: std.array_list.Managed(u32).init(allocator),
            goes_on_in_target: std.array_list.Managed(bool).init(allocator),
            places: std.array_list.Managed(u32).init(allocator),
            last_passed_by: std.array_list.Managed(BlockId?).init(allocator),
        };
    }

    ~init() {
        _.is_reached.deinit();
        _.block_numbers.deinit();
        _.numbers.deinit();
        _.order.deinit();
        _.stack.deinit();
        _.incoming.deinit();
        _.goes_on_in_target.deinit();
        _.places.deinit();
        _.last_passed_by.deinit();
    }

    fn orderBlocks(
        *_,
        blocks: []PendingBlock,
        targets: []PendingTarget,
        values: []const PendingValue,
        lists: PendingLists,
    ): BodySize! {
        _.reachBlocks(blocks, targets)?;
        const passed = _.passByBlocks(blocks, targets, lists)?;
        switch (passed) {
            .No => {},
            .ByEveryEdge => {
                let write_idx: usize = 0;
                for (blk of _.order.items) {
                    if (_.last_passed_by.items[blk.index()] == null) {
                        _.order.items[write_idx] = blk;
                        write_idx += 1;
                    }
                }
                _.order.shrinkRetainingCapacity(write_idx);
            },
            .BySomeEdges => {
                _.reachBlocks(blocks, targets)?;
            },
        }
        const size = _.joinBlocks(blocks, targets, values, lists)?;
        _.block_numbers.clearRetainingCapacity();
        _.block_numbers.appendNTimes(null, blocks.len)?;
        let number: usize = 0;
        for (blk of _.order.items) {
            _.block_numbers.items[blk.index()] = BlockId.new(number);
            number += 1;
        }
        return size;
    }

    fn reachBlocks(*_, blocks: []PendingBlock, targets: []const PendingTarget)! {
        _.order.clearRetainingCapacity();
        _.is_reached.clearRetainingCapacity();
        _.is_reached.appendNTimes(false, blocks.len)?;
        _.is_reached.items[ENTRY_BLOCK.index()] = true;
        const entry_succ_count = addBlock(&blocks[ENTRY_BLOCK.index()], targets);
        _.stack.append(StackEntry{
            block: ENTRY_BLOCK,
            unvisited: entry_succ_count,
        })?;
        while (_.stack.items.len > 0) {
            const top_idx = _.stack.items.len - 1;
            if (_.stack.items[top_idx].unvisited == 0) {
                const done_block = _.stack.items[top_idx].block;
                _.order.append(done_block)?;
                * = _.stack.pop();
                continue;
            }
            const next_idx = _.stack.items[top_idx].unvisited - 1;
            _.stack.items[top_idx].unvisited = next_idx;
            const cur_block = _.stack.items[top_idx].block;
            const target = successor(&blocks[cur_block.index()], targets, @as(usize, next_idx));
            const was_reached = _.is_reached.items[target.index()];
            _.is_reached.items[target.index()] = true;
            if (!was_reached) {
                const unvisited = addBlock(&blocks[target.index()], targets);
                if (unvisited == 0) {
                    _.order.append(target)?;
                } else {
                    _.stack.append(StackEntry{
                        block: target,
                        unvisited: unvisited,
                    })?;
                }
            }
        }
        std.mem.reverse(BlockId, _.order.items);
    }

    fn passByBlocks(
        *_,
        blocks: []const PendingBlock,
        targets: []PendingTarget,
        lists: PendingLists,
    ): PassedBy! {
        if (_.order.items.len == 1) {
            return PassedBy.No;
        }
        _.places.clearRetainingCapacity();
        _.places.appendNTimes(0, blocks.len)?;
        let place_idx: u32 = 0;
        for (blk of _.order.items) {
            _.places.items[blk.index()] = place_idx;
            place_idx += 1;
        }
        _.incoming.clearRetainingCapacity();
        _.incoming.appendNTimes(0, blocks.len)?;
        for (id of _.order.items) {
            const place = _.places.items[id.index()];
            const blk = &blocks[id.index()];
            for (t of targetsOf(blk, targets)) {
                const ti = t.block.index();
                if (place < _.places.items[ti]) {
                    _.incoming.items[ti] += 1;
                } else {
                    _.incoming.items[ti] |= IS_LOOP_HEAD;
                }
            }
            if (h := blk.handlerEdge()) {
                const hi = h.block.index();
                if (place < _.places.items[hi]) {
                    _.incoming.items[hi] += 1;
                } else {
                    _.incoming.items[hi] |= IS_LOOP_HEAD;
                }
            }
        }
        _.last_passed_by.clearRetainingCapacity();
        _.last_passed_by.appendNTimes(null, blocks.len)?;
        let is_any_passed_by = false;
        let is_any_handled = false;
        let rev_i = _.order.items.len;
        while (rev_i > 0) {
            rev_i -= 1;
            const id = _.order.items[rev_i];
            if (id.eql(ENTRY_BLOCK)) continue;
            const blk = &blocks[id.index()];
            const term = terminatorOf(blk);
            const own_targets = targetsOf(blk, targets);
            if (term.kind != TerminatorKind.Jump || own_targets.len != 1) {
                continue;
            }
            let target_ref = &own_targets[0];
            if (blk.value_count != 0
                || blk.landing != null
                || _.places.items[target_ref.block.index()] <= _.places.items[id.index()]
                || !hasSameHandler(blk, &blocks[target_ref.block.index()], lists))
            {
                continue;
            }
            const last_opt = _.last_passed_by.items[target_ref.block.index()];
            if (last := last_opt) {
                target_ref = firstTargetOf(&blocks[last.index()], targets);
            }
            const edges_down = _.incoming.items[target_ref.block.index()];
            if ((edges_down & IS_LOOP_HEAD) != 0) {
                continue;
            }
            if (parameterCount(blk) != 0
                && (blk.covering != null
                    || edges_down < 2
                    || handsOnParameter(blk, target_ref, lists)))
            {
                continue;
            }
            _.last_passed_by.items[id.index()] = last_opt ?? id;
            is_any_passed_by = true;
            if (blk.covering != null) {
                is_any_handled = true;
            }
        }
        _.incoming.clearRetainingCapacity();
        if (!is_any_passed_by) {
            return PassedBy.No;
        }

        _.incoming.appendNTimes(0, blocks.len)?;
        let is_any_moved = false;
        for (id of _.order.items) {
            const own = terminatorOf(&blocks[id.index()]).targets;
            let any_passed = false;
            let p = own.start;
            while (p < own.end) : (p += 1) {
                if (_.last_passed_by.items[targets[@as(usize, p)].block.index()] != null) {
                    any_passed = true;
                    break;
                }
            }
            if (!any_passed) continue;

            p = own.start;
            while (p < own.end) : (p += 1) {
                const end_blk = endOfTarget(blocks, targets, _.last_passed_by.items, p);
                _.incoming.items[end_blk.index()] += 1;
            }
            p = own.start;
            while (p < own.end) : (p += 1) {
                const passed = targets[@as(usize, p)].block;
                if (last := _.last_passed_by.items[passed.index()]) {
                    const moved = firstTargetOf(&blocks[last.index()], targets).*;
                    std.debug.assert(_.last_passed_by.items[moved.block.index()] == null);
                    if (_.incoming.items[moved.block.index()] > 1) {
                        continue;
                    }
                    targets[@as(usize, p)] = moved;
                    is_any_moved = true;
                }
            }
            p = own.start;
            while (p < own.end) : (p += 1) {
                const end_blk = endOfTarget(blocks, targets, _.last_passed_by.items, p);
                _.incoming.items[end_blk.index()] = 0;
            }
        }
        _.incoming.clearRetainingCapacity();
        if (!is_any_moved) {
            return PassedBy.No;
        }
        if (is_any_handled) {
            return PassedBy.BySomeEdges;
        }
        for (id of _.order.items) {
            if (_.last_passed_by.items[id.index()] != null) continue;
            const blk = &blocks[id.index()];
            for (t of targetsOf(blk, targets)) {
                if (_.last_passed_by.items[t.block.index()] != null) {
                    return PassedBy.BySomeEdges;
                }
            }
            if (h := blk.handlerEdge()) {
                if (_.last_passed_by.items[h.block.index()] != null) {
                    return PassedBy.BySomeEdges;
                }
            }
        }
        return PassedBy.ByEveryEdge;
    }

    fn joinBlocks(
        *_,
        blocks: []const PendingBlock,
        targets: []const PendingTarget,
        values: []const PendingValue,
        lists: PendingLists,
    ): BodySize! {
        let size = BodySize{ value_count: 0, word_count: 0 };
        _.incoming.clearRetainingCapacity();
        _.incoming.appendNTimes(0, blocks.len)?;
        _.goes_on_in_target.clearRetainingCapacity();
        _.goes_on_in_target.appendNTimes(false, blocks.len)?;
        for (id of _.order.items) {
            const blk = &blocks[id.index()];
            size.value_count += @as(u32, @intCast(parameterCount(blk))) + blk.value_count;
            size.word_count += blockLength(blk, targets);
            for (t of targetsOf(blk, targets)) {
                _.incoming.items[t.block.index()] += 1;
            }
            if (h := blk.handlerEdge()) {
                _.incoming.items[h.block.index()] += 1;
            }
        }
        let is_any_joined = false;
        for (id of _.order.items) {
            const blk = &blocks[id.index()];
            const term = terminatorOf(blk);
            const own_targets = targetsOf(blk, targets);
            if (term.kind != TerminatorKind.Jump || own_targets.len != 1) {
                continue;
            }
            const target = &own_targets[0];
            const next_blk = &blocks[target.block.index()];
            if (_.incoming.items[target.block.index()] != 1
                || next_blk.landing != null
                || !hasSameHandler(blk, next_blk, lists)
                || hasDeclaredParameter(next_blk, lists.values, values))
            {
                continue;
            }
            _.goes_on_in_target.items[id.index()] = true;
            _.incoming.items[target.block.index()] = 0;
            is_any_joined = true;
            const next_params = parameterCount(next_blk);
            size.value_count -= @as(u32, @intCast(next_params));
            const next_handler_len = if (h := next_blk.handlerEdge()) targetLength(h) else @as(usize, 0);
            size.word_count -= BlockHead.WORDS
                + next_params * ParameterHead.WORDS
                + next_handler_len
                + TerminatorHead.WORDS
                + term.fields.len()
                + targetLength(target);
        }
        if (is_any_joined) {
            let write_idx: usize = 0;
            for (blk of _.order.items) {
                if (blk.eql(ENTRY_BLOCK) || _.incoming.items[blk.index()] != 0) {
                    _.order.items[write_idx] = blk;
                    write_idx += 1;
                }
            }
            _.order.shrinkRetainingCapacity(write_idx);
        }
        return size;
    }

    fn recycle(move _): FinishScratch {
        return FinishScratch{
            is_reached: recycleVector(bool, move _.is_reached, MAX_SPARE_BLOCKS),
            block_numbers: recycleVector(BlockId?, move _.block_numbers, MAX_SPARE_BLOCKS),
            numbers: recycleVector(u32, move _.numbers, MAX_SPARE_VALUES),
            order: recycleVector(BlockId, move _.order, MAX_SPARE_BLOCKS),
            stack: recycleVector(StackEntry, move _.stack, MAX_SPARE_BLOCKS),
            incoming: recycleVector(u32, move _.incoming, MAX_SPARE_BLOCKS),
            goes_on_in_target: recycleVector(bool, move _.goes_on_in_target, MAX_SPARE_BLOCKS),
            places: recycleVector(u32, move _.places, MAX_SPARE_BLOCKS),
            last_passed_by: recycleVector(BlockId?, move _.last_passed_by, MAX_SPARE_BLOCKS),
        };
    }
}

fn endOfTarget(
    blocks: []const PendingBlock,
    targets: []const PendingTarget,
    last_passed_by: []const BlockId?,
    place: u32,
): BlockId {
    const blk = targets[@as(usize, place)].block;
    if (last := last_passed_by[blk.index()]) {
        return firstTargetOf(&blocks[last.index()], targets).block;
    }
    return blk;
}

struct BodySize {
    value_count: u32,
    word_count: usize,
}

enum PassedBy {
    No,
    ByEveryEdge,
    BySomeEdges,
}

struct UnchangedParameter {
    header: BlockId,
    parameter: ValueId,
    value: ValueId,
}

struct PendingLists {
    values: []const ValueId,
    words: []const u32,
}

struct HeaderEdge {
    header: BlockId,
    place: usize,
}

fn headerEdgeLessThan(ctx: void, a: HeaderEdge, b: HeaderEdge): bool {
    * = ctx;
    return a.header.index() < b.header.index();
}

fn unreadNameLessThan(ctx: void, a: UnreadName, b: UnreadName): bool {
    * = ctx;
    return a.narrowed.index() < b.narrowed.index();
}

pub struct FinishResult {
    func: Function,
    scratch: BuilderScratch,
}

pub fn finish(move builder: FunctionBuilder): FinishResult! {
    let b = move builder;
    ssa_mod.orderLateParametersAsDeclared(&b)?;
    const allocator = b.allocator;
    let func = move b.func;
    let pending_words = move b.words;
    let values = move b.values;
    let blocks = move b.blocks;
    let targets = move b.targets;
    let listed_values = move b.listed_values;
    let ssa = move b.ssa;
    let targets_by_block = move b.targets_by_block;
    let scratch = move b.finish_scratch;

    let bi: usize = 0;
    while (bi < blocks.items.len) : (bi += 1) {
        std.debug.assert(ssa.isSealed(BlockId.new(bi)));
    }
    let unread = ssa.collectUnreadNames(allocator)?;
    defer unread.deinit();
    const empty_ctx: void = undefined;
    std.mem.sort(UnreadName, unread.items, empty_ctx, unreadNameLessThan);
    for (item of unread.items) {
        const pending = &blocks.items[item.block.index()];
        if (pending.first_value != item.narrowed.toWord()) {
            continue;
        }
        const removed = &values.items[item.narrowed.index()];
        pending.first_value = removed.next;
        if (pending.last_value == item.narrowed.toWord()) {
            pending.last_value = NO_VALUE;
        }
        pending.value_count -= 1;
        pending.value_word_count -= removed.word_count;
    }

    let unchanged = removeUnchangedLoopParameters(
        allocator,
        &ssa,
        blocks.items,
        targets.items,
        listed_values.items,
    )?;
    defer unchanged.deinit();

    const lists = PendingLists{
        values: listed_values.items,
        words: pending_words.items,
    };
    const body_size = scratch.orderBlocks(blocks.items, targets.items, values.items, lists)?;
    scratch.numbers.clearRetainingCapacity();
    scratch.numbers.appendNTimes(NO_VALUE, values.items.len)?;

    let out_words = std.array_list.Managed(u32).init(allocator);
    errdefer out_words.deinit();
    out_words.ensureTotalCapacity(body_size.word_count)?;

    let encoder = Encoder{
        lists: lists,
        values: values.items,
        blocks: blocks.items,
        targets: targets.items,
        block_numbers: scratch.block_numbers.items,
        goes_on_in_target: scratch.goes_on_in_target.items,
        unchanged: unchanged.items,
        numbers: scratch.numbers.items,
        next_number: 0,
        value_count: body_size.value_count,
        words: move out_words,
    };
    for (blk of scratch.order.items) {
        encoder.encodeBlock(blk)?;
    }
    std.debug.assert(encoder.next_number == body_size.value_count);
    std.debug.assert(encoder.words.items.len == body_size.word_count);

    func.body = Body{
        code: move encoder.words,
        block_count: @intCast(scratch.order.items.len),
        value_count: body_size.value_count,
    };
    const recycled_scratch = BuilderScratch{
        words: recycleVector(u32, move pending_words, MAX_SPARE_FIELD_WORDS),
        values: recycleVector(PendingValue, move values, MAX_SPARE_VALUES),
        blocks: recycleVector(PendingBlock, move blocks, MAX_SPARE_BLOCKS),
        targets: recycleVector(PendingTarget, move targets, MAX_SPARE_BLOCKS),
        listed_values: recycleVector(ValueId, move listed_values, MAX_SPARE_VALUES),
        ssa: ssa.recycle(),
        targets_by_block: targets_by_block.recycle(),
        finish: scratch.recycle(),
    };
    return FinishResult{
        func: move func,
        scratch: move recycled_scratch,
    };
}

fn removeUnchangedLoopParameters(
    allocator: std.mem.Allocator,
    ssa: *const SsaState,
    blocks: []PendingBlock,
    targets: []PendingTarget,
    listed_values: []ValueId,
): (std.array_list.Managed(UnchangedParameter))! {
    let unchanged = std.array_list.Managed(UnchangedParameter).init(allocator);
    errdefer unchanged.deinit();
    let edges = std.array_list.Managed(HeaderEdge).init(allocator);
    defer edges.deinit();
    for (blk of blocks) {
        if (term := blk.terminator) {
            let place = @as(usize, term.targets.start);
            const end_place = @as(usize, term.targets.end);
            while (place < end_place) : (place += 1) {
                const header = targets[place].block;
                const hblk = &blocks[header.index()];
                const has_params = !hblk.variable_parameters.isEmpty();
                if (ssa.isLoopHeader(header) && has_params && hblk.value_count != 0) {
                    edges.append(HeaderEdge{ header: header, place: place })?;
                }
            }
        }
    }
    const empty_ctx: void = undefined;
    std.mem.sort(HeaderEdge, edges.items, empty_ctx, headerEdgeLessThan);
    let known_count: usize? = null;
    while (known_count == null || known_count.? != unchanged.items.len) {
        known_count = unchanged.items.len;
        let group_start: usize = 0;
        while (group_start < edges.items.len) {
            const header = edges.items[group_start].header;
            let group_end = group_start + 1;
            while (group_end < edges.items.len && edges.items[group_end].header.eql(header)) {
                group_end += 1;
            }
            const group = edges.items[group_start..group_end];
            const params = &blocks[header.index()].variable_parameters;
            let index = params.len();
            while (index > 0) {
                index -= 1;
                const param = params.items(ValueId, listed_values)[index];
                if (only_val := findOnlyUnchangedValue(group, targets, listed_values, unchanged.items, index, param)) {
                    params.remove(ValueId, listed_values, index);
                    for (edge of group) {
                        targets[edge.place].variable_arguments.remove(ValueId, listed_values, index);
                    }
                    unchanged.append(UnchangedParameter{
                        header: header,
                        parameter: param,
                        value: only_val,
                    })?;
                }
            }
            group_start = group_end;
        }
    }
    return unchanged;
}

fn findUnchangedValue(unchanged: []const UnchangedParameter, start_val: ValueId): ValueId {
    let val = start_val;
    while (true) {
        let found = false;
        for (it of unchanged) {
            if (it.parameter.eql(val)) {
                val = it.value;
                found = true;
                break;
            }
        }
        if (!found) break;
    }
    return val;
}

fn findOnlyUnchangedValue(
    group: []const HeaderEdge,
    targets: []const PendingTarget,
    listed_values: []const ValueId,
    unchanged: []const UnchangedParameter,
    param_index: usize,
    param: ValueId,
): ValueId? {
    let only: ValueId? = null;
    for (edge of group) {
        const args = targets[edge.place].variable_arguments.items(ValueId, listed_values);
        const arg = findUnchangedValue(unchanged, args[param_index]);
        if (arg.eql(param)) continue;
        if (existing := only) {
            if (!existing.eql(arg)) return null;
        } else {
            only = arg;
        }
    }
    return only;
}

fn terminatorOf(block: *const PendingBlock): *const PendingTerminator {
    if (block.terminator != null) {
        return &block.terminator.?;
    }
    @panic("addBlock terminates every reached block");
}

fn targetsOf(block: *const PendingBlock, targets: []const PendingTarget): []const PendingTarget {
    const own = terminatorOf(block).targets;
    return targets[@as(usize, own.start)..@as(usize, own.end)];
}

fn firstTargetOf(block: *const PendingBlock, targets: []const PendingTarget): *const PendingTarget {
    return &targetsOf(block, targets)[0];
}

fn successorCount(block: *const PendingBlock): usize {
    const cov_count: usize = if (block.covering != null) 1 else 0;
    return terminatorOf(block).targets.len() + cov_count;
}

fn successor(block: *const PendingBlock, targets: []const PendingTarget, index: usize): BlockId {
    const own = targetsOf(block, targets);
    if (index < own.len) {
        return own[index].block;
    }
    if (h := block.handlerEdge()) {
        return h.block;
    }
    @panic("an index below the successor count");
}

fn declaredTypeOf(param: *const PendingValue): TypeId? {
    std.debug.assert(param.next == IS_PARAMETER);
    return ids.optionalIdFromWord(TypeId, param.at);
}

fn parameterCount(block: *const PendingBlock): usize {
    return block.parameters.len() + block.variable_parameters.len() + block.edge_results.len();
}

fn hasDeclaredParameter(
    block: *const PendingBlock,
    listed_values: []const ValueId,
    values: []const PendingValue,
): bool {
    const lists: [3][]const ValueId = [
        block.parameters.items(ValueId, listed_values),
        block.variable_parameters.items(ValueId, listed_values),
        block.edge_results.items(ValueId, listed_values),
    ];
    for (list of lists) {
        for (param of list) {
            if (declaredTypeOf(&values[param.index()]) != null) {
                return true;
            }
        }
    }
    return false;
}

fn wordsIn(pending_words: []const u32, range: RangeU32): []const u32 {
    return pending_words[@as(usize, range.start)..@as(usize, range.end)];
}

fn argumentCount(target: *const PendingTarget): usize {
    return target.arguments.len() + target.variable_arguments.len() + target.trailing_arguments.len();
}

fn argumentAt(target: *const PendingTarget, lists: PendingLists, index: usize): ValueId {
    const a_len = target.arguments.len();
    if (index < a_len) {
        return ValueId.fromWord(wordsIn(lists.words, target.arguments)[index]);
    }
    const v_idx = index - a_len;
    const v_len = target.variable_arguments.len();
    if (v_idx < v_len) {
        return target.variable_arguments.items(ValueId, lists.values)[v_idx];
    }
    const t_idx = v_idx - v_len;
    return ValueId.fromWord(wordsIn(lists.words, target.trailing_arguments)[t_idx]);
}

fn hasSameHandler(first: *const PendingBlock, second: *const PendingBlock, lists: PendingLists): bool {
    const h1 = first.handlerEdge();
    const h2 = second.handlerEdge();
    if (a := h1) {
        if (b := h2) {
            return isSameHandlerEdge(a, b, lists);
        }
        return false;
    }
    return h2 == null;
}

fn isSameHandlerEdge(first: *const PendingTarget, second: *const PendingTarget, lists: PendingLists): bool {
    if (!first.block.eql(second.block) || !first.proofs.isEmpty() || !second.proofs.isEmpty()) {
        return false;
    }
    const len1 = argumentCount(first);
    if (len1 != argumentCount(second)) return false;
    let i: usize = 0;
    while (i < len1) : (i += 1) {
        if (!argumentAt(first, lists, i).eql(argumentAt(second, lists, i))) {
            return false;
        }
    }
    return true;
}

fn listContainsValue(list: []const ValueId, val: ValueId): bool {
    for (item of list) {
        if (item.eql(val)) return true;
    }
    return false;
}

fn handsOnParameter(block: *const PendingBlock, edge: *const PendingTarget, lists: PendingLists): bool {
    const p0 = block.parameters.items(ValueId, lists.values);
    const p1 = block.variable_parameters.items(ValueId, lists.values);
    const p2 = block.edge_results.items(ValueId, lists.values);
    const count = argumentCount(edge);
    let i: usize = 0;
    while (i < count) : (i += 1) {
        const arg = argumentAt(edge, lists, i);
        if (listContainsValue(p0, arg) || listContainsValue(p1, arg) || listContainsValue(p2, arg)) {
            return true;
        }
    }
    return false;
}

fn targetLength(target: *const PendingTarget): usize {
    return TargetHead.WORDS + argumentCount(target) + target.proofs.len();
}

fn blockLength(block: *const PendingBlock, targets: []const PendingTarget): usize {
    const term = terminatorOf(block);
    let targets_length: usize = if (h := block.handlerEdge()) targetLength(h) else 0;
    for (t of targetsOf(block, targets)) {
        targets_length += targetLength(&t);
    }
    return BlockHead.WORDS
        + parameterCount(block) * ParameterHead.WORDS
        + @as(usize, block.value_word_count)
        + TerminatorHead.WORDS
        + term.fields.len()
        + targets_length;
}

fn numberOf(numbers: []const u32, value_count: u32, pending: ValueId): u32 {
    const idx = pending.index();
    if (idx < numbers.len) {
        const num = numbers[idx];
        if (num != NO_VALUE) return num;
    }
    std.debug.assert(false);
    return value_count;
}

fn addBlock(block: *PendingBlock, targets: []const PendingTarget): u32 {
    if (block.terminator == null) {
        block.terminator = PendingTerminator.unreachableTerm();
    }
    for (t of targetsOf(block, targets)) {
        std.debug.assert(!t.block.eql(ENTRY_BLOCK));
    }
    if (h := block.handlerEdge()) {
        std.debug.assert(!h.block.eql(ENTRY_BLOCK));
    }
    return @intCast(successorCount(block));
}

struct Operands {
    numbers: []const u32,
    value_count: u32,
    words: []u32,

    fn visit(*_, field: FieldWord, at: usize) {
        switch (field) {
            .Operand => {
                const pending = ValueId.fromWord(_.words[at]);
                _.words[at] = numberOf(_.numbers, _.value_count, pending);
            },
            .Reference => {},
        }
    }
}

struct Encoder {
    lists: PendingLists,
    values: []const PendingValue,
    blocks: []const PendingBlock,
    targets: []const PendingTarget,
    block_numbers: []const BlockId?,
    goes_on_in_target: []const bool,
    unchanged: []const UnchangedParameter,
    numbers: []u32,
    next_number: u32,
    value_count: u32,
    words: std.array_list.Managed(u32),

    fn findJoinedBlock(block: BlockId): BlockId? {
        if (!_.goes_on_in_target[block.index()]) {
            return null;
        }
        const own = targetsOf(&_.blocks[block.index()], _.targets);
        if (own.len == 0) return null;
        return own[0].block;
    }

    fn encodeBlock(*_, id: BlockId)! {
        const blk = &_.blocks[id.index()];
        const first_joined = _.findJoinedBlock(id);
        let value_count = blk.value_count;
        let frequency = blk.frequency;
        let joined = first_joined;
        while (part_id := joined) {
            const pblk = &_.blocks[part_id.index()];
            value_count += pblk.value_count;
            if (@intFromEnum(pblk.frequency) > @intFromEnum(frequency)) {
                frequency = pblk.frequency;
            }
            joined = _.findJoinedBlock(part_id);
        }
        let role = BlockRole.Ordinary;
        let subject_opt: ValueId? = null;
        if (landing := blk.landing) {
            switch (landing.role) {
                .Catch => { role = BlockRole.CatchHandler; },
                .Cleanup => { role = BlockRole.CleanupHandler; },
                .IterationCleanup => |it| {
                    role = BlockRole.IterationCleanup;
                    subject_opt = ValueId.fromWord(numberOf(_.numbers, _.value_count, it));
                },
                .DisposalCleanup => |it| {
                    role = BlockRole.DisposalCleanup;
                    subject_opt = ValueId.fromWord(numberOf(_.numbers, _.value_count, it));
                },
            }
        }
        const head = BlockHead{
            parameter_count: @intCast(parameterCount(blk)),
            value_count: value_count,
            role: role,
            subject: subject_opt,
            has_handler: blk.covering != null,
            frequency: frequency,
        };
        head.appendTo(&_.words)?;
        _.numberUnchangedParameters(id);

        const param_lists: [3][]const ValueId = [
            blk.parameters.items(ValueId, _.lists.values),
            blk.variable_parameters.items(ValueId, _.lists.values),
            blk.edge_results.items(ValueId, _.lists.values),
        ];
        for (list of param_lists) {
            for (param of list) {
                _.numberValue(param);
                const ty = declaredTypeOf(&_.values[param.index()]);
                const phead = ParameterHead{ ty: ty };
                phead.appendTo(&_.words)?;
            }
        }
        if (handler := blk.handlerEdge()) {
            _.encodeTarget(handler)?;
        }
        let part_id = id;
        let cur_joined = first_joined;
        while (true) {
            _.encodeValues(_.blocks[part_id.index()].first_value)?;
            if (cur_joined == null) break;
            const following = cur_joined.?;
            const target = firstTargetOf(&_.blocks[part_id.index()], _.targets);
            part_id = following;
            const next_part = &_.blocks[part_id.index()];
            const pcount = parameterCount(next_part);
            if (pcount != 0) {
                let idx: usize = 0;
                const p0 = next_part.parameters.items(ValueId, _.lists.values);
                for (param of p0) {
                    const arg = argumentAt(target, _.lists, idx);
                    _.numbers[param.index()] = numberOf(_.numbers, _.value_count, arg);
                    idx += 1;
                }
                const p1 = next_part.variable_parameters.items(ValueId, _.lists.values);
                for (param of p1) {
                    const arg = argumentAt(target, _.lists, idx);
                    _.numbers[param.index()] = numberOf(_.numbers, _.value_count, arg);
                    idx += 1;
                }
                const p2 = next_part.edge_results.items(ValueId, _.lists.values);
                for (param of p2) {
                    const arg = argumentAt(target, _.lists, idx);
                    _.numbers[param.index()] = numberOf(_.numbers, _.value_count, arg);
                    idx += 1;
                }
            }
            _.numberUnchangedParameters(following);
            cur_joined = _.findJoinedBlock(following);
        }
        _.encodeTerminator(&_.blocks[part_id.index()])?;
    }

    fn numberUnchangedParameters(*_, header: BlockId) {
        for (it of _.unchanged) {
            if (it.header.eql(header)) {
                const num = numberOf(_.numbers, _.value_count, it.value);
                _.numbers[it.parameter.index()] = num;
            }
        }
    }

    fn numberValue(*_, value: ValueId) {
        std.debug.assert(_.numbers[value.index()] == NO_VALUE);
        _.numbers[value.index()] = _.next_number;
        _.next_number += 1;
    }

    fn encodeValues(*_, first_value: u32)! {
        let next = first_value;
        while (next != NO_VALUE) {
            const first_word = _.values[@as(usize, next)].at;
            let end_word = first_word;
            let behind = next;
            while (behind != NO_VALUE) {
                const val = _.values[@as(usize, behind)];
                if (val.at != end_word) break;
                end_word += val.word_count;
                behind = val.next;
            }
            const start = _.words.items.len;
            const run = wordsIn(_.lists.words, RangeU32{ start: first_word, end: end_word });
            _.words.appendSlice(run)?;
            while (next != behind) {
                const val = _.values[@as(usize, next)];
                const at = start + @as(usize, val.at - first_word);
                const end_at = at + @as(usize, val.word_count);
                _.encodeValue(ValueId.fromWord(next), at, end_at);
                next = val.next;
            }
        }
    }

    fn encodeValue(*_, id: ValueId, start_at: usize, raw_end_at: usize) {
        std.debug.assert(_.values[id.index()].next != IS_PARAMETER);
        _.numberValue(id);
        let end_at = raw_end_at;
        const head = _.words.items[start_at];
        if ((head & WRITTEN_POSITION_FOLLOWS) != 0) {
            end_at -= 1;
        }
        const op_idx = @as(usize, head & ~MARKS);
        std.debug.assert(op_idx < Opcode.ALL.len);
        const opcode = Opcode.ALL[op_idx];
        let operands = Operands{
            numbers: _.numbers,
            value_count: _.value_count,
            words: _.words.items[start_at..end_at],
        };
        const end_opt = gen.visitValueFields(opcode, operands.words, ValueHead.WORDS, &operands);
        std.debug.assert(end_opt != null && end_opt.? == operands.words.len);
    }

    fn encodeTerminator(*_, block: *const PendingBlock)! {
        const term = terminatorOf(block);
        const kind = term.kind;
        const head = TerminatorHead{
            kind: kind.toWire(),
            position: term.position,
            target_count: @intCast(term.targets.len()),
        };
        head.appendTo(&_.words)?;
        if (!term.fields.isEmpty()) {
            const start = _.words.items.len;
            const fields = wordsIn(_.lists.words, term.fields);
            pushWords(&_.words, fields)?;
            let operands = Operands{
                numbers: _.numbers,
                value_count: _.value_count,
                words: _.words.items[start..],
            };
            const end_opt = gen.visitTerminatorFields(kind, operands.words, 0, &operands);
            std.debug.assert(end_opt != null && end_opt.? == operands.words.len);
        }
        for (target of targetsOf(block, _.targets)) {
            _.encodeTarget(&target)?;
        }
    }

    fn encodeTarget(*_, target: *const PendingTarget)! {
        std.debug.assert(
            argumentCount(target) + target.proofs.len() == parameterCount(&_.blocks[target.block.index()]),
        );
        const blk_opt = _.block_numbers[target.block.index()];
        if (blk_opt == null) @panic("a successor of a reached block is reached");
        const blk_id = blk_opt.?;
        const head = TargetHead{
            block: blk_id,
            argument_count: @intCast(argumentCount(target)),
            proof_count: @intCast(target.proofs.len()),
        };
        head.appendTo(&_.words)?;
        for (w of wordsIn(_.lists.words, target.arguments)) {
            _.pushNumberOf(ValueId.fromWord(w))?;
        }
        for (arg of target.variable_arguments.items(ValueId, _.lists.values)) {
            _.pushNumberOf(arg)?;
        }
        for (w of wordsIn(_.lists.words, target.trailing_arguments)) {
            _.pushNumberOf(ValueId.fromWord(w))?;
        }
        const proofs = wordsIn(_.lists.words, target.proofs);
        pushWords(&_.words, proofs)?;
    }

    fn pushNumberOf(*_, pending: ValueId)! {
        const num = numberOf(_.numbers, _.value_count, pending);
        _.words.append(num)?;
    }
}
