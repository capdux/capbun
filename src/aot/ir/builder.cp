// Source: bun-v1.5.0 src/aot/ir/builder.rs | Eco: standalone

import entry_parameters from "./entry_parameters.cp";
import finish_mod from "./finish.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";
import ssa_mod from "./ssa.cp";

pub const EntryPosition = entry_parameters.EntryPosition;
pub const FinishScratch = finish_mod.FinishScratch;
pub const BlockFrequency = gen.BlockFrequency;
pub const EntryParameter = gen.EntryParameter;
pub const Function = gen.Function;
pub const Opcode = gen.Opcode;
pub const STANDS_IN_TAIL_POSITION = gen.STANDS_IN_TAIL_POSITION;
pub const TerminatorKind = gen.TerminatorKind;
pub const ValueHead = gen.ValueHead;
pub const WRITTEN_POSITION_FOLLOWS = gen.WRITTEN_POSITION_FOLLOWS;

pub const BlockId = ids.BlockId;
pub const StringId = ids.StringId;
pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;
pub const SsaState = ssa_mod.SsaState;

pub const MAX_SPARE_VALUES: usize = 1 << 16;
pub const MAX_SPARE_FIELD_WORDS: usize = 1 << 18;
pub const MAX_SPARE_BLOCKS: usize = 1 << 12;
pub const ENTRY_BLOCK: BlockId = BlockId.fromWord(0);
pub const NO_VALUE: u32 = std.math.maxInt(u32);
pub const IS_PARAMETER: u32 = std.math.maxInt(u32) - 1;
const MAX_TARGETS_GONE_THROUGH: usize = 8;

const EMPTY_VALUE_IDS: [0]ValueId = undefined;
const EMPTY_U32S: [0]u32 = undefined;

pub struct RangeU32 {
    start: u32,
    end: u32,

    static const EMPTY: RangeU32 = RangeU32{ start: 0, end: 0 };

    fn len(): usize {
        return @as(usize, _.end - _.start);
    }

    fn isEmpty(): bool {
        return _.start == _.end;
    }
}

pub struct LocalVariable {
    raw: u32,

    static fn new(raw: u32): LocalVariable {
        return LocalVariable{ raw: raw };
    }

    fn index(): usize {
        return @as(usize, _.raw);
    }

    fn eql(other: LocalVariable): bool {
        return _.raw == other.raw;
    }
}

pub struct Place {
    block: BlockId,
    behind: u32,
    position: u32?,
}

pub enum HandlerRole {
    Catch,
    Cleanup,
    IterationCleanup: ValueId,
    DisposalCleanup: ValueId,
}

pub struct Handler {
    block_id: BlockId,
    visible_variable_count: u32,
    reads_fields: bool,

    fn block(): BlockId {
        return _.block_id;
    }

    fn readingFields(): Handler {
        return Handler{
            block_id: _.block_id,
            visible_variable_count: _.visible_variable_count,
            reads_fields: true,
        };
    }

    fn eql(other: Handler): bool {
        return _.block_id.eql(other.block_id)
            && _.visible_variable_count == other.visible_variable_count
            && _.reads_fields == other.reads_fields;
    }
}

pub struct Edge {
    block: BlockId,
    arguments: []const ValueId,
    proofs: []const u32,

    static fn to(block: BlockId): Edge {
        return Edge.withArguments(block, EMPTY_VALUE_IDS[0..0]);
    }

    static fn withArguments(block: BlockId, arguments: []const ValueId): Edge {
        return Edge{
            block: block,
            arguments: arguments,
            proofs: EMPTY_U32S[0..0],
        };
    }

    static fn withProofs(block: BlockId, proofs: []const u32): Edge {
        return Edge{
            block: block,
            arguments: EMPTY_VALUE_IDS[0..0],
            proofs: proofs,
        };
    }
}

pub struct TerminatorEntry {
    first_target: u32,
    first_place: u32,
}

pub struct BlockPlace {
    block: BlockId,
    place: u32,
}

fn blockPlaceLessThan(ctx: void, a: BlockPlace, b: BlockPlace): bool {
    * = ctx;
    if (a.block.toWord() != b.block.toWord()) {
        return a.block.toWord() < b.block.toWord();
    }
    return a.place < b.place;
}

pub struct TargetsByBlock {
    terminators: std.array_list.Managed(TerminatorEntry),
    places: std.array_list.Managed(BlockPlace),

