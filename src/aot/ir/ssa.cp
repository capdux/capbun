// Source: bun-v1.5.0 src/aot/ir/ssa.rs | Eco: standalone

import builder_mod from "./builder.cp";
import gen from "./generated.cp";
import ids from "./ids.cp";

pub const ENTRY_BLOCK = builder_mod.ENTRY_BLOCK;
pub const Edge = builder_mod.Edge;
pub const FunctionBuilder = builder_mod.FunctionBuilder;
pub const ListInArena = builder_mod.ListInArena;
pub const LocalVariable = builder_mod.LocalVariable;
pub const PendingBlock = builder_mod.PendingBlock;
pub const PendingTarget = builder_mod.PendingTarget;
pub const Place = builder_mod.Place;
pub const TargetsByBlock = builder_mod.TargetsByBlock;
pub const recycleVector = builder_mod.recycleVector;

pub const Opcode = gen.Opcode;
pub const TerminatorKind = gen.TerminatorKind;

pub const ABSENT_WORD = ids.ABSENT_WORD;
pub const BlockId = ids.BlockId;
pub const TypeId = ids.TypeId;
pub const ValueId = ids.ValueId;

const MAX_SPARE_DEFINITIONS: usize = 1 << 10;
const MAX_SPARE_OBSERVED_VALUES: usize = 1 << 10;
const MAX_SPARE_BLOCK_STATES: usize = 1 << 12;
const MAX_SPARE_PENDING_READS: usize = 1 << 12;
const MAX_SPARE_VARIABLES: usize = 1 << 12;
pub const MAX_SHORTCUT_DEFINITION_BLOCKS: usize = 8;
const PARAMETER_NOT_YET_MADE: ValueId = ValueId.fromWord(ABSENT_WORD - 1);
const NO_NARROWING: u32 = 0;

struct Definitions {
    map: std.AutoHashMap(u64, ValueId),

    static fn init(allocator: std.mem.Allocator): Definitions {
        return Definitions{
            map: std.AutoHashMap(u64, ValueId).init(allocator),
        };
    }

    ~init() {
        _.map.deinit();
    }

    static fn key(block: BlockId, variable: LocalVariable): u64 {
        return (@as(u64, block.index()) << 32) | @as(u64, variable.raw);
    }

    fn get(block: BlockId, variable: LocalVariable): ValueId? {
        return _.map.get(Definitions.key(block, variable));
    }

    fn insert(*_, block: BlockId, variable: LocalVariable, value: ValueId)! {
        _.map.put(Definitions.key(block, variable), value)?;
    }

    fn recycle(move _): Definitions {
        let owned = move _.map;
        const alloc = owned.allocator;
        if (owned.capacity() > MAX_SPARE_DEFINITIONS) {
            owned.deinit();
            return Definitions.init(alloc);
        }
        owned.clearRetainingCapacity();
        return Definitions{ map: move owned };
    }
}

struct DominatorLink {
    parent: BlockId,
    jump: BlockId,
    depth: u32,
    root: BlockId,
    ordered_from: u32,

    static fn makeRoot(block: BlockId): DominatorLink {
        return DominatorLink{ parent: block, jump: block, depth: 0, root: block, ordered_from: 0 };
    }
}

struct BlockState {
    predecessors: ListInArena,
    is_sealed: bool,
    is_loop_header: bool,
    incomplete_variables: ListInArena,
    modified_variables: ListInArena,
    parameter_variables: ListInArena,
    dominator: DominatorLink?,
    ended_at: u32,
    defined_variables: ListInArena,
    narrowings: u32,

    static fn default(): BlockState {
        return BlockState{
            predecessors: ListInArena.EMPTY,
            is_sealed: false,
            is_loop_header: false,
            incomplete_variables: ListInArena.EMPTY,
            modified_variables: ListInArena.EMPTY,
            parameter_variables: ListInArena.EMPTY,
            dominator: null,
            ended_at: 0,
            defined_variables: ListInArena.EMPTY,
            narrowings: NO_NARROWING,
        };
    }
}

enum Shortcut { No, To: BlockId, Value: ValueId }

struct OnceStore { value: ValueId, block: BlockId, has_narrowings: bool }

enum StoreCount { Never, Once: OnceStore, Many }

struct VariableState {
    declared: TypeId?,
    stores: StoreCount,
    definition_blocks: ListInArena,
    is_narrowed: bool,
    are_definitions_ordered: bool,
    place_among_modified: u32,
}

struct NarrowingOf { variable: LocalVariable, value: ValueId }

struct NarrowingFork { bit: u32, sides: [2]u32 }

enum Narrowing { Of: NarrowingOf, Fork: NarrowingFork }

struct NarrowedName {
    value: ValueId,
    origin: ValueId,
    depth: u32,
    block: BlockId,
    read_count: u32,
}

pub struct UnreadName { narrowed: ValueId, block: BlockId }

struct PendingJoin {
    block: BlockId,
    parameter: ValueId,
    predecessors: std.array_list.Managed(BlockId),
    next: usize,
    single_value: ValueId?,

    ~init() { _.predecessors.deinit(); }
}

enum PendingRead { SinglePredecessor: BlockId, Join: PendingJoin }

struct ForkEntry { place: u32, bit: u32, sides: [2]u32 }

struct NearestLevel { depth: u32, is_definition: bool }

struct MadeParam { place: u32, variable: LocalVariable, parameter: ValueId }

struct OrderPair { place: u32, original: u32 }

enum ResolveStep { ContinueBlock: BlockId, DoneValue: ValueId }

fn blockIdLessThan(ctx: void, a: BlockId, b: BlockId): bool {
    * = ctx;
    return a.toWord() < b.toWord();
}

fn madeParamLessThan(ctx: void, a: MadeParam, b: MadeParam): bool {
    * = ctx;
    return a.place < b.place;
}

fn orderPairLessThan(ctx: void, a: OrderPair, b: OrderPair): bool {
    * = ctx;
    if (a.place != b.place) return a.place < b.place;
    return a.original < b.original;
}

struct EndedAtCtx { states: []const BlockState }

fn endedAtLessThan(ctx: EndedAtCtx, a: BlockId, b: BlockId): bool {
    return ctx.states[a.index()].ended_at < ctx.states[b.index()].ended_at;
}

fn sideOf(variable: LocalVariable, bit: u32): usize {
    const shift: u5 = @intCast(bit);
    return @as(usize, (variable.raw >> shift) & 1);
}

fn layInOrder(allocator: std.mem.Allocator, items: []ValueId, order: []const OrderPair)! {
    std.debug.assert(items.len == order.len);
    let former = std.array_list.Managed(ValueId).init(allocator);
    defer former.deinit();
    former.appendSlice(items)?;
    let i: usize = 0;
    while (i < items.len) : (i += 1) {
        items[i] = former.items[@as(usize, order[i].original)];
    }
}

pub struct SsaState {
    allocator: std.mem.Allocator,
    states: std.array_list.Managed(BlockState),
    listed_blocks: std.array_list.Managed(BlockId),
    listed_variables: std.array_list.Managed(LocalVariable),
    definitions: Definitions,
    pending_reads: std.array_list.Managed(PendingRead),
    headers_with_late_parameters: std.array_list.Managed(BlockId),
    observed_values: std.AutoHashMap(u32, void),
    variables: std.array_list.Managed(VariableState),
    narrowed_from: std.AutoHashMap(u32, NarrowedName),
    narrowings: std.array_list.Managed(Narrowing),
    ended_block_count: u32,
    steps_through_every_join: bool,

    static fn init(allocator: std.mem.Allocator): SsaState {
        return SsaState{
            allocator: allocator,
            states: std.array_list.Managed(BlockState).init(allocator),
            listed_blocks: std.array_list.Managed(BlockId).init(allocator),
            listed_variables: std.array_list.Managed(LocalVariable).init(allocator),
            definitions: Definitions.init(allocator),
            pending_reads: std.array_list.Managed(PendingRead).init(allocator),
            headers_with_late_parameters: std.array_list.Managed(BlockId).init(allocator),
            observed_values: std.AutoHashMap(u32, void).init(allocator),
            variables: std.array_list.Managed(VariableState).init(allocator),
            narrowed_from: std.AutoHashMap(u32, NarrowedName).init(allocator),
            narrowings: std.array_list.Managed(Narrowing).init(allocator),
            ended_block_count: 0,
            steps_through_every_join: false,
        };
    }

    ~init() {
        _.states.deinit();
        _.listed_blocks.deinit();
        _.listed_variables.deinit();
        _.definitions.~init();
        for (*pr of _.pending_reads.items) {
            switch (pr.*) {
                .SinglePredecessor => {},
                .Join => |*j| j.predecessors.deinit(),
            }
        }
        _.pending_reads.deinit();
        _.headers_with_late_parameters.deinit();
        _.observed_values.deinit();
        _.variables.deinit();
        _.narrowed_from.deinit();
        _.narrowings.deinit();
    }

    fn recycle(move _): SsaState {
        const alloc = _.allocator;
        let narrowed = move _.narrowed_from;
        if (narrowed.capacity() > MAX_SPARE_DEFINITIONS) {
            narrowed.deinit();
            narrowed = std.AutoHashMap(u32, NarrowedName).init(alloc);
        } else {
            narrowed.clearRetainingCapacity();
        }
        let observed = move _.observed_values;
        if (observed.capacity() > MAX_SPARE_OBSERVED_VALUES) {
            observed.deinit();
            observed = std.AutoHashMap(u32, void).init(alloc);
        } else {
            observed.clearRetainingCapacity();
        }
        let pending = move _.pending_reads;
        for (*pr of pending.items) {
            switch (pr.*) {
                .SinglePredecessor => {},
                .Join => |*j| j.predecessors.deinit(),
            }
        }
        return SsaState{
            allocator: alloc,
            states: recycleVector(BlockState, move _.states, MAX_SPARE_BLOCK_STATES),
            listed_blocks: recycleVector(BlockId, move _.listed_blocks, 4 * MAX_SPARE_BLOCK_STATES),
            listed_variables: recycleVector(LocalVariable, move _.listed_variables, MAX_SPARE_VARIABLES),
            definitions: _.definitions.recycle(),
            pending_reads: recycleVector(PendingRead, move pending, MAX_SPARE_PENDING_READS),
            headers_with_late_parameters: recycleVector(BlockId, move _.headers_with_late_parameters, MAX_SPARE_BLOCK_STATES),
            observed_values: move observed,
            variables: recycleVector(VariableState, move _.variables, MAX_SPARE_VARIABLES),
            narrowed_from: move narrowed,
            narrowings: recycleVector(Narrowing, move _.narrowings, MAX_SPARE_VARIABLES),
            ended_block_count: 0,
            steps_through_every_join: _.steps_through_every_join,
        };
    }

    fn addBlock(*_)! { _.states.append(BlockState.default())?; }
    fn addPredecessor(*_, block: BlockId, predecessor: BlockId)! { _.states.items[block.index()].predecessors.push(BlockId, &_.listed_blocks, predecessor)?; }
    fn predecessorsOf(block: BlockId): []const BlockId { return _.states.items[block.index()].predecessors.items(BlockId, _.listed_blocks.items); }
    fn isSealed(block: BlockId): bool { return _.states.items[block.index()].is_sealed; }
    fn isLoopHeader(block: BlockId): bool { return _.states.items[block.index()].is_loop_header; }
    fn predecessorCount(block: BlockId): usize { return _.states.items[block.index()].predecessors.len(); }
    fn variableCount(): u32 { return @intCast(_.variables.items.len); }

    fn createVariable(*_, declared: TypeId?): LocalVariable! {
        const variable = LocalVariable.new(_.variableCount());
        _.variables.append(VariableState{
            declared: declared,
            stores: StoreCount.Never,
            definition_blocks: ListInArena.EMPTY,
            is_narrowed: false,
            are_definitions_ordered: false,
            place_among_modified: 0,
        })?;
        return variable;
    }

    fn recordDefinitionBlock(*_, variable: LocalVariable, block: BlockId)! {
        if (_.variables.items[variable.index()].are_definitions_ordered) {
            _.recordOrderedDefinition(variable, block)?;
            return;
        }
        const recorded = _.variables.items[variable.index()].definition_blocks.items(BlockId, _.listed_blocks.items);
        for (existing of recorded) {
            if (existing.eql(block)) return;
        }
        _.variables.items[variable.index()].definition_blocks.push(BlockId, &_.listed_blocks, block)?;
        if (_.variables.items[variable.index()].definition_blocks.len() > MAX_SHORTCUT_DEFINITION_BLOCKS) {
            _.variables.items[variable.index()].are_definitions_ordered = true;
            let blocks_copy = std.array_list.Managed(BlockId).init(_.allocator);
            defer blocks_copy.deinit();
            const cur_rec = _.variables.items[variable.index()].definition_blocks.items(BlockId, _.listed_blocks.items);
            blocks_copy.appendSlice(cur_rec)?;
            _.variables.items[variable.index()].definition_blocks.clear();
            const ctx = EndedAtCtx{ states: _.states.items };
            std.mem.sort(BlockId, blocks_copy.items, ctx, endedAtLessThan);
            for (b of blocks_copy.items) {
                _.recordOrderedDefinition(variable, b)?;
            }
        }
    }

    fn recordOrderedDefinition(*_, variable: LocalVariable, block: BlockId)! {
        const ended_at = _.states.items[block.index()].ended_at;
        if (ended_at == 0) {
            const defined = _.states.items[block.index()].defined_variables.items(LocalVariable, _.listed_variables.items);
            if (defined.len == 0 || !defined[defined.len - 1].eql(variable)) {
                _.states.items[block.index()].defined_variables.push(LocalVariable, &_.listed_variables, variable)?;
            }
            return;
        }
        let blocks = _.variables.items[variable.index()].definition_blocks;
        const items = blocks.items(BlockId, _.listed_blocks.items);
        let place = items.len;
        if (items.len > 0 && _.states.items[items[items.len - 1].index()].ended_at >= ended_at) {
            let lo: usize = 0;
            let hi: usize = items.len;
            while (lo < hi) {
                const mid = lo + (hi - lo) / 2;
                if (_.states.items[items[mid].index()].ended_at < ended_at) {
                    lo = mid + 1;
                } else {
                    hi = mid;
                }
            }
            place = lo;
        }
        const already_there = place < items.len && items[place].eql(block);
        if (!already_there) {
            blocks.push(BlockId, &_.listed_blocks, block)?;
            let mut_items = blocks.itemsMut(BlockId, _.listed_blocks.items);
            let i = mut_items.len - 1;
            while (i > place) : (i -= 1) {
                mut_items[i] = mut_items[i - 1];
            }
            mut_items[place] = block;
            _.variables.items[variable.index()].definition_blocks = blocks;
        }
    }