    static fn init(allocator: std.mem.Allocator): TargetsByBlock {
        return TargetsByBlock{
            terminators: std.array_list.Managed(TerminatorEntry).init(allocator),
            places: std.array_list.Managed(BlockPlace).init(allocator),
        };
    }

    ~init() {
        _.terminators.deinit();
        _.places.deinit();
    }

    fn add(*_, first_target: u32, targets: []const PendingTarget)! {
        if (targets.len > MAX_TARGETS_GONE_THROUGH) {
            const first = _.places.items.len;
            _.terminators.append(TerminatorEntry{
                first_target: first_target,
                first_place: @intCast(first),
            })?;
            _.places.ensureUnusedCapacity(targets.len)?;
            let offset: u32 = 0;
            for (target of targets) {
                _.places.appendAssumeCapacity(BlockPlace{
                    block: target.block,
                    place: first_target + offset,
                });
                offset += 1;
            }
            const empty_ctx: void = undefined;
            std.mem.sort(BlockPlace, _.places.items[first..], empty_ctx, blockPlaceLessThan);
        }
    }

    fn find(own_range: RangeU32, block: BlockId): ([]const BlockPlace)? {
        if (own_range.len() <= MAX_TARGETS_GONE_THROUGH) {
            return null;
        }
        let lo: usize = 0;
        let hi: usize = _.terminators.items.len;
        let found_idx: usize? = null;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const key = _.terminators.items[mid].first_target;
            if (key == own_range.start) {
                found_idx = mid;
                break;
            } else if (key < own_range.start) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        if (found_idx == null) @panic("a terminator with many targets is listed");
        const listed = found_idx.?;
        const start = @as(usize, _.terminators.items[listed].first_place);
        const slice = _.places.items[start..start + own_range.len()];
        let first_ge: usize = 0;
        let right: usize = slice.len;
        while (first_ge < right) {
            const mid = first_ge + (right - first_ge) / 2;
            if (slice[mid].block.toWord() < block.toWord()) {
                first_ge = mid + 1;
            } else {
                right = mid;
            }
        }
        const tail = slice[first_ge..];
        let eq_end: usize = 0;
        let eq_hi: usize = tail.len;
        while (eq_end < eq_hi) {
            const mid = eq_end + (eq_hi - eq_end) / 2;
            if (tail[mid].block.toWord() == block.toWord()) {
                eq_end = mid + 1;
            } else {
                eq_hi = mid;
            }
        }
        return tail[0..eq_end];
    }

    fn recycle(move _): TargetsByBlock {
        return TargetsByBlock{
            terminators: recycleVector(TerminatorEntry, move _.terminators, MAX_SPARE_BLOCKS),
            places: recycleVector(BlockPlace, move _.places, MAX_SPARE_BLOCKS),
        };
    }
}

pub fn recycleVector(
    comptime T: type,
    move vector: std.array_list.Managed(T),
    max_spare_capacity: usize,
): std.array_list.Managed(T) {
    let owned = move vector;
    const alloc = owned.allocator;
    if (owned.capacity > max_spare_capacity) {
        owned.deinit();
        return std.array_list.Managed(T).init(alloc);
    }
    owned.clearRetainingCapacity();
    return owned;
}

pub fn pushWords(words: *std.array_list.Managed(u32), pushed: []const u32)! {
    if (pushed.len == 0) return;
    words.ensureUnusedCapacity(pushed.len)?;
    for (word of pushed) {
        words.appendAssumeCapacity(word);
    }
}

pub struct PendingValue {
    at: u32,
    word_count: u32,
    next: u32,
}

comptime {
    std.debug.assert(@sizeOf(PendingValue) == 12);
}

pub struct ListInArena {
    start: u32,
    length: u32,
    capacity: u32,

    static const EMPTY: ListInArena = ListInArena{
        start: 0,
        length: 0,
        capacity: 0,
    };

    fn len(): usize {
        return @as(usize, _.length);
    }

    fn isEmpty(): bool {
        return _.length == 0;
    }

    fn items(comptime T: type, arena: []const T): []const T {
        const s = @as(usize, _.start);
        return arena[s..s + @as(usize, _.length)];
    }

    fn itemsMut(comptime T: type, arena: []T): []T {
        const s = @as(usize, _.start);
        return arena[s..s + @as(usize, _.length)];
    }

    fn clear(*_) {
        _.length = 0;
    }