    fn endBlock(*_, block: BlockId)! {
        _.ended_block_count += 1;
        _.states.items[block.index()].ended_at = _.ended_block_count;
        const defined = _.states.items[block.index()].defined_variables;
        _.states.items[block.index()].defined_variables = ListInArena.EMPTY;
        let index: usize = 0;
        while (index < defined.len()) : (index += 1) {
            const variable = defined.items(LocalVariable, _.listed_variables.items)[index];
            _.recordOrderedDefinition(variable, block)?;
        }
    }

    fn findShortcutInOrderOfEnds(
        definition_blocks: []const BlockId,
        block: BlockId,
        current: DominatorLink,
    ): Shortcut {
        if (_.steps_through_every_join) {
            return Shortcut.No;
        }
        const raw_end = _.states.items[block.index()].ended_at;
        const end_val = if (raw_end == 0) std.math.maxInt(u32) else raw_end;
        let last_opt: BlockId? = null;
        if (definition_blocks.len > 0) {
            const tail = definition_blocks[definition_blocks.len - 1];
            if (_.states.items[tail.index()].ended_at < end_val) {
                last_opt = tail;
            } else {
                let lo: usize = 0;
                let hi: usize = definition_blocks.len;
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    if (_.states.items[definition_blocks[mid].index()].ended_at < end_val) {
                        lo = mid + 1;
                    } else {
                        hi = mid;
                    }
                }
                if (lo > 0) {
                    last_opt = definition_blocks[lo - 1];
                }
            }
        }
        const last_end: u32 = if (last_opt != null) _.states.items[last_opt.?.index()].ended_at else 0;
        let found = block;
        let link = current;
        while (link.depth > current.ordered_from && _.states.items[link.parent.index()].ended_at >= last_end) {
            let next_blk = link.parent;
            if (jdom := _.states.items[link.jump.index()].dominator) {
                if (jdom.depth >= current.ordered_from && _.states.items[link.jump.index()].ended_at >= last_end) {
                    next_blk = link.jump;
                }
            }
            found = next_blk;
            if (ndom := _.states.items[found.index()].dominator) {
                link = ndom;
            } else {
                return Shortcut.No;
            }
        }
        if (found.eql(block)) {
            return Shortcut.No;
        }
        return Shortcut{ To: found };
    }

    fn recordObservedValue(*_, value: ValueId, first_value_of_read: usize)! {
        if (value.index() >= first_value_of_read && _.pending_reads.items.len > 0) {
            _.observed_values.put(value.toWord(), {})?;
        }
    }

    fn originOf(value: ValueId): ValueId {
        if (_.narrowed_from.count() == 0) {
            return value;
        }
        if (name := _.narrowed_from.get(value.toWord())) {
            return name.origin;
        }
        return value;
    }

    fn recordNarrowedName(*_, narrowed: ValueId, value: ValueId, block: BlockId)! {
        const tested = _.narrowed_from.get(value.toWord());
        const origin = if (tested != null) tested.?.origin else value;
        const depth: u32 = if (tested != null) tested.?.depth + 1 else 1;
        _.narrowed_from.put(narrowed.toWord(), NarrowedName{
            value: value,
            origin: origin,
            depth: depth,
            block: block,
            read_count: 0,
        })?;
    }

    fn findValueBehindTests(first_in: ValueId, second_in: ValueId): ValueId? {
        const origin = _.originOf(first_in);
        if (!origin.eql(_.originOf(second_in))) {
            return null;
        }
        let first = first_in;
        let second = second_in;
        while (!first.eql(second)) {
            if (first.eql(origin) || second.eql(origin)) {
                return origin;
            }
            const first_name = _.narrowed_from.get(first.toWord()).?;
            const second_name = _.narrowed_from.get(second.toWord()).?;
            if (first_name.depth >= second_name.depth) {
                first = first_name.value;
            }
            if (second_name.depth >= first_name.depth) {
                second = second_name.value;
            }
        }
        return first;
    }

    fn countRead(*_, value: ValueId) {
        if (_.narrowed_from.count() != 0) {
            _.countReadOfNarrowedName(value);
        }
    }

    fn countReadOfNarrowedName(*_, value: ValueId) {
        if (entry := _.narrowed_from.getPtr(value.toWord())) {
            entry.read_count += 1;
        }
    }

    fn takeBackRead(*_, value: ValueId) {
        if (entry := _.narrowed_from.getPtr(value.toWord())) {
            entry.read_count -= 1;
        }
    }

    fn collectUnreadNames(allocator: std.mem.Allocator): (std.array_list.Managed(UnreadName))! {
        let out = std.array_list.Managed(UnreadName).init(allocator);
        errdefer out.deinit();
        let it = _.narrowed_from.iterator();
        while (entry := it.next()) {
            if (entry.value_ptr.read_count == 0) {
                out.append(UnreadName{
                    narrowed: ValueId.fromWord(entry.key_ptr.*),
                    block: entry.value_ptr.block,
                })?;
            }
        }
        return out;
    }

    fn joinArrivingValues(variable: LocalVariable, first: ValueId, second: ValueId): ValueId? {
        if (first.eql(second)) {
            return first;
        }
        if (_.variables.items[variable.index()].is_narrowed) {
            return _.findValueBehindTests(first, second);
        }
        return null;
    }

    fn findDominatingStore(variable: LocalVariable, block: BlockId): ValueId? {
        const state = &_.variables.items[variable.index()];
        switch (state.stores) {
            .Once => |once| {
                if (!_.dominates(once.block, block)) {
                    return null;
                }
                if (!once.has_narrowings) {
                    return once.value;
                }
                if (narrowed := _.findNarrowing(variable, block)) {
                    return narrowed;
                }
                return once.value;
            },
            .Never => return null,
            .Many => return null,
        }
    }

    fn findNarrowing(variable: LocalVariable, block: BlockId): ValueId? {
        let place = _.states.items[block.index()].narrowings;
        while (place != NO_NARROWING) {
            const node = _.narrowings.items[@as(usize, place - 1)];
            switch (node) {
                .Of => |of_item| {
                    if (of_item.variable.eql(variable)) {
                        return of_item.value;
                    }
                    return null;
                },
                .Fork => |fork| {
                    place = fork.sides[sideOf(variable, fork.bit)];
                },
            }
        }
        return null;
    }

    fn pushNarrowing(*_, narrowing: Narrowing): u32! {
        _.narrowings.append(narrowing)?;
        return @intCast(_.narrowings.items.len);
    }

    fn addNarrowing(*_, variable: LocalVariable, narrowed: ValueId, block: BlockId)! {
        let forks = std.array_list.Managed(ForkEntry).init(_.allocator);
        defer forks.deinit();
        let place = _.states.items[block.index()].narrowings;
        let added = _.pushNarrowing(Narrowing{ Of: NarrowingOf{ variable: variable, value: narrowed } })?;
        while (place != NO_NARROWING) {
            const node = _.narrowings.items[@as(usize, place - 1)];
            switch (node) {
                .Of => |of_item| {
                    if (of_item.variable.eql(variable)) break;
                    const bit: u32 = @intCast(@ctz(of_item.variable.raw ^ variable.raw));
                    let kept: usize = 0;
                    while (kept < forks.items.len && forks.items[kept].bit < bit) : (kept += 1) {}
                    const beside = if (kept < forks.items.len) forks.items[kept].place else place;
                    forks.shrinkRetainingCapacity(kept);
                    let sides: [2]u32 = [ beside, beside ];
                    sides[sideOf(variable, bit)] = added;
                    added = _.pushNarrowing(Narrowing{ Fork: NarrowingFork{ bit: bit, sides: sides } })?;
                    break;
                },
                .Fork => |fork| {
                    forks.append(ForkEntry{ place: place, bit: fork.bit, sides: fork.sides })?;
                    place = fork.sides[sideOf(variable, fork.bit)];
                },
            }
        }
        let fi = forks.items.len;
        while (fi > 0) {
            fi -= 1;
            const f = forks.items[fi];
            let sides = f.sides;
            sides[sideOf(variable, f.bit)] = added;
            added = _.pushNarrowing(Narrowing{ Fork: NarrowingFork{ bit: f.bit, sides: sides } })?;
        }
        _.states.items[block.index()].narrowings = added;
    }

    fn dominates(above: BlockId, block: BlockId): bool {
        if (link := _.states.items[above.index()].dominator) {
            if (anc := _.ancestorAt(block, link.depth)) {
                return anc.eql(above);
            }
        }
        return false;
    }

    fn findShortcut(variable: LocalVariable, block: BlockId): Shortcut {
        const cur_opt = _.states.items[block.index()].dominator;
        if (cur_opt == null) return Shortcut.No;
        const current = cur_opt.?;
        const state = &_.variables.items[variable.index()];
        const def_blocks = state.definition_blocks.items(BlockId, _.listed_blocks.items);
        if (state.are_definitions_ordered) {
            return _.findShortcutInOrderOfEnds(def_blocks, block, current);
        }
        let nearest: NearestLevel? = null;
        for (def_block of def_blocks) {
            const dom_opt = _.states.items[def_block.index()].dominator;
            if (dom := dom_opt) {
                if (!dom.root.eql(current.root)) continue;
            } else {
                continue;
            }
            const anc_opt = _.lowestCommonAncestor(def_block, block);
            if (anc_opt == null) continue;
            const anc = anc_opt.?;
            if (anc.eql(block) && !def_block.eql(block)) continue;
            const anc_dom = _.states.items[anc.index()].dominator;
            const depth: u32 = if (anc_dom != null) anc_dom.?.depth else 0;
            const level = if (anc.eql(def_block))
                NearestLevel{ depth: depth, is_definition: true }
            else
                NearestLevel{ depth: depth + 1, is_definition: false };
            let is_better = false;
            if (prev := nearest) {
                if (level.depth > prev.depth || (level.depth == prev.depth && level.is_definition && !prev.is_definition)) {
                    is_better = true;
                }
            } else {
                is_better = true;
            }
            if (is_better) nearest = level;
        }
        if (best := nearest) {
            if (best.depth >= current.depth) return Shortcut.No;
            const anc_opt = _.ancestorAt(block, best.depth);
            if (anc_opt == null) return Shortcut.No;
            const anc = anc_opt.?;
            if (best.is_definition) {
                if (def_val := _.definitions.get(anc, variable)) {
                    if (def_val.eql(PARAMETER_NOT_YET_MADE)) return Shortcut{ To: anc };
                    return Shortcut{ Value: def_val };
                }
                return Shortcut.No;
            }
            return Shortcut{ To: anc };
        }
        if (!current.root.eql(block)) return Shortcut{ To: current.root };
        return Shortcut.No;
    }

    fn ancestorAt(start_block: BlockId, depth: u32): BlockId? {
        let block = start_block;
        while (true) {
            const dom_opt = _.states.items[block.index()].dominator;
            if (dom_opt == null) return null;
            const dom = dom_opt.?;
            if (dom.depth <= depth) return block;
            const jdom_opt = _.states.items[dom.jump.index()].dominator;
            if (jdom_opt == null) return null;
            block = if (jdom_opt.?.depth >= depth) dom.jump else dom.parent;
        }
    }

    fn lowestCommonAncestor(a_in: BlockId, b_in: BlockId): BlockId? {
        const da_opt = _.states.items[a_in.index()].dominator;
        const db_opt = _.states.items[b_in.index()].dominator;
        if (da_opt == null || db_opt == null) return null;
        const depth = @min(da_opt.?.depth, db_opt.?.depth);
        const a_opt = _.ancestorAt(a_in, depth);
        const b_opt = _.ancestorAt(b_in, depth);
        if (a_opt == null || b_opt == null) return null;
        let a = a_opt.?;
        let b = b_opt.?;
        while (!a.eql(b)) {
            const dom_a_opt = _.states.items[a.index()].dominator;
            const dom_b_opt = _.states.items[b.index()].dominator;
            if (dom_a_opt == null || dom_b_opt == null) return null;
            const dom_a = dom_a_opt.?;
            const dom_b = dom_b_opt.?;
            if (dom_a.depth == 0) return null;
            if (!dom_a.jump.eql(dom_b.jump)) {
                a = dom_a.jump;
                b = dom_b.jump;
            } else {
                a = dom_a.parent;
                b = dom_b.parent;
            }
        }
        return a;
    }

    fn linkDominator(*_, block: BlockId)! {
        if (_.states.items[block.index()].is_loop_header) {
            _.linkLoopHeaders(block)?;
            return;
        }
        let has_unlinked = false;
        for (pred of _.predecessorsOf(block)) {
            if (_.isUnlinkedLoopHeader(pred)) {
                has_unlinked = true;
                break;
            }
        }
        if (has_unlinked) {
            let idx: usize = 0;
            const count = _.predecessorCount(block);
            while (idx < count) : (idx += 1) {
                const pred = _.predecessorsOf(block)[idx];
                _.linkLoopHeaders(pred)?;
            }
        }
        const link = _.findLinkBelow(block, _.predecessorsOf(block));
        _.setDominator(block, link);
    }

    fn setDominator(*_, block: BlockId, link: DominatorLink) {
        const narrowings = _.states.items[link.parent.index()].narrowings;
        _.states.items[block.index()].dominator = link;
        _.states.items[block.index()].narrowings = narrowings;
    }

    fn isUnlinkedLoopHeader(block: BlockId): bool {
        const st = &_.states.items[block.index()];
        return st.is_loop_header && st.dominator == null;
    }

    fn linkLoopHeaders(*_, start_block: BlockId)! {
        let unlinked = std.array_list.Managed(BlockId).init(_.allocator);
        defer unlinked.deinit();
        let block = start_block;
        while (true) {
            const st = &_.states.items[block.index()];
            if (!st.is_loop_header || st.dominator != null) break;
            st.dominator = DominatorLink.makeRoot(block);
            unlinked.append(block)?;
            const preds = _.predecessorsOf(block);
            if (preds.len == 0) break;
            block = preds[0];
        }
        let i = unlinked.items.len;
        while (i > 0) {
            i -= 1;
            const header = unlinked.items[i];
            const preds = _.predecessorsOf(header);
            if (preds.len > 0) {
                const entering: [1]BlockId = [ preds[0] ];
                _.linkBelow(header, entering[0..1]);
            }
        }
    }

    fn linkBelow(*_, block: BlockId, predecessors: []const BlockId) {
        const link = _.findLinkBelow(block, predecessors);
        _.setDominator(block, link);
    }

    fn findLinkBelow(block: BlockId, predecessors: []const BlockId): DominatorLink {
        let parent_opt: BlockId? = null;
        let is_first = true;
        let is_ordered = true;
        let last_end: u32 = 0;
        let ordered_from: u32 = 0;
        for (pred of predecessors) {
            const st = &_.states.items[pred.index()];
            const dom_opt = st.dominator;
            if (dom := dom_opt) {
                if (_.isNeverEntered(dom.root)) {
                    is_ordered = is_ordered && dom.root.eql(pred);
                    continue;
                }
            }
            is_ordered = is_ordered && (st.ended_at != 0);
            if (st.ended_at > last_end) last_end = st.ended_at;
            const pred_ord = if (dom_opt != null) dom_opt.?.ordered_from else std.math.maxInt(u32);
            if (pred_ord > ordered_from) ordered_from = pred_ord;
            if (is_first) {
                parent_opt = if (dom_opt != null) pred else null;
            } else if (p := parent_opt) {
                parent_opt = _.lowestCommonAncestor(p, pred);
            }
            is_first = false;
        }
        if (parent := parent_opt) {
            if (dom := _.states.items[parent.index()].dominator) {
                if (!dom.root.eql(block)) {
                    if (jdom := _.states.items[dom.jump.index()].dominator) {
                        if (njdom := _.states.items[jdom.jump.index()].dominator) {
                            const is_even = (dom.depth - jdom.depth) == (jdom.depth - njdom.depth);
                            const own_end = _.states.items[block.index()].ended_at;
                            const is_in_order = is_ordered
                                && ordered_from <= dom.depth
                                && (own_end == 0 || last_end < own_end);
                            return DominatorLink{
                                parent: parent,
                                jump: if (is_even) jdom.jump else parent,
                                depth: dom.depth + 1,
                                root: dom.root,
                                ordered_from: if (is_in_order) dom.ordered_from else dom.depth + 1,
                            };
                        }
                    }
                }
            }
        }
        return DominatorLink.makeRoot(block);
    }

    fn isNeverEntered(block: BlockId): bool {
        if (block.eql(ENTRY_BLOCK)) return false;
        const st = &_.states.items[block.index()];
        return st.is_sealed && st.predecessors.isEmpty();
    }

    fn uniquePredecessors(block: BlockId): (std.array_list.Managed(BlockId))! {
        let preds = std.array_list.Managed(BlockId).init(_.allocator);
        errdefer preds.deinit();
        let is_sorted = true;
        for (pred of _.predecessorsOf(block)) {
            if (_.isNeverEntered(pred)) continue;
            if (preds.items.len > 0 && preds.items[preds.items.len - 1].eql(pred)) continue;
            if (preds.items.len > 0 && preds.items[preds.items.len - 1].toWord() >= pred.toWord()) {
                is_sorted = false;
            }
            preds.append(pred)?;
        }
        if (!is_sorted && preds.items.len > 1) {
            const empty_ctx: void = undefined;
            std.mem.sort(BlockId, preds.items, empty_ctx, blockIdLessThan);
            let write_idx: usize = 1;
            let read_idx: usize = 1;
            while (read_idx < preds.items.len) : (read_idx += 1) {
                if (!preds.items[read_idx].eql(preds.items[write_idx - 1])) {
                    preds.items[write_idx] = preds.items[read_idx];
                    write_idx += 1;
                }
            }
            preds.shrinkRetainingCapacity(write_idx);
        }
        return preds;
    }
}