    fn push(*_, comptime T: type, arena: *std.array_list.Managed(T), item: T)! {
        if (_.capacity == 0) {
            _.start = @intCast(arena.items.len);
            _.length = 1;
            _.capacity = 2;
            arena.ensureUnusedCapacity(2)?;
            arena.appendAssumeCapacity(item);
            arena.appendAssumeCapacity(item);
            return;
        }
        if (_.length == _.capacity) {
            _.moveToEnd(T, arena, item)?;
        }
        arena.items[@as(usize, _.start + _.length)] = item;
        _.length += 1;
    }

    fn moveToEnd(*_, comptime T: type, arena: *std.array_list.Managed(T), filler: T)! {
        const new_start = arena.items.len;
        const new_cap = @max(2 * _.capacity, @as(u32, 2));
        arena.ensureUnusedCapacity(@as(usize, new_cap))?;
        let index: usize = 0;
        while (index < _.len()) : (index += 1) {
            const existing = arena.items[@as(usize, _.start) + index];
            arena.appendAssumeCapacity(existing);
        }
        let pad: u32 = _.length;
        while (pad < new_cap) : (pad += 1) {
            arena.appendAssumeCapacity(filler);
        }
        _.start = @intCast(new_start);
        _.capacity = new_cap;
    }

    fn remove(*_, comptime T: type, arena: []T, index: usize) {
        let slice = _.itemsMut(T, arena);
        let i = index;
        while (i + 1 < slice.len) : (i += 1) {
            slice[i] = slice[i + 1];
        }
        _.length -= 1;
    }

    fn pop(*_, comptime T: type, arena: []const T): T? {
        if (_.length == 0) return null;
        const last = _.items(T, arena)[@as(usize, _.length - 1)];
        _.length -= 1;
        return last;
    }
}

pub struct PendingTarget {
    block: BlockId,
    arguments: RangeU32,
    variable_arguments: ListInArena,
    trailing_arguments: RangeU32,
    proofs: RangeU32,

    static fn new(block: BlockId): PendingTarget {
        return PendingTarget{
            block: block,
            arguments: RangeU32.EMPTY,
            variable_arguments: ListInArena.EMPTY,
            trailing_arguments: RangeU32.EMPTY,
            proofs: RangeU32.EMPTY,
        };
    }
}

pub struct PendingTerminator {
    kind: TerminatorKind,
    position: u32?,
    fields: RangeU32,
    targets: RangeU32,

    static fn unreachableTerm(): PendingTerminator {
        return PendingTerminator{
            kind: TerminatorKind.Unreachable,
            position: null,
            fields: RangeU32.EMPTY,
            targets: RangeU32.EMPTY,
        };
    }
}

pub struct Covering {
    handler: Handler,
    edge: PendingTarget,
}

pub struct Landing {
    role: HandlerRole,
    visible_variable_count: u32,
}

pub struct PendingBlock {
    parameters: ListInArena,
    variable_parameters: ListInArena,
    edge_results: ListInArena,
    first_value: u32,
    last_value: u32,
    value_count: u32,
    value_word_count: u32,
    terminator: PendingTerminator?,
    covering: Covering?,
    landing: Landing?,
    frequency: BlockFrequency,

    static fn default(): PendingBlock {
        return PendingBlock{
            parameters: ListInArena.EMPTY,
            variable_parameters: ListInArena.EMPTY,
            edge_results: ListInArena.EMPTY,
            first_value: NO_VALUE,
            last_value: NO_VALUE,
            value_count: 0,
            value_word_count: 0,
            terminator: null,
            covering: null,
            landing: null,
            frequency: BlockFrequency.Normal,
        };
    }

    fn handler(): Handler? {
        if (cov := _.covering) return cov.handler;
        return null;
    }

    fn handlerEdge(*_): (*const PendingTarget)? {
        if (_.covering != null) {
            return &_.covering.?.edge;
        }
        return null;
    }
}

pub struct BuilderScratch {
    words: std.array_list.Managed(u32),
    values: std.array_list.Managed(PendingValue),
    blocks: std.array_list.Managed(PendingBlock),
    targets: std.array_list.Managed(PendingTarget),
    listed_values: std.array_list.Managed(ValueId),
    ssa: SsaState,
    finish: FinishScratch,
    targets_by_block: TargetsByBlock,