pub fn writeVariable(builder: *FunctionBuilder, variable: LocalVariable, value: ValueId)! {
    if (mustSplitBeforeStore(builder, variable)) {
        splitCurrentBlock(builder)?;
    }
    defineVariable(builder, variable, value)?;
}

pub fn writeVariableKeptInField(builder: *FunctionBuilder, variable: LocalVariable, value: ValueId)! {
    const covering = builder.handlerOf(builder.current_block);
    const reads_fields = covering != null && covering.?.reads_fields;
    if (!reads_fields && mustSplitBeforeStore(builder, variable)) {
        splitCurrentBlock(builder)?;
    }
    defineVariable(builder, variable, value)?;
}

fn defineVariable(builder: *FunctionBuilder, variable: LocalVariable, value: ValueId)! {
    const block = builder.current_block;
    const is_open = builder.isOpen();
    builder.ssa.definitions.insert(block, variable, value)?;
    builder.ssa.recordDefinitionBlock(variable, block)?;
    const cur = builder.ssa.variables.items[variable.index()].stores;
    const next_stores: StoreCount = switch (cur) {
        .Never => StoreCount{
            Once: OnceStore{ value: value, block: block, has_narrowings: false },
        },
        .Once => |once| if (once.block.eql(block) && is_open)
            StoreCount{
                Once: OnceStore{ value: value, block: block, has_narrowings: once.has_narrowings },
            }
        else
            StoreCount.Many,
        .Many => StoreCount.Many,
    };
    builder.ssa.variables.items[variable.index()].stores = next_stores;
}

pub fn writeVariableAt(builder: *FunctionBuilder, place: Place, variable: LocalVariable, value: ValueId)! {
    const covering = builder.handlerOf(place.block);
    if (cov := covering) {
        if (variable.raw < cov.visible_variable_count) {
            @panic("a store that a handler sees begins a block");
        }
    }
    const state = &builder.ssa.variables.items[variable.index()];
    switch (state.stores) {
        .Never => {},
        else => std.debug.assert(false),
    }
    state.stores = StoreCount{
        Once: OnceStore{ value: value, block: place.block, has_narrowings: false },
    };
    builder.ssa.definitions.insert(place.block, variable, value)?;
    builder.ssa.recordDefinitionBlock(variable, place.block)?;
}

pub fn valueBehindTests(builder: *const FunctionBuilder, value: ValueId): ValueId {
    return builder.ssa.originOf(value);
}

pub fn writeNarrowedVariable(
    builder: *FunctionBuilder,
    variable: LocalVariable,
    narrowed: ValueId,
    value: ValueId,
)! {
    const block = builder.current_block;
    builder.ssa.recordNarrowedName(narrowed, value, block)?;
    builder.ssa.variables.items[variable.index()].is_narrowed = true;
    writeVariable(builder, variable, narrowed)?;
}

pub fn narrowStableVariable(
    builder: *FunctionBuilder,
    variable: LocalVariable,
    narrowed: ValueId,
    value: ValueId,
)! {
    const block = builder.current_block;
    switch (builder.ssa.variables.items[variable.index()].stores) {
        .Once => |*once| {
            once.has_narrowings = true;
            builder.ssa.recordNarrowedName(narrowed, value, block)?;
            std.debug.assert(builder.isOpen() && builder.ssa.states.items[block.index()].dominator != null);
            builder.ssa.addNarrowing(variable, narrowed, block)?;
        },
        else => {
            writeNarrowedVariable(builder, variable, narrowed, value)?;
        },
    }
}