    static fn init(allocator: std.mem.Allocator): BuilderScratch {
        return BuilderScratch{
            words: std.array_list.Managed(u32).init(allocator),
            values: std.array_list.Managed(PendingValue).init(allocator),
            blocks: std.array_list.Managed(PendingBlock).init(allocator),
            targets: std.array_list.Managed(PendingTarget).init(allocator),
            listed_values: std.array_list.Managed(ValueId).init(allocator),
            ssa: SsaState.init(allocator),
            finish: FinishScratch.init(allocator),
            targets_by_block: TargetsByBlock.init(allocator),
        };
    }

    ~init() {
        _.words.deinit();
        _.values.deinit();
        _.blocks.deinit();
        _.targets.deinit();
        _.listed_values.deinit();
        _.ssa.~init();
        _.finish.~init();
        _.targets_by_block.~init();
    }
}

fn noopFieldVisitor(field: auto, at: usize) {
    * = field;
    * = at;
}

pub struct FunctionBuilder {
    allocator: std.mem.Allocator,
    func: Function,
    words: std.array_list.Managed(u32),
    values: std.array_list.Managed(PendingValue),
    blocks: std.array_list.Managed(PendingBlock),
    targets: std.array_list.Managed(PendingTarget),
    listed_values: std.array_list.Managed(ValueId),
    current_block: BlockId,
    pos: u32?,
    construction_start: u32?,
    is_position_held: bool,
    stands_in_tail_position: bool,
    ssa: SsaState,
    finish_scratch: FinishScratch,
    targets_by_block: TargetsByBlock,
    last_in_front_of_entry: u32,

    static fn init(allocator: std.mem.Allocator, move func: Function, move scratch: BuilderScratch): FunctionBuilder! {
        std.debug.assert(func.body.code.items.len == 0);
        let builder = FunctionBuilder{
            allocator: allocator,
            func: move func,
            words: move scratch.words,
            values: move scratch.values,
            blocks: move scratch.blocks,
            targets: move scratch.targets,
            listed_values: move scratch.listed_values,
            current_block: ENTRY_BLOCK,
            pos: null,
            construction_start: null,
            is_position_held: false,
            stands_in_tail_position: false,
            ssa: move scratch.ssa,
            finish_scratch: move scratch.finish,
            targets_by_block: move scratch.targets_by_block,
            last_in_front_of_entry: NO_VALUE,
        };
        errdefer builder.~init();
        const entry = builder.createBlock(null)?;
        const count = entry_parameters.entryParameterCount(builder.func);
        let index: usize = 0;
        while (index < count) : (index += 1) {
            const ep_opt = entry_parameters.entryParameter(builder.func, index);
            if (ep_opt == null) @panic("an index below the count");
            const ep = ep_opt.?;
            const declared = entry_parameters.entryParameterType(builder.func, ep);
            * = builder.addParameter(entry, declared)?;
        }
        ssa_mod.seal(&builder, entry)?;
        return builder;
    }

    ~init() {
        _.words.deinit();
        _.values.deinit();
        _.blocks.deinit();
        _.targets.deinit();
        _.listed_values.deinit();
        _.ssa.~init();
        _.finish_scratch.~init();
        _.targets_by_block.~init();
    }

    fn function(*_): *const Function {
        return &_.func;
    }

    fn entryValue(ep: EntryPosition): ValueId? {
        const idx_opt = entry_parameters.entryParameterIndex(_.func, ep);
        if (idx_opt == null) return null;
        const index = idx_opt.?;
        const params = _.blocks.items[ENTRY_BLOCK.index()].parameters;
        return params.items(ValueId, _.listed_values.items)[index];
    }

    fn capture(index: u32): ValueId {
        if (v := _.entryValue(EntryPosition.new(EntryParameter.Capture, index))) return v;
        @panic("the function declares the capture");
    }

    fn parameter(index: u32): ValueId {
        if (v := _.entryValue(EntryPosition.new(EntryParameter.Parameter, index))) return v;
        @panic("the function declares the parameter");
    }

    fn thisValue(): ValueId? {
        return _.entryValue(EntryPosition.single(EntryParameter.This));
    }

    fn callee(): ValueId? {
        return _.entryValue(EntryPosition.single(EntryParameter.Callee));
    }

    fn newTarget(): ValueId? {
        return _.entryValue(EntryPosition.single(EntryParameter.NewTarget));
    }

    fn argumentCount(): ValueId? {
        return _.entryValue(EntryPosition.single(EntryParameter.ArgumentCount));
    }

    fn hiddenRest(): ValueId? {
        return _.entryValue(EntryPosition.single(EntryParameter.HiddenRest));
    }

    fn createBlock(*_, handler_opt: Handler?): BlockId! {
        const block = BlockId.new(_.blocks.items.len);
        _.blocks.append(PendingBlock.default())?;
        _.ssa.addBlock()?;
        if (handler := handler_opt) {
            std.debug.assert(!_.ssa.isSealed(handler.block()));
            const edge = PendingTarget.new(handler.block());
            _.blocks.items[block.index()].covering = Covering{
                handler: handler,
                edge: edge,
            };
            _.ssa.addPredecessor(handler.block(), block)?;
        }
        return block;
    }

    fn setFrequency(*_, block: BlockId, frequency: BlockFrequency) {
        _.blocks.items[block.index()].frequency = frequency;
    }

    fn createHandler(*_, role: HandlerRole, outer: Handler?): Handler! {
        const block = _.createBlock(outer)?;
        const visible_variable_count = _.ssa.variableCount();
        _.blocks.items[block.index()].landing = Landing{
            role: role,
            visible_variable_count: visible_variable_count,
        };
        return Handler{
            block_id: block,
            visible_variable_count: visible_variable_count,
            reads_fields: false,
        };
    }

    fn handlerOf(block: BlockId): Handler? {
        return _.blocks.items[block.index()].handler();
    }

    fn addParameter(*_, block: BlockId, declared: TypeId?): ValueId! {
        _.assertTakesParameters(block);
        std.debug.assert(_.blocks.items[block.index()].edge_results.isEmpty());
        const param = _.addParameterValue(declared)?;
        _.blocks.items[block.index()].parameters.push(ValueId, &_.listed_values, param)?;
        return param;
    }

    fn addEdgeResult(*_, block: BlockId): ValueId! {
        _.assertTakesParameters(block);
        const param = _.addParameterValue(null)?;
        _.blocks.items[block.index()].edge_results.push(ValueId, &_.listed_values, param)?;
        return param;
    }

    fn assertTakesParameters(block: BlockId) {
        std.debug.assert(!_.hasPredecessors(block) && !_.ssa.isSealed(block));
        std.debug.assert(_.blocks.items[block.index()].landing == null);
    }

    fn addParameterValue(*_, declared: TypeId?): ValueId! {
        const value = _.nextValueId();
        _.values.append(PendingValue{
            at: ids.optionalIdToWord(TypeId, declared),
            word_count: 0,
            next: IS_PARAMETER,
        })?;
        return value;
    }

    fn nextValueId(): ValueId {
        const index = _.values.items.len;
        if (index >= @as(usize, IS_PARAMETER)) {
            @panic("the id of a value lies below IS_PARAMETER");
        }
        return ValueId.new(index);
    }

    fn switchTo(*_, block: BlockId) {
        _.current_block = block;
    }

    fn currentBlock(): BlockId {
        return _.current_block;
    }

    fn isOpen(): bool {
        return _.blocks.items[_.current_block.index()].terminator == null;
    }

    fn isUnreachable(): bool {
        const block = _.current_block;
        return !_.isOpen()
            || (!block.eql(ENTRY_BLOCK) && _.ssa.isSealed(block) && !_.hasPredecessors(block));
    }

    fn hasPredecessors(block: BlockId): bool {
        return _.ssa.predecessorCount(block) > 0;
    }

    fn setPosition(*_, pos_opt: u32?) {
        if (!_.is_position_held) {
            _.pos = pos_opt;
        }
    }

    fn holdPosition(*_, is_held: bool) {
        _.is_position_held = is_held;
    }

    fn emitAtSite(*_, pos_val: u32, ctx: auto, comptime emit_fn: fn (@TypeOf(ctx), *FunctionBuilder) anyerror!ValueId): ValueId! {
        const outer = _.pos;
        _.pos = pos_val;
        const emitted = emit_fn(ctx, _)?;
        _.pos = outer;
        return emitted;
    }

    fn setConstructionStart(*_, start: u32) {
        const same_pos = _.pos != null && _.pos.? == start;
        const is_elsewhere = !_.is_position_held && !same_pos;
        _.construction_start = if (is_elsewhere) start else null;
    }

    fn setTailPosition(*_, stands: bool): bool {
        const prev = _.stands_in_tail_position;
        _.stands_in_tail_position = stands;
        return prev;
    }