pub fn isUndefined(builder: *const FunctionBuilder, value: ValueId): bool {
    if (op := builder.opcodeOf(value)) return op == Opcode.Undefined;
    return false;
}
pub fn isAbsent(builder: *const FunctionBuilder, value: ValueId): bool {
    if (op := builder.opcodeOf(value)) return op == Opcode.Absent;
    return false;
}
pub fn isUndefinedOrNull(builder: *const FunctionBuilder, value: ValueId): bool {
    if (op := builder.opcodeOf(value)) return op == Opcode.Undefined || op == Opcode.Null;
    return false;
}
pub fn isConstant(builder: *const FunctionBuilder, value: ValueId): bool {
    if (op := builder.opcodeOf(value)) {
        return switch (op) {
            .Undefined, .Null, .Boolean, .Integer, .Double, .String, .BigInt => true,
            else => false,
        };
    }
    return false;
}
pub fn isNewClosure(builder: *const FunctionBuilder, value: ValueId): bool {
    if (op := builder.opcodeOf(value)) return op == Opcode.NewClosure;
    return false;
}

fn mustSplitBeforeStore(builder: *const FunctionBuilder, variable: LocalVariable): bool {
    const blk = &builder.blocks.items[builder.current_block.index()];
    const cov_opt = blk.handler();
    if (cov_opt == null) return false;
    const is_visible = variable.raw < cov_opt.?.visible_variable_count;
    return builder.isOpen() && is_visible && blk.value_count != 0;
}

fn splitCurrentBlock(builder: *FunctionBuilder)! {
    const covering = builder.handlerOf(builder.current_block);
    const next = builder.createBlock(covering)?;
    const empty_fields: [0]u32 = undefined;
    const edges: [1]Edge = [ Edge.to(next) ];
    builder.terminate(TerminatorKind.Jump, empty_fields[0..0], edges[0..1])?;
    seal(builder, next)?;
    builder.switchTo(next);
}

pub fn declareLoopHeader(builder: *FunctionBuilder, block: BlockId, modified: []const LocalVariable)! {
    std.debug.assert(!builder.ssa.isSealed(block));
    std.debug.assert(builder.blocks.items[block.index()].variable_parameters.isEmpty());
    builder.ssa.states.items[block.index()].is_loop_header = true;
    for (variable of modified) {
        if (builder.ssa.definitions.get(block, variable) == null) {
            recordComputedDefinition(builder, variable, block, PARAMETER_NOT_YET_MADE)?;
            builder.ssa.states.items[block.index()].modified_variables.push(
                LocalVariable,
                &builder.ssa.listed_variables,
                variable,
            )?;
        }
    }
}

pub fn seal(builder: *FunctionBuilder, block: BlockId)! {
    if (builder.ssa.states.items[block.index()].is_sealed) return;
    builder.ssa.states.items[block.index()].is_sealed = true;
    const has_incomplete = !builder.ssa.states.items[block.index()].incomplete_variables.isEmpty();
    builder.ssa.linkDominator(block)?;
    if (has_incomplete) {
        completeVariables(builder, block)?;
    }
}

fn completeVariables(builder: *FunctionBuilder, block: BlockId)! {
    const incomplete_vars = builder.ssa.states.items[block.index()].incomplete_variables;
    builder.ssa.states.items[block.index()].incomplete_variables = ListInArena.EMPTY;
    const modified_vars = builder.ssa.states.items[block.index()].modified_variables;
    if (incomplete_vars.len() > 1 && !modified_vars.isEmpty()) {
        orderParametersAsDeclared(builder, block, incomplete_vars, modified_vars)?;
    }
    if (!modified_vars.isEmpty()) {
        builder.ssa.states.items[block.index()].parameter_variables = incomplete_vars;
    }
    let idx: usize = 0;
    while (idx < incomplete_vars.len()) : (idx += 1) {
        const variable = incomplete_vars.items(LocalVariable, builder.ssa.listed_variables.items)[idx];
        let preds = builder.ssa.uniquePredecessors(block)?;
        defer preds.deinit();
        for (pred of preds.items) {
            const val = readVariableIn(builder, variable, pred)?;
            appendArgument(builder, pred, block, val)?;
        }
    }
}

fn orderParametersAsDeclared(
    builder: *FunctionBuilder,
    block: BlockId,
    incomplete_vars: ListInArena,
    modified_vars: ListInArena,
)! {
    const params = builder.blocks.items[block.index()].variable_parameters;
    if (params.len() != incomplete_vars.len()) return;
    let place: usize = 0;
    while (place < modified_vars.len()) : (place += 1) {
        const v = modified_vars.items(LocalVariable, builder.ssa.listed_variables.items)[place];
        builder.ssa.variables.items[v.index()].place_among_modified = @intCast(place);
    }
    const vars_slice = incomplete_vars.items(LocalVariable, builder.ssa.listed_variables.items);
    const params_slice = params.items(ValueId, builder.listed_values.items);
    let made = std.array_list.Managed(MadeParam).init(builder.allocator);
    defer made.deinit();
    made.ensureTotalCapacity(vars_slice.len)?;
    let i: usize = 0;
    while (i < vars_slice.len) : (i += 1) {
        const v = vars_slice[i];
        made.appendAssumeCapacity(MadeParam{
            place: builder.ssa.variables.items[v.index()].place_among_modified,
            variable: v,
            parameter: params_slice[i],
        });
    }
    const empty_ctx: void = undefined;
    std.mem.sort(MadeParam, made.items, empty_ctx, madeParamLessThan);
    let vars_mut = incomplete_vars.itemsMut(LocalVariable, builder.ssa.listed_variables.items);
    let params_mut = params.itemsMut(ValueId, builder.listed_values.items);
    i = 0;
    while (i < made.items.len) : (i += 1) {
        vars_mut[i] = made.items[i].variable;
        params_mut[i] = made.items[i].parameter;
    }
}