    fn position(): u32? {
        return _.pos;
    }

    fn emit(*_, opcode: Opcode, fields: []const u32): ValueId! {
        const visited = gen.visitValueFields(opcode, fields, 0, noopFieldVisitor);
        std.debug.assert(visited != null && visited.? == fields.len);
        if (!_.isOpen()) {
            std.debug.assert(false);
            const block = _.createBlock(null)?;
            ssa_mod.seal(_, block)?;
            _.switchTo(block);
        }
        let marks: u32 = 0;
        if (_.stands_in_tail_position) {
            marks |= STANDS_IN_TAIL_POSITION;
        }
        const cstart = _.construction_start;
        _.construction_start = null;
        if (cstart != null) {
            marks |= WRITTEN_POSITION_FOLLOWS;
        }
        const head = ValueHead{
            opcode: opcode.toWire() | marks,
            position: _.pos,
        };
        return _.appendValue(_.current_block, head, fields, cstart, false);
    }

    fn place(): Place {
        return Place{
            block: _.current_block,
            behind: _.blocks.items[_.current_block.index()].last_value,
            position: _.pos,
        };
    }

    fn buildAt(*_, target_place: Place, ctx: auto, comptime build_fn: fn (@TypeOf(ctx), *FunctionBuilder) anyerror!ValueId): ValueId! {
        const saved_pos = _.pos;
        _.pos = target_place.position;
        const source = _.current_block;
        const from_val = _.place().behind;
        const value = build_fn(ctx, _)?;
        _.pos = saved_pos;
        const id = value.toWord();
        std.debug.assert(_.current_block.eql(source));
        std.debug.assert(_.blocks.items[source.index()].last_value == id);
        if (source.eql(target_place.block) && from_val == target_place.behind) {
            return value;
        }
        const word_count = _.values.items[value.index()].word_count;
        const src_pending = &_.blocks.items[source.index()];
        src_pending.last_value = from_val;
        src_pending.value_count -= 1;
        src_pending.value_word_count -= word_count;
        if (from_val == NO_VALUE) {
            src_pending.first_value = NO_VALUE;
        } else {
            _.values.items[@as(usize, from_val)].next = NO_VALUE;
        }
        const dst_pending = &_.blocks.items[target_place.block.index()];
        dst_pending.value_count += 1;
        dst_pending.value_word_count += word_count;
        const behind = if (target_place.behind == NO_VALUE && target_place.block.eql(ENTRY_BLOCK))
            _.last_in_front_of_entry
        else
            target_place.behind;
        let next_val: u32 = NO_VALUE;
        if (behind == NO_VALUE) {
            next_val = dst_pending.first_value;
            dst_pending.first_value = id;
        } else {
            next_val = _.values.items[@as(usize, behind)].next;
            _.values.items[@as(usize, behind)].next = id;
        }
        if (next_val == NO_VALUE) {
            dst_pending.last_value = id;
        }
        _.values.items[value.index()].next = next_val;
        return value;
    }

    fn appendOperation(
        *_,
        block: BlockId,
        opcode: Opcode,
        pos_opt: u32?,
        fields: []const u32,
        at_front: bool,
    ): ValueId! {
        const head = ValueHead{
            opcode: opcode.toWire(),
            position: pos_opt,
        };
        return _.appendValue(block, head, fields, null, at_front);
    }

    fn appendValue(
        *_,
        block: BlockId,
        head: ValueHead,
        fields: []const u32,
        second_position: u32?,
        at_front: bool,
    ): ValueId! {
        const value = _.nextValueId();
        head.appendTo(&_.words)?;
        pushWords(&_.words, fields)?;
        let extra_words: usize = 0;
        if (sp := second_position) {
            _.words.append(sp)?;
            extra_words = 1;
        }
        const word_count: u32 = @intCast(ValueHead.WORDS + fields.len + extra_words);
        const at = _.endOfWords() - word_count;

        const id = value.toWord();
        if (at_front && block.eql(ENTRY_BLOCK) && _.last_in_front_of_entry == NO_VALUE) {
            _.last_in_front_of_entry = id;
        }
        let next_val: u32 = NO_VALUE;
        const pending = &_.blocks.items[block.index()];
        if (pending.first_value == NO_VALUE) {
            pending.first_value = id;
            pending.last_value = id;
        } else if (at_front) {
            next_val = pending.first_value;
            pending.first_value = id;
        } else {
            _.values.items[@as(usize, pending.last_value)].next = id;
            pending.last_value = id;
        }
        pending.value_count += 1;
        pending.value_word_count += word_count;
        _.values.append(PendingValue{
            at: at,
            word_count: word_count,
            next: next_val,
        })?;
        return value;
    }

    fn opcodeOf(value: ValueId): Opcode? {
        const pending = _.values.items[value.index()];
        if (pending.next == IS_PARAMETER) {
            return null;
        }
        const head = _.words.items[@as(usize, pending.at)];
        const opcode = Opcode.fromWire(head & ~(STANDS_IN_TAIL_POSITION | WRITTEN_POSITION_FOLLOWS));
        std.debug.assert(opcode != null);
        return opcode;
    }

    fn constantString(value: ValueId): StringId? {
        if (op := _.opcodeOf(value)) {
            if (op != Opcode.String) return null;
        } else {
            return null;
        }
        const first_field = @as(usize, _.values.items[value.index()].at) + ValueHead.WORDS;
        return StringId.fromWord(_.words.items[first_field]);
    }

    fn terminate(*_, kind: TerminatorKind, fields: []const u32, edges: []const Edge)! {
        const visited = gen.visitTerminatorFields(kind, fields, 0, noopFieldVisitor);
        std.debug.assert(visited != null && visited.? == fields.len);
        if (!_.isOpen()) return;
        const block = _.current_block;
        if (_.isUnreachable()) {
            _.blocks.items[block.index()].terminator = PendingTerminator.unreachableTerm();
            _.ssa.endBlock(block)?;
            return;
        }
        const first_target: u32 = @intCast(_.targets.items.len);
        for (edge of edges) {
            const target = _.createTarget(edge)?;
            _.targets.append(target)?;
        }
        const own = _.targets.items[@as(usize, first_target)..];
        _.targets_by_block.add(first_target, own)?;
        for (edge of edges) {
            _.ssa.addPredecessor(edge.block, block)?;
        }
        const fields_range = _.appendWords(fields)?;
        _.blocks.items[block.index()].terminator = PendingTerminator{
            kind: kind,
            position: _.pos,
            fields: fields_range,
            targets: RangeU32{
                start: first_target,
                end: @intCast(_.targets.items.len),
            },
        };
        _.ssa.endBlock(block)?;
    }

    fn createTarget(*_, edge: Edge): PendingTarget! {
        const target = &_.blocks.items[edge.block.index()];
        const parameter_count = target.parameters.len();
        std.debug.assert(!edge.block.eql(ENTRY_BLOCK));
        std.debug.assert(!_.ssa.isSealed(edge.block));
        std.debug.assert(target.landing == null);
        std.debug.assert(edge.proofs.len <= target.edge_results.len());
        std.debug.assert(edge.arguments.len + edge.proofs.len == parameter_count + target.edge_results.len());
        const explicit_argument_count = @min(parameter_count, edge.arguments.len);
        const args = edge.arguments[0..explicit_argument_count];
        const trailing = edge.arguments[explicit_argument_count..];
        return PendingTarget{
            block: edge.block,
            arguments: _.appendPendingIds(args)?,
            variable_arguments: ListInArena.EMPTY,
            trailing_arguments: _.appendPendingIds(trailing)?,
            proofs: _.appendWords(edge.proofs)?,
        };
    }

    fn appendPendingIds(*_, values: []const ValueId): RangeU32! {
        if (values.len == 0) return RangeU32.EMPTY;
        const start = _.endOfWords();
        _.words.ensureUnusedCapacity(values.len)?;
        for (v of values) {
            _.words.appendAssumeCapacity(v.toWord());
        }
        return RangeU32{ start: start, end: _.endOfWords() };
    }

    fn appendWords(*_, words: []const u32): RangeU32! {
        if (words.len == 0) return RangeU32.EMPTY;
        const start = _.endOfWords();
        pushWords(&_.words, words)?;
        return RangeU32{ start: start, end: _.endOfWords() };
    }

    fn endOfWords(): u32 {
        if (_.words.items.len > @as(usize, std.math.maxInt(u32))) {
            @panic("the words of a function fit 32 bits");
        }
        return @intCast(_.words.items.len);
    }

    fn createVariable(*_, declared: TypeId?): LocalVariable! {
        return _.ssa.createVariable(declared);
    }
}