pub fn orderLateParametersAsDeclared(builder: *FunctionBuilder)! {
    let headers = std.array_list.Managed(BlockId).init(builder.allocator);
    defer headers.deinit();
    headers.appendSlice(builder.ssa.headers_with_late_parameters.items)?;
    builder.ssa.headers_with_late_parameters.clearRetainingCapacity();
    if (headers.items.len > 1) {
        const empty_ctx: void = undefined;
        std.mem.sort(BlockId, headers.items, empty_ctx, blockIdLessThan);
        let write_idx: usize = 1;
        let read_idx: usize = 1;
        while (read_idx < headers.items.len) : (read_idx += 1) {
            if (!headers.items[read_idx].eql(headers.items[write_idx - 1])) {
                headers.items[write_idx] = headers.items[read_idx];
                write_idx += 1;
            }
        }
        headers.shrinkRetainingCapacity(write_idx);
    }
    for (block of headers.items) {
        const st = &builder.ssa.states.items[block.index()];
        const variables = st.parameter_variables;
        const modified_vars = st.modified_variables;
        const params = builder.blocks.items[block.index()].variable_parameters;
        if (params.len() != variables.len() || params.len() < 2) continue;
        let place: usize = 0;
        while (place < modified_vars.len()) : (place += 1) {
            const v = modified_vars.items(LocalVariable, builder.ssa.listed_variables.items)[place];
            builder.ssa.variables.items[v.index()].place_among_modified = @intCast(place);
        }
        let order = std.array_list.Managed(OrderPair).init(builder.allocator);
        defer order.deinit();
        const var_slice = variables.items(LocalVariable, builder.ssa.listed_variables.items);
        order.ensureTotalCapacity(var_slice.len)?;
        let idx: u32 = 0;
        let already_sorted = true;
        for (v of var_slice) {
            const p = builder.ssa.variables.items[v.index()].place_among_modified;
            if (order.items.len > 0 && order.items[order.items.len - 1].place > p) {
                already_sorted = false;
            }
            order.appendAssumeCapacity(OrderPair{ place: p, original: idx });
            idx += 1;
        }
        if (already_sorted) continue;
        const empty_ctx: void = undefined;
        std.mem.sort(OrderPair, order.items, empty_ctx, orderPairLessThan);
        layInOrder(builder.allocator, params.itemsMut(ValueId, builder.listed_values.items), order.items)?;
        let preds = builder.ssa.uniquePredecessors(block)?;
        defer preds.deinit();
        for (pred of preds.items) {
            layEdgeArgumentsInOrder(builder, pred, block, order.items)?;
        }
    }
}

fn layEdgeArgumentsInOrder(
    builder: *FunctionBuilder,
    predecessor: BlockId,
    block: BlockId,
    order: []const OrderPair,
)! {
    const pred_blk = &builder.blocks.items[predecessor.index()];
    if (term := pred_blk.terminator) {
        if (places := builder.targets_by_block.find(term.targets, block)) {
            for (bp of places) {
                const target = &builder.targets.items[@as(usize, bp.place)];
                layInOrder(
                    builder.allocator,
                    target.variable_arguments.itemsMut(ValueId, builder.listed_values.items),
                    order,
                )?;
            }
        } else {
            let ti = @as(usize, term.targets.start);
            const te = @as(usize, term.targets.end);
            while (ti < te) : (ti += 1) {
                const target = &builder.targets.items[ti];
                if (target.block.eql(block)) {
                    layInOrder(
                        builder.allocator,
                        target.variable_arguments.itemsMut(ValueId, builder.listed_values.items),
                        order,
                    )?;
                }
            }
        }
    }
    if (pred_blk.covering != null && pred_blk.covering.?.edge.block.eql(block)) {
        layInOrder(
            builder.allocator,
            pred_blk.covering.?.edge.variable_arguments.itemsMut(ValueId, builder.listed_values.items),
            order,
        )?;
    }
}

pub fn readVariable(builder: *FunctionBuilder, variable: LocalVariable): ValueId! {
    const value = readVariableIn(builder, variable, builder.current_block)?;
    builder.ssa.countRead(value);
    return value;
}

fn readVariableIn(builder: *FunctionBuilder, variable: LocalVariable, block: BlockId): ValueId! {
    if (val := builder.ssa.findDominatingStore(variable, block)) {
        return val;
    }
    return readVariableWithoutDominatingStore(builder, variable, block);
}

fn readVariableWithoutDominatingStore(
    builder: *FunctionBuilder,
    variable: LocalVariable,
    start_block: BlockId,
): ValueId! {
    std.debug.assert(builder.ssa.pending_reads.items.len == 0 && builder.ssa.observed_values.count() == 0);
    const first_value_of_read = builder.values.items.len;
    let block = start_block;
    while (true) {
        const value = findDefinition(builder, variable, block, first_value_of_read)?;
        const step = resolvePendingReads(builder, variable, value)?;
        switch (step) {
            .ContinueBlock => |pred| {
                block = pred;
            },
            .DoneValue => |done| {
                if (builder.ssa.observed_values.count() != 0) {
                    builder.ssa.observed_values.clearRetainingCapacity();
                }
                return done;
            },
        }
    }
}

fn findDefinition(
    builder: *FunctionBuilder,
    variable: LocalVariable,
    start_block: BlockId,
    first_value_of_read: usize,
): ValueId! {
    let block = start_block;
    let single_pred_run: usize = 0;
    while (true) {
        const def_opt = builder.ssa.definitions.get(block, variable);
        const makes_parameter = def_opt != null && def_opt.?.eql(PARAMETER_NOT_YET_MADE);
        if (def := def_opt) {
            if (!makes_parameter) {
                builder.ssa.recordObservedValue(def, first_value_of_read)?;
                return def;
            }
        }
        const should_try_shortcut = !makes_parameter
            && (builder.ssa.predecessorCount(block) != 1 || (single_pred_run % 4) == 3);
        if (should_try_shortcut) {
            const sc = builder.ssa.findShortcut(variable, block);
            switch (sc) {
                .Value => |def| {
                    builder.ssa.recordObservedValue(def, first_value_of_read)?;
                    return def;
                },
                .To => |ancestor| {
                    block = ancestor;
                    continue;
                },
                .No => {},
            }
        }
        const st = &builder.ssa.states.items[block.index()];
        const is_sealed = st.is_sealed;
        const pred_count = st.predecessors.len();
        const is_pass_through = !makes_parameter && (st.is_loop_header || (is_sealed && pred_count == 1));
        const is_run_exhausted = single_pred_run > builder.ssa.states.items.len;
        if (is_pass_through && pred_count > 0 && !is_run_exhausted) {
            const prev_block = block;
            block = builder.ssa.predecessorsOf(prev_block)[0];
            builder.ssa.pending_reads.append(PendingRead{ SinglePredecessor: prev_block })?;
            single_pred_run += 1;
            continue;
        }
        if (!is_sealed) {
            return createIncompleteParameter(builder, variable, block);
        }
        if (pred_count == 0 || is_run_exhausted) {
            return createUndefinedValue(builder, variable, block);
        }
        let preds = builder.ssa.uniquePredecessors(block)?;
        if (preds.items.len == 0) {
            preds.deinit();
            return createUndefinedValue(builder, variable, block);
        }
        const first = preds.items[0];
        const param = addVariableParameter(builder, variable, block)?;
        builder.ssa.definitions.insert(block, variable, param)?;
        if (makes_parameter) {
            builder.ssa.states.items[block.index()].parameter_variables.push(
                LocalVariable,
                &builder.ssa.listed_variables,
                variable,
            )?;
            builder.ssa.headers_with_late_parameters.append(block)?;
        }
        builder.ssa.pending_reads.append(PendingRead{
            Join: PendingJoin{
                block: block,
                parameter: param,
                predecessors: move preds,
                next: 0,
                single_value: null,
            },
        })?;
        block = first;
        single_pred_run = 0;
    }
}

fn resolvePendingReads(
    builder: *FunctionBuilder,
    variable: LocalVariable,
    start_value: ValueId,
): ResolveStep! {
    let value = start_value;
    while (builder.ssa.pending_reads.items.len > 0) {
        let pending_read = builder.ssa.pending_reads.pop().?;
        switch (pending_read) {
            .SinglePredecessor => |successor| {
                builder.ssa.definitions.insert(successor, variable, value)?;
            },
            .Join => |join_val| {
                let join = join_val;
                appendArgument(builder, join.predecessors.items[join.next], join.block, value)?;
                if (join.next == 0) {
                    join.single_value = value;
                } else if (single := join.single_value) {
                    join.single_value = builder.ssa.joinArrivingValues(variable, single, value);
                } else {
                    join.single_value = null;
                }
                join.next += 1;
                if (join.next < join.predecessors.items.len) {
                    const next_pred = join.predecessors.items[join.next];
                    builder.ssa.pending_reads.append(PendingRead{ Join: move join })?;
                    return ResolveStep{ ContinueBlock: next_pred };
                } else {
                    value = resolveJoin(builder, variable, &join)?;
                    join.predecessors.deinit();
                }
            },
        }
    }
    return ResolveStep{ DoneValue: value };
}

fn resolveJoin(builder: *FunctionBuilder, variable: LocalVariable, join: *const PendingJoin): ValueId! {
    const block = join.block;
    const param = join.parameter;
    const is_observed = builder.ssa.observed_values.contains(param.toWord());
    if (val := join.single_value) {
        if (!val.eql(param)
            && !is_observed
            && tryRemoveParameter(builder, block, param, join.predecessors.items))
        {
            builder.ssa.definitions.insert(block, variable, val)?;
            return val;
        }
    }
    builder.ssa.variables.items[variable.index()].stores = StoreCount.Many;
    if (!builder.ssa.variables.items[variable.index()].are_definitions_ordered) {
        builder.ssa.recordDefinitionBlock(variable, block)?;
    }
    return param;
}

fn addVariableParameter(builder: *FunctionBuilder, variable: LocalVariable, block: BlockId): ValueId! {
    if (landing := builder.blocks.items[block.index()].landing) {
        std.debug.assert(variable.raw < landing.visible_variable_count);
    }
    const declared = builder.ssa.variables.items[variable.index()].declared;
    const param = builder.addParameterValue(declared)?;
    builder.blocks.items[block.index()].variable_parameters.push(
        ValueId,
        &builder.listed_values,
        param,
    )?;
    return param;
}

fn createIncompleteParameter(builder: *FunctionBuilder, variable: LocalVariable, block: BlockId): ValueId! {
    const param = addVariableParameter(builder, variable, block)?;
    builder.ssa.states.items[block.index()].incomplete_variables.push(
        LocalVariable,
        &builder.ssa.listed_variables,
        variable,
    )?;
    recordComputedDefinition(builder, variable, block, param)?;
    return param;
}

fn createUndefinedValue(builder: *FunctionBuilder, variable: LocalVariable, block: BlockId): ValueId! {
    const empty_fields: [0]u32 = undefined;
    const value = builder.appendOperation(block, Opcode.Undefined, null, empty_fields[0..0], true)?;
    recordComputedDefinition(builder, variable, block, value)?;
    return value;
}

fn recordComputedDefinition(
    builder: *FunctionBuilder,
    variable: LocalVariable,
    block: BlockId,
    value: ValueId,
)! {
    builder.ssa.definitions.insert(block, variable, value)?;
    builder.ssa.variables.items[variable.index()].stores = StoreCount.Many;
    builder.ssa.recordDefinitionBlock(variable, block)?;
}

fn tryRemoveParameter(
    builder: *FunctionBuilder,
    block: BlockId,
    param: ValueId,
    predecessors: []const BlockId,
): bool {
    const var_params = &builder.blocks.items[block.index()].variable_parameters;
    const cur_items = var_params.items(ValueId, builder.listed_values.items);
    if (cur_items.len == 0 || !cur_items[cur_items.len - 1].eql(param)) {
        return false;
    }
    * = var_params.pop(ValueId, builder.listed_values.items);
    const param_count = var_params.len();
    const variables = &builder.ssa.states.items[block.index()].parameter_variables;
    if (variables.len() > param_count) {
        * = variables.pop(LocalVariable, builder.ssa.listed_variables.items);
    }
    for (pred of predecessors) {
        const pred_blk = &builder.blocks.items[pred.index()];
        if (term := pred_blk.terminator) {
            if (places := builder.targets_by_block.find(term.targets, block)) {
                for (bp of places) {
                    const target = &builder.targets.items[@as(usize, bp.place)];
                    if (arg := target.variable_arguments.pop(ValueId, builder.listed_values.items)) {
                        builder.ssa.takeBackRead(arg);
                    }
                }
            } else {
                let ti = @as(usize, term.targets.start);
                const te = @as(usize, term.targets.end);
                while (ti < te) : (ti += 1) {
                    const target = &builder.targets.items[ti];
                    if (target.block.eql(block)) {
                        if (arg := target.variable_arguments.pop(ValueId, builder.listed_values.items)) {
                            builder.ssa.takeBackRead(arg);
                        }
                    }
                }
            }
        }
        if (pred_blk.covering != null && pred_blk.covering.?.edge.block.eql(block)) {
            if (arg := pred_blk.covering.?.edge.variable_arguments.pop(ValueId, builder.listed_values.items)) {
                builder.ssa.takeBackRead(arg);
            }
        }
    }
    if (param.index() + 1 == builder.values.items.len) {
        * = builder.values.pop();
    }
    return true;
}

fn appendArgument(builder: *FunctionBuilder, predecessor: BlockId, block: BlockId, value: ValueId)! {
    const pred_blk = &builder.blocks.items[predecessor.index()];
    if (term := pred_blk.terminator) {
        if (places := builder.targets_by_block.find(term.targets, block)) {
            for (bp of places) {
                const target = &builder.targets.items[@as(usize, bp.place)];
                target.variable_arguments.push(ValueId, &builder.listed_values, value)?;
                builder.ssa.countRead(value);
            }
        } else {
            let ti = @as(usize, term.targets.start);
            const te = @as(usize, term.targets.end);
            while (ti < te) : (ti += 1) {
                const target = &builder.targets.items[ti];
                if (target.block.eql(block)) {
                    target.variable_arguments.push(ValueId, &builder.listed_values, value)?;
                    builder.ssa.countRead(value);
                }
            }
        }
    }
    if (pred_blk.covering != null && pred_blk.covering.?.edge.block.eql(block)) {
        pred_blk.covering.?.edge.variable_arguments.push(ValueId, &builder.listed_values, value)?;
        builder.ssa.countRead(value);
    }
}
