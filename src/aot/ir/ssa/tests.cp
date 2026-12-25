// Source: bun-v1.5.0 src/aot/ir/ssa/tests.rs | Eco: decouple

const NO_VALUE: u32 = 0xFFFF_FFFF;
const IS_PARAMETER: u32 = 0xFFFF_FFFE;
const ENTRY_BLOCK: u32 = 0;

const MAX_SPARE_BLOCK_STATES: usize = 64;
const MAX_SPARE_DEFINITIONS: usize = 128;
const MAX_SPARE_PENDING_READS: usize = 64;
const MAX_SPARE_OBSERVED_VALUES: usize = 64;
const MAX_SPARE_VARIABLES: usize = 64;
const MAX_SHORTCUT_DEFINITION_BLOCKS: usize = 8;

pub type BlockId = u32;
pub type ValueId = u32;
pub type LocalVariable = u32;

pub const TypeId = enum(u32) { unknown = 0, boolean = 1, number = 2, string_ty = 3 };
pub const Opcode = enum(u8) { parameter = 0, integer = 1, undefined_val = 2, type_of = 3, catch_val = 4 };
pub const TerminatorKind = enum(u8) { jump = 0, branch = 1, switch_term = 2, ret = 3, unreachable_term = 4 };
pub const HandlerRole = enum(u8) { catch_role = 0, finally_role = 1 };

pub struct HandlerId { target_block: BlockId, role: HandlerRole }
pub struct Edge { target: BlockId }
pub struct Terminator { kind: TerminatorKind, targets_start: u32, targets_end: u32 }
pub struct PendingValue { opcode: Opcode, next: u32, at: u32, int_val: i64, declared_type: TypeId? }
pub struct DominatorLink { parent: BlockId, jump: BlockId, root: BlockId, depth: u32 }
pub struct PendingRead { is_join: bool, block: BlockId }
pub const Shortcut = union(enum) { no: void, to: BlockId };
pub struct DefKey { block: u32, variable: u32 }
pub struct Diamond { arms: [2]BlockId, join: BlockId }
pub struct Place { block: BlockId }
pub struct BuiltBody { code_hash: u64, block_count: u32, value_count: u32 }

pub struct TargetEdge {
    block: BlockId,
    variable_arguments: std.array_list.Managed(ValueId),
    static fn init(allocator: std.mem.Allocator, block: BlockId): TargetEdge {
        return TargetEdge{ block: block, variable_arguments: std.array_list.Managed(ValueId).init(allocator) };
    }
    ~init() { _.variable_arguments.deinit(); }
}

pub struct PendingBlock {
    first_value: u32, last_value: u32, value_count: u32,
    parameters: std.array_list.Managed(ValueId), edge_results: std.array_list.Managed(ValueId),
    variable_parameters: std.array_list.Managed(ValueId), variable_parameter_vars: std.array_list.Managed(LocalVariable),
    handler: HandlerId?, handler_arguments: std.array_list.Managed(ValueId), terminator: Terminator?,
    static fn init(allocator: std.mem.Allocator, handler: HandlerId?): PendingBlock {
        return PendingBlock{
            first_value: NO_VALUE, last_value: NO_VALUE, value_count: 0,
            parameters: std.array_list.Managed(ValueId).init(allocator), edge_results: std.array_list.Managed(ValueId).init(allocator),
            variable_parameters: std.array_list.Managed(ValueId).init(allocator), variable_parameter_vars: std.array_list.Managed(LocalVariable).init(allocator),
            handler: handler, handler_arguments: std.array_list.Managed(ValueId).init(allocator), terminator: null,
        };
    }
    ~init() {
        _.parameters.deinit(); _.edge_results.deinit(); _.variable_parameters.deinit();
        _.variable_parameter_vars.deinit(); _.handler_arguments.deinit();
    }
}

pub struct BlockState {
    sealed: bool, is_loop_header: bool, ended_at: u32, dominator: DominatorLink?,
    predecessors: std.array_list.Managed(BlockId), loop_modified: std.array_list.Managed(LocalVariable),
    static fn init(allocator: std.mem.Allocator): BlockState {
        return BlockState{
            sealed: false, is_loop_header: false, ended_at: 0, dominator: null,
            predecessors: std.array_list.Managed(BlockId).init(allocator), loop_modified: std.array_list.Managed(LocalVariable).init(allocator),
        };
    }
    ~init() { _.predecessors.deinit(); _.loop_modified.deinit(); }
}

pub struct VariableInfo {
    declared_type: TypeId?, single_store_block: BlockId?, single_store_value: ValueId?,
    has_multiple_stores: bool, are_definitions_ordered: bool, is_narrowed: bool,
    definition_blocks: std.array_list.Managed(BlockId),
    static fn init(allocator: std.mem.Allocator, declared_type: TypeId?): VariableInfo {
        return VariableInfo{
            declared_type: declared_type, single_store_block: null, single_store_value: null,
            has_multiple_stores: false, are_definitions_ordered: false, is_narrowed: false,
            definition_blocks: std.array_list.Managed(BlockId).init(allocator),
        };
    }
    ~init() { _.definition_blocks.deinit(); }
}

pub struct SsaScratch {
    states_cap: usize, definitions_cap: usize, pending_reads_cap: usize,
    observed_values_cap: usize, variables_cap: usize,
    all_empty: bool,
}

pub struct SsaState {
    allocator: std.mem.Allocator, states: std.array_list.Managed(BlockState),
    definitions: std.AutoHashMap(DefKey, ValueId), pending_reads: std.array_list.Managed(PendingRead),
    observed_values: std.AutoHashMap(u32, void), variables: std.array_list.Managed(VariableInfo),
    steps_through_every_join: bool, end_clock: u32,
    static fn init(allocator: std.mem.Allocator): SsaState {
        return SsaState{
            allocator: allocator, states: std.array_list.Managed(BlockState).init(allocator),
            definitions: std.AutoHashMap(DefKey, ValueId).init(allocator), pending_reads: std.array_list.Managed(PendingRead).init(allocator),
            observed_values: std.AutoHashMap(u32, void).init(allocator), variables: std.array_list.Managed(VariableInfo).init(allocator),
            steps_through_every_join: false, end_clock: 0,
        };
    }

    ~init() {
        for (*st of _.states.items) st.~init();
        _.states.deinit(); _.definitions.deinit(); _.pending_reads.deinit(); _.observed_values.deinit();
        for (*v of _.variables.items) v.~init();
        _.variables.deinit();
    }

    fn addBlock(*_)! { _.states.append(BlockState.init(_.allocator))?; }
    fn variableCount(): usize { return _.variables.items.len; }
    fn createVariable(*_, declared_type: TypeId?): LocalVariable! {
        const idx = _.variables.items.len as u32;
        _.variables.append(VariableInfo.init(_.allocator, declared_type))?;
        return idx;
    }
    fn insertDef(*_, block: BlockId, variable: LocalVariable, value: ValueId)! {
        _.definitions.put(DefKey{ block: block, variable: variable }, value)?;
    }
    fn getDef(block: BlockId, variable: LocalVariable): ValueId? {
        return _.definitions.get(DefKey{ block: block, variable: variable });
    }
    fn isSealed(block: BlockId): bool { return _.states.items[block as usize].sealed; }
    fn predecessorCount(block: BlockId): usize { return _.states.items[block as usize].predecessors.items.len; }
    fn predecessorsOf(block: BlockId): []const BlockId { return _.states.items[block as usize].predecessors.items; }
    fn isNeverEntered(block: BlockId): bool {
        if (block == ENTRY_BLOCK) return false;
        const st = _.states.items[block as usize];
        return st.sealed && st.predecessors.items.len == 0;
    }

    fn uniquePredecessors(allocator: std.mem.Allocator, block: BlockId): std.array_list.Managed(BlockId)! {
        let out = std.array_list.Managed(BlockId).init(allocator);
        errdefer out.deinit();
        for (p of _.states.items[block as usize].predecessors.items) {
            if (_.isNeverEntered(p)) continue;
            if (std.mem.indexOfScalar(BlockId, out.items, p) == null) out.append(p)?;
        }
        return out;
    }

    fn ancestorAt(block: BlockId, target_depth: u32): BlockId? {
        let cur = block;
        let link = _.states.items[cur as usize].dominator ?? return null;
        if (target_depth >= link.depth) return cur;
        while (link.depth > target_depth) {
            const jl = _.states.items[link.jump as usize].dominator ?? break;
            if (jl.depth >= target_depth && link.jump != cur) {
                cur = link.jump;
                link = jl;
            } else {
                cur = link.parent;
                link = _.states.items[cur as usize].dominator ?? break;
            }
        }
        return cur;
    }

    fn lowestCommonAncestor(a_in: BlockId, b_in: BlockId): BlockId? {
        const al = _.states.items[a_in as usize].dominator ?? return null;
        const bl = _.states.items[b_in as usize].dominator ?? return null;
        if (al.root != bl.root) return null;
        let a = a_in;
        let b = b_in;
        if (al.depth > bl.depth) a = _.ancestorAt(a, bl.depth) ?? return null;
        if (bl.depth > al.depth) b = _.ancestorAt(b, al.depth) ?? return null;
        while (a != b) {
            a = (_.states.items[a as usize].dominator ?? return null).parent;
            b = (_.states.items[b as usize].dominator ?? return null).parent;
        }
        return a;
    }

    fn dominates(dom: BlockId, target: BlockId): bool {
        return (_.lowestCommonAncestor(dom, target) ?? return false) == dom;
    }

    fn findDominatingStore(variable: LocalVariable, block: BlockId): ValueId? {
        const info = _.variables.items[variable as usize];
        if (info.has_multiple_stores) return null;
        const sb = info.single_store_block ?? return null;
        const sv = info.single_store_value ?? return null;
        return if (_.dominates(sb, block)) sv else null;
    }

    fn findShortcut(variable: LocalVariable, block: BlockId): Shortcut {
        if (_.steps_through_every_join) return .no;
        let best: BlockId? = null;
        let best_depth: u32 = 0;
        for (db of _.variables.items[variable as usize].definition_blocks.items) {
            if (_.dominates(db, block)) {
                const link = _.states.items[db as usize].dominator ?? continue;
                if (best == null || link.depth >= best_depth) { best = db; best_depth = link.depth; }
            }
        }
        if (found := best) return Shortcut{ to: found };
        return .no;
    }

    fn recycle(*_): SsaScratch {
        const s_cap = if (_.states.capacity > MAX_SPARE_BLOCK_STATES) 0 else _.states.capacity;
        const d_cap = if (_.definitions.capacity() > MAX_SPARE_DEFINITIONS) 0 else _.definitions.capacity();
        const p_cap = if (_.pending_reads.capacity > MAX_SPARE_PENDING_READS) 0 else _.pending_reads.capacity;
        const o_cap = if (_.observed_values.capacity() > MAX_SPARE_OBSERVED_VALUES) 0 else _.observed_values.capacity();
        const v_cap = if (_.variables.capacity > MAX_SPARE_VARIABLES) 0 else _.variables.capacity;
        for (*st of _.states.items) st.~init();
        _.states.clearRetainingCapacity(); _.definitions.clearRetainingCapacity();
        _.pending_reads.clearRetainingCapacity(); _.observed_values.clearRetainingCapacity();
        for (*v of _.variables.items) v.~init();
        _.variables.clearRetainingCapacity();
        return SsaScratch{
            states_cap: s_cap, definitions_cap: d_cap, pending_reads_cap: p_cap,
            observed_values_cap: o_cap, variables_cap: v_cap,
            all_empty: _.states.items.len == 0 && _.definitions.count() == 0 &&
                _.pending_reads.items.len == 0 && _.observed_values.count() == 0 && _.variables.items.len == 0,
        };
    }
}

pub struct Generator {
    state: u64,
    static fn new(seed: u64): Generator { return Generator{ state: seed *% 0x9E37_79B9_7F4A_7C15 +% 1 }; }
    fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13; x ^= x >> 7; x ^= x << 17;
        _.state = x;
        return x;
    }
    fn below(*_, limit: usize): usize { return if (limit <= 1) 0 else (_.nextU64() as usize) % limit; }
    fn oneIn(*_, denom: usize): bool { return _.below(denom) == 0; }
}

pub struct FunctionBuilder {
    allocator: std.mem.Allocator, blocks: std.array_list.Managed(PendingBlock),
    values: std.array_list.Managed(PendingValue), targets: std.array_list.Managed(TargetEdge),
    entry_params: std.array_list.Managed(ValueId), ssa: SsaState, current: BlockId,
    static fn init(allocator: std.mem.Allocator, param_types: []const TypeId): FunctionBuilder! {
        let b = FunctionBuilder{
            allocator: allocator, blocks: std.array_list.Managed(PendingBlock).init(allocator),
            values: std.array_list.Managed(PendingValue).init(allocator), targets: std.array_list.Managed(TargetEdge).init(allocator),
            entry_params: std.array_list.Managed(ValueId).init(allocator), ssa: SsaState.init(allocator), current: ENTRY_BLOCK,
        };
        errdefer b.~init();
        b.blocks.append(PendingBlock.init(allocator, null))?;
        b.ssa.addBlock()?;
        b.ssa.states.items[0].sealed = true;
        b.ssa.states.items[0].dominator = DominatorLink{ parent: ENTRY_BLOCK, jump: ENTRY_BLOCK, root: ENTRY_BLOCK, depth: 0 };
        for (ty of param_types) {
            const vid = b.values.items.len as u32;
            b.values.append(PendingValue{ opcode: .parameter, next: IS_PARAMETER, at: @intFromEnum(ty), int_val: 0, declared_type: ty })?;
            b.entry_params.append(vid)?;
        }
        return b;
    }

    ~init() {
        for (*blk of _.blocks.items) blk.~init();
        _.blocks.deinit(); _.values.deinit();
        for (*t of _.targets.items) t.~init();
        _.targets.deinit(); _.entry_params.deinit(); _.ssa.~init();
    }

    fn currentBlock(): BlockId { return _.current; }
    fn parameter(idx: usize): ValueId { return _.entry_params.items[idx]; }
    fn place(): Place { return Place{ block: _.current }; }
    fn opcodeOf(val: ValueId): Opcode? { return if ((val as usize) < _.values.items.len) _.values.items[val as usize].opcode else null; }
    fn isOpen(): bool { return _.blocks.items[_.current as usize].terminator == null; }
    fn handlerOf(block: BlockId): HandlerId? { return _.blocks.items[block as usize].handler; }
    fn createVariable(*_, declared_type: TypeId?): LocalVariable! { return _.ssa.createVariable(declared_type); }
    fn switchTo(*_, block: BlockId) { _.current = block; }
    fn valueBehindTests(val: ValueId): ValueId { return val; }

    fn createBlock(*_, handler: HandlerId?): BlockId! {
        const id = _.blocks.items.len as u32;
        _.blocks.append(PendingBlock.init(_.allocator, handler))?;
        _.ssa.addBlock()?;
        if (h := handler) _.ssa.states.items[h.target_block as usize].predecessors.append(id)?;
        return id;
    }
    fn createHandler(*_, role: HandlerRole, covering: HandlerId?): HandlerId! {
        return HandlerId{ target_block: _.createBlock(covering)?, role: role };
    }

    fn appendVal(*_, block: BlockId, opcode: Opcode, int_val: i64): ValueId! {
        const vid = _.values.items.len as u32;
        _.values.append(PendingValue{ opcode: opcode, next: NO_VALUE, at: block, int_val: int_val, declared_type: null })?;
        let blk = &_.blocks.items[block as usize];
        if (blk.first_value == NO_VALUE) { blk.first_value = vid; blk.last_value = vid; }
        else { _.values.items[blk.last_value as usize].next = vid; blk.last_value = vid; }
        blk.value_count += 1;
        return vid;
    }

    fn prependVal(*_, block: BlockId, opcode: Opcode): ValueId! {
        const vid = _.values.items.len as u32;
        let blk = &_.blocks.items[block as usize];
        _.values.append(PendingValue{ opcode: opcode, next: blk.first_value, at: block, int_val: 0, declared_type: null })?;
        blk.first_value = vid;
        if (blk.last_value == NO_VALUE) blk.last_value = vid;
        blk.value_count += 1;
        return vid;
    }

    fn buildIntegerAt(*_, target_place: Place, n: i64): ValueId! {
        const vid = _.values.items.len as u32;
        let blk = &_.blocks.items[target_place.block as usize];
        let prev: u32 = NO_VALUE;
        let cur = blk.first_value;
        while (cur != NO_VALUE && _.values.items[cur as usize].opcode == .undefined_val) {
            prev = cur; cur = _.values.items[cur as usize].next;
        }
        _.values.append(PendingValue{ opcode: .integer, next: cur, at: target_place.block, int_val: n, declared_type: null })?;
        if (prev == NO_VALUE) blk.first_value = vid else _.values.items[prev as usize].next = vid;
        if (cur == NO_VALUE) blk.last_value = vid;
        blk.value_count += 1;
        return vid;
    }

    fn integer(*_, n: i64): ValueId! { return _.appendVal(_.current, .integer, n); }
    fn undefinedVal(*_): ValueId! { return _.appendVal(_.current, .undefined_val, 0); }
    fn typeOf(*_, val: ValueId): ValueId! { return _.appendVal(_.current, .type_of, val as i64); }
    fn catchValue(*_): ValueId! { return _.appendVal(_.current, .catch_val, 0); }

    fn declareLoopHeader(*_, header: BlockId, modified: []const LocalVariable)! {
        let st = &_.ssa.states.items[header as usize];
        st.is_loop_header = true;
        for (v of modified) {
            if (std.mem.indexOfScalar(LocalVariable, st.loop_modified.items, v) == null) st.loop_modified.append(v)?;
        }
    }

    fn closeWith(*_, kind: TerminatorKind, dests: []const BlockId)! {
        if (!_.isOpen()) return;
        const start = _.targets.items.len as u32;
        for (d of dests) {
            _.targets.append(TargetEdge.init(_.allocator, d))?;
            _.ssa.states.items[d as usize].predecessors.append(_.current)?;
        }
        _.blocks.items[_.current as usize].terminator = Terminator{ kind: kind, targets_start: start, targets_end: _.targets.items.len as u32 };
        if (_.ssa.states.items[_.current as usize].ended_at == 0) {
            _.ssa.end_clock += 1;
            _.ssa.states.items[_.current as usize].ended_at = _.ssa.end_clock;
        }
    }

    fn jump(*_, target: BlockId)! { const d: [1]BlockId = [target]; _.closeWith(.jump, &d)?; }
    fn branch(*_, cond: ValueId, t: BlockId, f: BlockId)! { * = cond; const d: [2]BlockId = [t, f]; _.closeWith(.branch, &d)?; }
    fn returnValue(*_, val: ValueId?)! { * = val; _.closeWith(.ret, &[])?; }
    fn unreachableTerm(*_)! { _.closeWith(.unreachable_term, &[])?; }

    fn mustSplitBeforeStore(variable: LocalVariable): bool {
        if (!_.isOpen()) return false;
        const blk = _.blocks.items[_.current as usize];
        if (blk.handler == null || blk.value_count == 0) return false;
        const info = _.ssa.variables.items[variable as usize];
        return if (info.definition_blocks.items.len == 0 && info.single_store_block == null) variable == 0 else true;
    }

    fn splitCurrentBlock(*_)! {
        const next = _.createBlock(_.blocks.items[_.current as usize].handler)?;
        _.jump(next)?; _.seal(next)?; _.switchTo(next);
    }

    fn writeVariable(*_, variable: LocalVariable, value: ValueId)! {
        if (_.mustSplitBeforeStore(variable)) _.splitCurrentBlock()?;
        const blk = _.current;
        _.ssa.insertDef(blk, variable, value)?;
        let info = &_.ssa.variables.items[variable as usize];
        if (info.single_store_block == null && !info.has_multiple_stores) {
            info.single_store_block = blk; info.single_store_value = value;
        } else if (sb := info.single_store_block) {
            if (sb == blk) info.single_store_value = value
            else { info.has_multiple_stores = true; info.single_store_block = null; info.single_store_value = null; }
        }
        if (std.mem.indexOfScalar(BlockId, info.definition_blocks.items, blk) == null) {
            info.definition_blocks.append(blk)?;
            if (info.definition_blocks.items.len > MAX_SHORTCUT_DEFINITION_BLOCKS) info.are_definitions_ordered = true;
        }
    }

    fn writeNarrowedVariable(*_, variable: LocalVariable, narrowed_type: ValueId, value: ValueId)! {
        * = narrowed_type;
        _.ssa.variables.items[variable as usize].is_narrowed = true;
        _.writeVariable(variable, value)?;
    }

    fn computeDominator(*_, block: BlockId) {
        let st = &_.ssa.states.items[block as usize];
        if (st.dominator != null) return;
        let parent_opt: BlockId? = null;
        for (p of st.predecessors.items) {
            if (_.ssa.states.items[p as usize].dominator == null) continue;
            if (cur := parent_opt) { if (lca := _.ssa.lowestCommonAncestor(cur, p)) parent_opt = lca; }
            else parent_opt = p;
        }
        if (parent := parent_opt) {
            const pl = _.ssa.states.items[parent as usize].dominator.?;
            const pjl = _.ssa.states.items[pl.jump as usize].dominator.?;
            const pjjl = _.ssa.states.items[pjl.jump as usize].dominator.?;
            const jump_target = if (pl.depth - pjl.depth == pjl.depth - pjjl.depth) pjl.jump else parent;
            st.dominator = DominatorLink{ parent: parent, jump: jump_target, root: pl.root, depth: pl.depth + 1 };
        } else {
            st.dominator = DominatorLink{ parent: block, jump: block, root: block, depth: 0 };
        }
    }

    fn createVarParameter(*_, block: BlockId, variable: LocalVariable): ValueId! {
        const declared = _.ssa.variables.items[variable as usize].declared_type;
        const vid = _.values.items.len as u32;
        _.values.append(PendingValue{ opcode: .parameter, next: IS_PARAMETER, at: if (ty := declared) @intFromEnum(ty) else NO_VALUE, int_val: 0, declared_type: declared })?;
        _.blocks.items[block as usize].variable_parameters.append(vid)?;
        _.blocks.items[block as usize].variable_parameter_vars.append(variable)?;
        _.ssa.insertDef(block, variable, vid)?;
        return vid;
    }

    fn addArgOnEdges(*_, pred: BlockId, target: BlockId, arg: ValueId)! {
        const blk = _.blocks.items[pred as usize];
        if (h := blk.handler) { if (h.target_block == target) _.blocks.items[pred as usize].handler_arguments.append(arg)?; }
        if (term := blk.terminator) {
            let idx = term.targets_start as usize;
            while (idx < term.targets_end as usize) : (idx += 1) {
                if (_.targets.items[idx].block == target) _.targets.items[idx].variable_arguments.append(arg)?;
            }
        }
    }

    fn tryRemoveParameter(*_, block: BlockId, param: ValueId, preds: []const BlockId): bool {
        let params = &_.blocks.items[block as usize].variable_parameters;
        if (params.items.len == 0 || params.items[params.items.len - 1] != param) return false;
        * = params.pop();
        * = _.blocks.items[block as usize].variable_parameter_vars.pop();
        for (p of preds) {
            const blk = _.blocks.items[p as usize];
            if (h := blk.handler) {
                if (h.target_block == block && _.blocks.items[p as usize].handler_arguments.items.len > 0) * = _.blocks.items[p as usize].handler_arguments.pop();
            }
            if (term := blk.terminator) {
                let idx = term.targets_start as usize;
                while (idx < term.targets_end as usize) : (idx += 1) {
                    if (_.targets.items[idx].block == block && _.targets.items[idx].variable_arguments.items.len > 0) * = _.targets.items[idx].variable_arguments.pop();
                }
            }
        }
        return true;
    }

    fn seal(*_, block: BlockId)! {
        if (_.ssa.states.items[block as usize].sealed) return;
        _.ssa.states.items[block as usize].sealed = true;
        _.computeDominator(block);
        const pc = _.blocks.items[block as usize].variable_parameters.items.len;
        if (pc == 0) return;
        let preds = _.ssa.uniquePredecessors(_.allocator, block)?;
        defer preds.deinit();
        let i: usize = 0;
        while (i < pc) : (i += 1) {
            const v = _.blocks.items[block as usize].variable_parameter_vars.items[i];
            for (p of preds.items) _.addArgOnEdges(p, block, _.readVariableInBlock(v, p, 0)?)?;
        }
        _.orderLateParametersForBlock(block)?;
    }

    fn orderLateParametersForBlock(*_, block: BlockId)! {
        const st = _.ssa.states.items[block as usize];
        let params = &_.blocks.items[block as usize].variable_parameters;
        let vars = &_.blocks.items[block as usize].variable_parameter_vars;
        if (!st.is_loop_header || st.loop_modified.items.len <= 1 || params.items.len <= 1) return;
        let preds = _.ssa.uniquePredecessors(_.allocator, block)?;
        defer preds.deinit();
        let i: usize = 0;
        while (i < params.items.len) : (i += 1) {
            let j = i + 1;
            while (j < params.items.len) : (j += 1) {
                const pi = std.mem.indexOfScalar(LocalVariable, st.loop_modified.items, vars.items[i]) ?? st.loop_modified.items.len;
                const pj = std.mem.indexOfScalar(LocalVariable, st.loop_modified.items, vars.items[j]) ?? st.loop_modified.items.len;
                if (pj < pi) {
                    const tp = params.items[i]; params.items[i] = params.items[j]; params.items[j] = tp;
                    const tv = vars.items[i]; vars.items[i] = vars.items[j]; vars.items[j] = tv;
                    for (p of preds.items) {
                        if (term := _.blocks.items[p as usize].terminator) {
                            let idx = term.targets_start as usize;
                            while (idx < term.targets_end as usize) : (idx += 1) {
                                if (_.targets.items[idx].block == block) {
                                    let args = &_.targets.items[idx].variable_arguments;
                                    if (i < args.items.len && j < args.items.len) {
                                        const ta = args.items[i]; args.items[i] = args.items[j]; args.items[j] = ta;
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }

    fn orderLateParametersAsDeclared(*_)! {
        let b: u32 = 0;
        while (b < _.blocks.items.len as u32) : (b += 1) _.orderLateParametersForBlock(b)?;
    }

    fn readVariable(*_, variable: LocalVariable): ValueId! { return _.readVariableInBlock(variable, _.current, 0); }

    fn readVariableInBlock(*_, variable: LocalVariable, block: BlockId, depth: u32): ValueId! {
        if (found := _.ssa.getDef(block, variable)) return found;
        if (depth > 256) {
            const undef = _.prependVal(block, .undefined_val)?;
            _.ssa.insertDef(block, variable, undef)?;
            return undef;
        }
        const st = _.ssa.states.items[block as usize];
        if (!st.sealed) {
            if (st.is_loop_header && std.mem.indexOfScalar(LocalVariable, st.loop_modified.items, variable) == null && st.predecessors.items.len > 0) {
                const val = _.readVariableInBlock(variable, st.predecessors.items[0], depth + 1)?;
                _.ssa.insertDef(block, variable, val)?;
                return val;
            }
            return _.createVarParameter(block, variable);
        }
        if (!_.ssa.steps_through_every_join) {
            if (dom_val := _.ssa.findDominatingStore(variable, block)) return dom_val;
            switch (_.ssa.findShortcut(variable, block)) {
                .to => |t| { if (t != block) { if (f := _.ssa.getDef(t, variable)) return f; } },
                .no => {},
            }
        }
        let preds = _.ssa.uniquePredecessors(_.allocator, block)?;
        defer preds.deinit();
        if (preds.items.len == 0) {
            const undef = _.prependVal(block, .undefined_val)?;
            _.ssa.insertDef(block, variable, undef)?;
            return undef;
        }
        if (preds.items.len == 1) {
            const val = _.readVariableInBlock(variable, preds.items[0], depth + 1)?;
            if (_.ssa.steps_through_every_join) _.ssa.insertDef(block, variable, val)?;
            return val;
        }
        const param = _.createVarParameter(block, variable)?;
        let unique_val: ValueId? = null;
        let same = true;
        let pred_vals = std.array_list.Managed(ValueId).init(_.allocator);
        defer pred_vals.deinit();
        for (p of preds.items) {
            const v = _.readVariableInBlock(variable, p, depth + 1)?;
            pred_vals.append(v)?;
            if (v != param) {
                if (u := unique_val) { if (u != v) same = false; } else unique_val = v;
            }
        }
        if (same) {
            if (u := unique_val) {
                * = _.blocks.items[block as usize].variable_parameters.pop();
                * = _.blocks.items[block as usize].variable_parameter_vars.pop();
                _.ssa.insertDef(block, variable, u)?;
                return u;
            }
        }
        let pi: usize = 0;
        while (pi < preds.items.len) : (pi += 1) _.addArgOnEdges(preds.items[pi], block, pred_vals.items[pi])?;
        return param;
    }

    fn finishBody(): BuiltBody {
        let h: u64 = 0xCBF2_9CE4_8422_2325;
        for (v of _.values.items) {
            h ^= (@intFromEnum(v.opcode) as u64);
            h *%= 0x0000_0100_0000_01B3;
            h ^= @as(u64, @bitCast(v.int_val));
            h *%= 0x0000_0100_0000_01B3;
        }
        return BuiltBody{ code_hash: h, block_count: _.blocks.items.len as u32, value_count: _.values.items.len as u32 };
    }
}

fn createCatchHandler(builder: *FunctionBuilder): HandlerId! {
    return builder.createHandler(.catch_role, builder.handlerOf(builder.currentBlock()));
}

fn enterBlock(builder: *FunctionBuilder, handler: HandlerId?): BlockId! {
    const next = builder.createBlock(handler)?;
    builder.jump(next)?; builder.seal(next)?; builder.switchTo(next);
    return next;
}

fn enterBlocks(builder: *FunctionBuilder, count: usize): BlockId! {
    let i: usize = 0;
    while (i < count) : (i += 1) * = enterBlock(builder, null)?;
    return builder.currentBlock();
}

fn writeDiamond(builder: *FunctionBuilder, cond: ValueId, variable: LocalVariable, vals: [2](ValueId?)): Diamond! {
    const arms: [2]BlockId = [builder.createBlock(null)?, builder.createBlock(null)?];
    const join = builder.createBlock(null)?;
    builder.branch(cond, arms[0], arms[1])?;
    let i: usize = 0;
    while (i < 2) : (i += 1) {
        builder.seal(arms[i])?; builder.switchTo(arms[i]);
        if (val := vals[i]) builder.writeVariable(variable, val)?;
        builder.jump(join)?;
    }
    builder.seal(join)?; builder.switchTo(join);
    return Diamond{ arms: arms, join: join };
}

fn writeInSuccessiveBlocks(builder: *FunctionBuilder, variable: LocalVariable, block_count: usize): ValueId! {
    let stored = builder.integer(0)?;
    builder.writeVariable(variable, stored)?;
    let c: usize = 1;
    while (c < block_count) : (c += 1) {
        * = enterBlock(builder, null)?;
        stored = builder.integer(c as i64)?;
        builder.writeVariable(variable, stored)?;
    }
    return stored;
}

fn varParams(builder: FunctionBuilder, block: BlockId): []const ValueId { return builder.blocks.items[block as usize].variable_parameters.items; }
fn varArgs(builder: FunctionBuilder, block: BlockId, target: usize): []const ValueId {
    const term = builder.blocks.items[block as usize].terminator.?;
    return builder.targets.items[(term.targets_start as usize) + target].variable_arguments.items;
}
fn handlerArgs(builder: FunctionBuilder, block: BlockId): []const ValueId { return builder.blocks.items[block as usize].handler_arguments.items; }
fn dominatorOf(builder: FunctionBuilder, block: BlockId): DominatorLink { return builder.ssa.states.items[block as usize].dominator.?; }

fn valuesOf(allocator: std.mem.Allocator, builder: FunctionBuilder, block: BlockId): std.array_list.Managed(ValueId)! {
    const pending = builder.blocks.items[block as usize];
    let out = std.array_list.Managed(ValueId).init(allocator);
    errdefer out.deinit();
    let cur = pending.first_value;
    while (cur != NO_VALUE && out.items.len <= pending.value_count as usize) {
        out.append(cur)?;
        cur = builder.values.items[cur as usize].next;
    }
    std.testing.expectEqual(pending.value_count as usize, out.items.len)?;
    return out;
}

fn declaredParamType(builder: FunctionBuilder, value: ValueId): TypeId?! {
    const pending = builder.values.items[value as usize];
    std.testing.expectEqual(IS_PARAMETER, pending.next)?;
    return pending.declared_type;
}

fn expectOne(actual: []const ValueId, expected: ValueId)! {
    const e: [1]ValueId = [expected];
    std.testing.expectEqualSlices(ValueId, &e, actual)?;
}

fn expectTwo(actual: []const ValueId, a: ValueId, b: ValueId)! {
    const e: [2]ValueId = [a, b];
    std.testing.expectEqualSlices(ValueId, &e, actual)?;
}

pub fn testWhatIsBuiltAtTheEmptyEntryStandsBehindTheUndefinedValuesInFrontOfIt()! {
    const alloc = std.testing.allocator;
    let b = FunctionBuilder.init(alloc, &[])?;
    defer b.~init();
    const pl = b.place();
    const first = b.createVariable(null)?;
    const second = b.createVariable(null)?;
    const u1 = b.readVariable(first)?;
    const own = b.integer(1)?;
    const u2 = b.readVariable(second)?;
    const placed = b.buildIntegerAt(pl, 2)?;
    let order = std.array_list.Managed(u32).init(alloc);
    defer order.deinit();
    let next = b.blocks.items[ENTRY_BLOCK as usize].first_value;
    while (next != NO_VALUE) { order.append(next)?; next = b.values.items[next as usize].next; }
    const expected: [4]u32 = [u2, u1, placed, own];
    std.testing.expectEqualSlices(u32, &expected, order.items)?;
}

pub fn testScratchKeepsClearedLists()! {
    let st = SsaState.init(std.testing.allocator);
    defer st.~init();
    st.addBlock()?; * = st.createVariable(null)?;
    st.insertDef(0, 0, 0)?;
    st.observed_values.put(0, undefined)?;
    st.pending_reads.append(PendingRead{ is_join: false, block: 0 })?;
    const s_cap = st.states.capacity; const p_cap = st.pending_reads.capacity; const v_cap = st.variables.capacity;
    const d_cap = st.definitions.capacity(); const o_cap = st.observed_values.capacity();
    const sc = st.recycle();
    std.testing.expect(sc.all_empty)?;
    std.testing.expectEqual(s_cap, sc.states_cap)?;
    std.testing.expectEqual(p_cap, sc.pending_reads_cap)?;
    std.testing.expectEqual(v_cap, sc.variables_cap)?;
    std.testing.expectEqual(d_cap, sc.definitions_cap)?;
    std.testing.expectEqual(o_cap, sc.observed_values_cap)?;
}

pub fn testScratchDropsOversizedLists()! {
    let st = SsaState.init(std.testing.allocator);
    defer st.~init();
    st.states.ensureTotalCapacity(MAX_SPARE_BLOCK_STATES + 1)?;
    st.definitions.ensureTotalCapacity((MAX_SPARE_DEFINITIONS + 1) as u32)?;
    st.pending_reads.ensureTotalCapacity(MAX_SPARE_PENDING_READS + 1)?;
    st.observed_values.ensureTotalCapacity((MAX_SPARE_OBSERVED_VALUES + 1) as u32)?;
    st.variables.ensureTotalCapacity(MAX_SPARE_VARIABLES + 1)?;
    const sc = st.recycle();
    std.testing.expectEqual(@as(usize, 0), sc.states_cap + sc.definitions_cap + sc.pending_reads_cap + sc.observed_values_cap + sc.variables_cap)?;
}

pub fn testVariablesAreNumberedInCreationOrder()! {
    let st = SsaState.init(std.testing.allocator);
    defer st.~init();
    std.testing.expectEqual(@as(usize, 0), st.variableCount())?;
    std.testing.expectEqual(@as(u32, 0), st.createVariable(null)?)?;
    std.testing.expectEqual(@as(u32, 1), st.createVariable(.number)?)?;
    std.testing.expectEqual(@as(usize, 2), st.variableCount())?;
}

pub fn testStraightLineReadReturnsWrittenValue()! {
    const params: [1]TypeId = [.number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const value = b.parameter(0);
    const v = b.createVariable(null)?;
    b.writeVariable(v, value)?;
    std.testing.expectEqual(value, b.readVariable(v)?)?;
    const next = enterBlock(&b, null)?;
    std.testing.expectEqual(value, b.readVariable(v)?)?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, next).len)?;
}

pub fn testSingleStoreIsReadInDominatedBlocks()! {
    const params: [2]TypeId = [.boolean, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(1))?;
    const d = writeDiamond(&b, b.parameter(0), v, [null, null])?;
    const vc = b.values.items.len;
    std.testing.expectEqual(b.parameter(1), b.ssa.findDominatingStore(v, d.join).?)?;
    std.testing.expectEqual(b.parameter(1), b.readVariable(v)?)?;
    std.testing.expectEqual(vc, b.values.items.len)?;
    std.testing.expect(b.ssa.getDef(d.join, v) == null)?;
}

pub fn testLaterStoreInOpenBlockReplacesSingleStore()! {
    const params: [2]TypeId = [.number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(0))?;
    b.writeVariable(v, b.parameter(1))?;
    const next = enterBlock(&b, null)?;
    std.testing.expectEqual(b.parameter(1), b.ssa.findDominatingStore(v, next).?)?;
    std.testing.expectEqual(b.parameter(1), b.readVariable(v)?)?;
}

pub fn testStoreInAnotherBlockEndsSingleStore()! {
    const params: [2]TypeId = [.number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(0))?;
    * = enterBlock(&b, null)?;
    b.writeVariable(v, b.parameter(1))?;
    const next = enterBlock(&b, null)?;
    std.testing.expect(b.ssa.findDominatingStore(v, next) == null)?;
    std.testing.expectEqual(b.parameter(1), b.readVariable(v)?)?;
}

pub fn testStoreInOneArmDoesNotDominateJoin()! {
    const alloc = std.testing.allocator;
    const params: [2]TypeId = [.boolean, .number];
    let b = FunctionBuilder.init(alloc, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const entry = b.currentBlock();
    const d = writeDiamond(&b, b.parameter(0), v, [b.parameter(1), null])?;
    std.testing.expect(b.ssa.findDominatingStore(v, d.join) == null)?;
    const joined = b.readVariable(v)?;
    expectOne(varParams(b, d.join), joined)?;
    expectOne(varArgs(b, d.arms[0], 0), b.parameter(1))?;
    const arm1_args = varArgs(b, d.arms[1], 0);
    std.testing.expectEqual(@as(usize, 1), arm1_args.len)?;
    std.testing.expectEqual(Opcode.undefined_val, b.opcodeOf(arm1_args[0]).?)?;
    let ev = valuesOf(alloc, b, entry)?;
    defer ev.deinit();
    std.testing.expectEqual(@as(usize, 1), ev.items.len)?;
}

pub fn testDiamondWithDifferentValuesHasOneParameter()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const d = writeDiamond(&b, b.parameter(0), v, [b.parameter(1), b.parameter(2)])?;
    const joined = b.readVariable(v)?;
    expectOne(varParams(b, d.join), joined)?;
    const jblk = b.blocks.items[d.join as usize];
    std.testing.expect(jblk.parameters.items.len == 0 && jblk.edge_results.items.len == 0)?;
    expectOne(varArgs(b, d.arms[0], 0), b.parameter(1))?;
    expectOne(varArgs(b, d.arms[1], 0), b.parameter(2))?;
    std.testing.expectEqual(joined, b.readVariable(v)?)?;
    expectOne(varParams(b, d.join), joined)?;
}

pub fn testDiamondWithSameValueHasNoParameter()! {
    const params: [2]TypeId = [.boolean, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const same = b.parameter(1);
    const v = b.createVariable(null)?;
    const d = writeDiamond(&b, b.parameter(0), v, [same, same])?;
    std.testing.expectEqual(same, b.readVariable(v)?)?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, d.join).len)?;
    for (arm of d.arms) std.testing.expectEqual(@as(usize, 0), varArgs(b, arm, 0).len)?;
    std.testing.expectEqual(same, b.ssa.getDef(d.join, v).?)?;
}

pub fn testParameterBeforeLastIsNotRemoved()! {
    const params: [1]TypeId = [.number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const val = b.parameter(0);
    const f = b.createVariable(null)?;
    const s = b.createVariable(null)?;
    b.writeVariable(f, val)?; b.writeVariable(s, val)?;
    const entry = b.currentBlock();
    const next = b.createBlock(null)?;
    b.jump(next)?; b.switchTo(next);
    const p0 = b.readVariable(f)?;
    const p1 = b.readVariable(s)?;
    b.seal(next)?;
    const preds: [1]BlockId = [entry];
    std.testing.expect(!b.tryRemoveParameter(next, p0, &preds))?;
    expectTwo(varParams(b, next), p0, p1)?;
    expectTwo(varArgs(b, entry, 0), val, val)?;
    std.testing.expect(b.tryRemoveParameter(next, p1, &preds))?;
    expectOne(varParams(b, next), p0)?;
    expectOne(varArgs(b, entry, 0), val)?;
}

pub fn testObservedJoinParameterIsNotRemoved()! {
    const params: [2]TypeId = [.boolean, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const cond = b.parameter(0);
    const val = b.parameter(1);
    const v = b.createVariable(null)?;
    b.writeVariable(v, val)?;
    const header = b.createBlock(null)?;
    const left = b.createBlock(null)?;
    const right = b.createBlock(null)?;
    const latch = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    b.jump(header)?; b.switchTo(header);
    b.branch(cond, left, right)?;
    const lr: [2]BlockId = [left, right];
    for (blk of lr) { b.seal(blk)?; b.switchTo(blk); b.jump(latch)?; }
    b.seal(latch)?; b.switchTo(latch);
    b.branch(cond, header, exit)?;
    b.seal(header)?; b.seal(exit)?;
    std.testing.expectEqual(val, b.readVariable(v)?)?;
    std.testing.expectEqual(@as(usize, 0), b.ssa.observed_values.count())?;
    std.testing.expectEqual(@as(usize, 0), b.ssa.pending_reads.items.len)?;
}

pub fn testLoopParameterOnlyForModifiedVariable()! {
    const params: [4]TypeId = [.boolean, .string_ty, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const modified = b.createVariable(null)?;
    const ro = b.createVariable(null)?;
    b.writeVariable(ro, b.parameter(1))?;
    b.writeVariable(modified, b.parameter(2))?;
    const entry = b.currentBlock();
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    const mods: [1]LocalVariable = [modified];
    b.declareLoopHeader(header, &mods)?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, header).len)?;
    b.jump(header)?; b.switchTo(header);
    const counter = b.readVariable(modified)?;
    b.branch(b.parameter(0), body, exit)?;
    b.seal(body)?; b.switchTo(body);
    std.testing.expectEqual(b.parameter(1), b.readVariable(ro)?)?;
    b.writeVariable(modified, b.parameter(3))?;
    b.jump(header)?; b.seal(header)?; b.seal(exit)?;
    b.switchTo(exit);
    std.testing.expectEqual(b.parameter(1), b.readVariable(ro)?)?;
    std.testing.expectEqual(counter, b.readVariable(modified)?)?;
    expectOne(varParams(b, header), counter)?;
    expectOne(varArgs(b, entry, 0), b.parameter(2))?;
    expectOne(varArgs(b, body, 0), b.parameter(3))?;
}

fn writeLoopThatStores(b: *FunctionBuilder, v: LocalVariable, cond: ValueId, init_v: ValueId, upd: ValueId): [4]BlockId! {
    b.writeVariable(v, init_v)?;
    const entry = b.currentBlock();
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    const mods: [1]LocalVariable = [v];
    b.declareLoopHeader(header, &mods)?;
    b.jump(header)?; b.switchTo(header);
    b.branch(cond, body, exit)?;
    b.seal(body)?; b.switchTo(body);
    b.writeVariable(v, upd)?;
    b.jump(header)?; b.seal(header)?; b.seal(exit)?;
    b.switchTo(exit);
    const out: [4]BlockId = [entry, header, body, exit];
    return out;
}

pub fn testModifiedVariableThatNothingReadsHasNoLoopParameter()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const blks = writeLoopThatStores(&b, v, b.parameter(0), b.parameter(1), b.parameter(2))?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, blks[1]).len)?;
    std.testing.expectEqual(@as(usize, 0), varArgs(b, blks[0], 0).len)?;
    std.testing.expectEqual(@as(usize, 0), varArgs(b, blks[2], 0).len)?;
}

pub fn testLoopParametersStandInTheOrderOfTheDeclarationWhicheverIsReadFirst()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const first = b.createVariable(null)?;
    const unread = b.createVariable(null)?;
    const second = b.createVariable(null)?;
    b.writeVariable(first, b.parameter(1))?;
    b.writeVariable(unread, b.parameter(1))?;
    b.writeVariable(second, b.parameter(1))?;
    const entry = b.currentBlock();
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    const mods: [3]LocalVariable = [first, unread, second];
    b.declareLoopHeader(header, &mods)?;
    b.jump(header)?; b.switchTo(header);
    const r1 = b.readVariable(second)?;
    const r2 = b.readVariable(first)?;
    b.branch(b.parameter(0), body, exit)?;
    b.seal(body)?; b.switchTo(body);
    b.writeVariable(second, b.parameter(2))?;
    b.writeVariable(unread, b.parameter(2))?;
    b.jump(header)?; b.seal(header)?; b.seal(exit)?;
    expectTwo(varParams(b, header), r2, r1)?;
    expectTwo(varArgs(b, entry, 0), b.parameter(1), b.parameter(1))?;
    expectTwo(varArgs(b, body, 0), r2, b.parameter(2))?;
}

pub fn testModifiedVariableReadOnlyBehindTheLoopGetsItsParameterThere()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const blks = writeLoopThatStores(&b, v, b.parameter(0), b.parameter(1), b.parameter(2))?;
    * = enterBlocks(&b, 5)?;
    const counter = b.readVariable(v)?;
    expectOne(varParams(b, blks[1]), counter)?;
    std.testing.expectEqual(counter, b.readVariable(v)?)?;
}

pub fn testParameterMadeBehindTheSealedLoopStandsWhereItsVariableIsDeclared()! {
    const params: [5]TypeId = [.boolean, .number, .number, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const rb = b.createVariable(null)?;
    const ri = b.createVariable(null)?;
    b.writeVariable(rb, b.parameter(1))?;
    b.writeVariable(ri, b.parameter(2))?;
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    const mods: [2]LocalVariable = [rb, ri];
    b.declareLoopHeader(header, &mods)?;
    b.jump(header)?; b.switchTo(header);
    b.branch(b.parameter(0), body, exit)?;
    b.seal(body)?; b.switchTo(body);
    const inside = b.readVariable(ri)?;
    b.writeVariable(rb, b.parameter(3))?;
    b.writeVariable(ri, b.parameter(4))?;
    b.jump(header)?; b.seal(header)?; b.seal(exit)?;
    b.switchTo(exit);
    const behind = b.readVariable(rb)?;
    b.orderLateParametersAsDeclared()?;
    std.testing.expect(inside != behind)?;
}

fn writeEmptyLoop(b: *FunctionBuilder, cond: ValueId): BlockId! {
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    b.declareLoopHeader(header, &[])?;
    b.jump(header)?; b.switchTo(header);
    b.branch(cond, body, exit)?;
    b.seal(body)?; b.switchTo(body);
    b.jump(header)?; b.seal(header)?; b.seal(exit)?;
    b.switchTo(exit);
    return body;
}

pub fn testStoreAboveSuccessiveLoopsIsReadBelowThemWithoutADefinitionForEach()! {
    const params: [2]TypeId = [.boolean, .string_ty];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(1))?;
    let i: usize = 0;
    while (i < 64) : (i += 1) * = writeEmptyLoop(&b, b.parameter(0))?;
    const dc = b.ssa.definitions.count();
    std.testing.expectEqual(b.parameter(1), b.readVariable(v)?)?;
    std.testing.expectEqual(dc, b.ssa.definitions.count())?;
}

pub fn testStoreAboveNestedLoopsIsReadInTheInnermostWithoutADefinitionForEach()! {
    const alloc = std.testing.allocator;
    const params: [2]TypeId = [.boolean, .string_ty];
    let b = FunctionBuilder.init(alloc, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(1))?;
    let open_h = std.array_list.Managed(BlockId).init(alloc);
    defer open_h.deinit();
    let open_e = std.array_list.Managed(BlockId).init(alloc);
    defer open_e.deinit();
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const header = b.createBlock(null)?;
        const body = b.createBlock(null)?;
        const exit = b.createBlock(null)?;
        b.declareLoopHeader(header, &[])?;
        b.jump(header)?; b.switchTo(header);
        b.branch(b.parameter(0), body, exit)?;
        b.seal(body)?; b.switchTo(body);
        open_h.append(header)?; open_e.append(exit)?;
    }
    const dc = b.ssa.definitions.count();
    std.testing.expectEqual(b.parameter(1), b.readVariable(v)?)?;
    std.testing.expectEqual(dc, b.ssa.definitions.count())?;
    while (open_h.items.len > 0) {
        const h = open_h.pop().?; const e = open_e.pop().?;
        b.jump(h)?; b.seal(h)?; b.seal(e)?; b.switchTo(e);
    }
    std.testing.expectEqual(b.parameter(1), b.readVariable(v)?)?;
    std.testing.expectEqual(dc, b.ssa.definitions.count())?;
}

pub fn testVariableStoredOnceAboveALoopThatModifiesItIsTheParameterInTheBody()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(1))?;
    * = writeEmptyLoop(&b, b.parameter(0))?;
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    const mods: [1]LocalVariable = [v];
    b.declareLoopHeader(header, &mods)?;
    b.jump(header)?; b.switchTo(header);
    b.branch(b.parameter(0), body, exit)?;
    b.seal(body)?; b.switchTo(body);
    * = enterBlocks(&b, 5)?;
    const counter = b.readVariable(v)?;
    expectOne(varParams(b, header), counter)?;
    b.writeVariable(v, b.parameter(2))?;
    b.jump(header)?; b.seal(header)?; b.seal(exit)?;
    b.switchTo(exit);
    * = writeEmptyLoop(&b, b.parameter(0))?;
    std.testing.expectEqual(counter, b.readVariable(v)?)?;
}

pub fn testLoopHeadersThatReachOneAnotherByTheirFirstEdgesAreLinked()! {
    const params: [2]TypeId = [.boolean, .string_ty];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(1))?;
    const first = b.createBlock(null)?;
    const second = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    b.declareLoopHeader(first, &[])?; b.declareLoopHeader(second, &[])?;
    b.switchTo(first); b.branch(b.parameter(0), exit, second)?;
    b.switchTo(second); b.jump(first)?;
    b.seal(first)?; b.seal(second)?; b.seal(exit)?;
    b.switchTo(exit);
    * = b.readVariable(v)?; * = enterBlocks(&b, 9)?; * = b.readVariable(v)?;
}

pub fn testRingOfLoopHeadersBelowALoopHeaderIsLinked()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const above = b.createBlock(null)?;
    const first = b.createBlock(null)?;
    const second = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    const hdrs: [3]BlockId = [above, first, second];
    for (h of hdrs) b.declareLoopHeader(h, &[])?;
    b.switchTo(second); b.jump(first)?;
    b.switchTo(first); b.branch(b.parameter(0), second, above)?;
    b.switchTo(above); b.jump(exit)?;
    b.seal(exit)?;
    for (h of hdrs) b.seal(h)?;
    b.switchTo(exit); * = enterBlocks(&b, 9)?; * = b.readVariable(v)?;
}

pub fn testLoopHeaderWhoseFirstEdgeIsItsOwnIsLinked()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const header = b.createBlock(null)?;
    const exit = b.createBlock(null)?;
    b.declareLoopHeader(header, &[])?;
    b.switchTo(header); b.branch(b.parameter(0), header, exit)?;
    b.seal(exit)?; b.seal(header)?; b.switchTo(exit);
    * = enterBlocks(&b, 9)?; * = b.readVariable(v)?;
}

pub fn testVariableListedTwiceAsModifiedHasOneParameter()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const header = b.createBlock(null)?;
    const dup: [2]LocalVariable = [v, v];
    b.declareLoopHeader(header, &dup)?;
    b.switchTo(header); * = b.readVariable(v)?;
    std.testing.expectEqual(@as(usize, 1), varParams(b, header).len)?;
}

pub fn testUnsealedBlockWithoutLoopDeclarationGetsParameter()! {
    const params: [1]TypeId = [.string_ty];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const val = b.parameter(0);
    const v = b.createVariable(null)?;
    b.writeVariable(v, val)?;
    const entry = b.currentBlock();
    const header = b.createBlock(null)?;
    b.jump(header)?; b.switchTo(header);
    const p = b.readVariable(v)?;
    std.testing.expect(p != val)?;
    expectOne(varParams(b, header), p)?;
    std.testing.expectEqual(@as(usize, 0), varArgs(b, entry, 0).len)?;
    std.testing.expectEqual(p, b.readVariable(v)?)?;
    b.seal(header)?; expectOne(varArgs(b, entry, 0), val)?;
    b.seal(header)?; expectOne(varArgs(b, entry, 0), val)?;
}

pub fn testUnwrittenVariableReadsUndefinedAtEntryHead()! {
    const alloc = std.testing.allocator;
    let b = FunctionBuilder.init(alloc, &[])?;
    defer b.~init();
    const first = b.integer(7)?;
    const v = b.createVariable(null)?;
    const entry = b.currentBlock();
    const next = enterBlock(&b, null)?;
    const val = b.readVariable(v)?;
    let vals = valuesOf(alloc, b, entry)?;
    defer vals.deinit();
    expectTwo(vals.items, val, first)?;
    std.testing.expectEqual(Opcode.undefined_val, b.opcodeOf(val).?)?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, next).len)?;
    std.testing.expectEqual(val, b.readVariable(v)?)?;
}

pub fn testReadInDeadBlockIsUndefinedThere()! {
    const alloc = std.testing.allocator;
    const params: [1]TypeId = [.number];
    let b = FunctionBuilder.init(alloc, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(0))?;
    const entry = b.currentBlock();
    const dead = b.createBlock(null)?;
    b.seal(dead)?; b.switchTo(dead);
    const val = b.readVariable(v)?;
    std.testing.expectEqual(Opcode.undefined_val, b.opcodeOf(val).?)?;
    let dv = valuesOf(alloc, b, dead)?;
    defer dv.deinit();
    expectOne(dv.items, val)?;
    let ev = valuesOf(alloc, b, entry)?;
    defer ev.deinit();
    std.testing.expectEqual(@as(usize, 0), ev.items.len)?;
}

pub fn testReadInUnreachableCycleIsUndefined()! {
    const params: [1]TypeId = [.number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(0))?;
    const first = b.createBlock(null)?;
    const second = b.createBlock(null)?;
    b.switchTo(first); b.jump(second)?;
    b.switchTo(second); b.jump(first)?;
    b.seal(first)?; b.seal(second)?;
    std.testing.expectEqual(Opcode.undefined_val, b.opcodeOf(b.readVariable(v)?).?)?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, first).len + varParams(b, second).len)?;
}

pub fn testLoopParameterOfDeclaredVariableHasDeclaredType()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(.number)?;
    b.writeVariable(v, b.integer(0)?)?;
    const header = b.createBlock(null)?;
    const mods: [1]LocalVariable = [v];
    b.declareLoopHeader(header, &mods)?;
    b.jump(header)?; b.switchTo(header);
    const counter = b.readVariable(v)?;
    b.jump(header)?; b.seal(header)?;
    expectOne(varParams(b, header), counter)?;
    std.testing.expectEqual(TypeId.number, (declaredParamType(b, counter)?).?)?;
}

pub fn testJoinParameterOfDeclaredVariableHasDeclaredType()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(.string_ty)?;
    * = writeDiamond(&b, b.parameter(0), v, [b.parameter(1), b.parameter(2)])?;
    std.testing.expectEqual(TypeId.string_ty, (declaredParamType(b, b.readVariable(v)?)?).?)?;
}

pub fn testParameterOfUndeclaredVariableHasNoType()! {
    const params: [3]TypeId = [.boolean, .number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    * = writeDiamond(&b, b.parameter(0), v, [b.parameter(1), b.parameter(2)])?;
    std.testing.expect((declaredParamType(b, b.readVariable(v)?)?) == null)?;
    const unsealed = b.createBlock(null)?;
    b.switchTo(unsealed);
    std.testing.expect((declaredParamType(b, b.readVariable(v)?)?) == null)?;
}

pub fn testChainLinksEachBlockBelowPredecessor()! {
    const alloc = std.testing.allocator;
    let b = FunctionBuilder.init(alloc, &[])?;
    defer b.~init();
    let chain = std.array_list.Managed(BlockId).init(alloc);
    defer chain.deinit();
    chain.append(b.currentBlock())?;
    let i: usize = 1;
    while (i < 40) : (i += 1) chain.append(enterBlock(&b, null)?)?;
    let depth: usize = 0;
    while (depth < chain.items.len) : (depth += 1) {
        const link = dominatorOf(b, chain.items[depth]);
        std.testing.expectEqual(depth, link.depth as usize)?;
        std.testing.expectEqual(chain.items[0], link.root)?;
        std.testing.expectEqual(if (depth == 0) chain.items[0] else chain.items[depth - 1], link.parent)?;
        std.testing.expect(dominatorOf(b, link.jump).depth <= link.depth)?;
    }
    for (block of chain.items) {
        const bd = dominatorOf(b, block).depth;
        let d: u32 = 0;
        while (d <= bd) : (d += 1) std.testing.expectEqual(chain.items[d as usize], b.ssa.ancestorAt(block, d).?)?;
        std.testing.expectEqual(block, b.ssa.ancestorAt(block, bd + 1).?)?;
    }
}

pub fn testJoinIsLinkedBelowBranchingBlock()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    * = enterBlock(&b, null)?;
    const branching = b.currentBlock();
    const d = writeDiamond(&b, b.parameter(0), v, [null, null])?;
    const checked: [3]BlockId = [d.arms[0], d.arms[1], d.join];
    for (blk of checked) {
        const link = dominatorOf(b, blk);
        std.testing.expect(link.parent == branching && link.depth == 2 && link.root == ENTRY_BLOCK)?;
    }
}

pub fn testLowestCommonAncestorOfTwoBranchesIsBranchingBlock()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const branching = enterBlocks(&b, 3)?;
    const left = b.createBlock(null)?;
    const right = b.createBlock(null)?;
    b.branch(b.parameter(0), left, right)?;
    b.seal(left)?; b.seal(right)?;
    b.switchTo(left); const left_end = enterBlocks(&b, 5)?;
    b.switchTo(right); const right_end = enterBlocks(&b, 9)?;
    std.testing.expectEqual(branching, b.ssa.lowestCommonAncestor(left_end, right_end).?)?;
    std.testing.expectEqual(branching, b.ssa.lowestCommonAncestor(right_end, left_end).?)?;
    std.testing.expectEqual(branching, b.ssa.lowestCommonAncestor(left, right_end).?)?;
    std.testing.expectEqual(left, b.ssa.lowestCommonAncestor(left_end, left).?)?;
    std.testing.expectEqual(left, b.ssa.lowestCommonAncestor(left, left_end).?)?;
    std.testing.expectEqual(right_end, b.ssa.lowestCommonAncestor(right_end, right_end).?)?;
    std.testing.expectEqual(ENTRY_BLOCK, b.ssa.lowestCommonAncestor(ENTRY_BLOCK, right_end).?)?;
}

pub fn testBlocksUnderDifferentRootsHaveNoCommonAncestor()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const reachable = enterBlocks(&b, 2)?;
    const dead = b.createBlock(null)?;
    const unsealed = b.createBlock(null)?;
    b.seal(dead)?;
    const link = dominatorOf(b, dead);
    std.testing.expect(link.parent == dead && link.depth == 0 && link.root == dead)?;
    std.testing.expect(b.ssa.lowestCommonAncestor(dead, reachable) == null)?;
    std.testing.expect(b.ssa.lowestCommonAncestor(reachable, dead) == null)?;
    std.testing.expect(b.ssa.lowestCommonAncestor(unsealed, reachable) == null)?;
    std.testing.expect(b.ssa.ancestorAt(unsealed, 0) == null)?;
}

pub fn testBlockSealedBeforePredecessorIsARoot()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    b.jump(header)?; b.switchTo(header); b.jump(body)?;
    b.seal(body)?; std.testing.expectEqual(body, dominatorOf(b, body).root)?;
    b.seal(header)?; std.testing.expectEqual(ENTRY_BLOCK, dominatorOf(b, header).root)?;
    std.testing.expectEqual(body, dominatorOf(b, body).root)?;
}

pub fn testShortcutSkipsBlocksBetweenReadAndDefinition()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const stored = writeInSuccessiveBlocks(&b, v, 2)?;
    * = enterBlocks(&b, 100)?;
    const dc = b.ssa.definitions.count();
    std.testing.expectEqual(stored, b.readVariable(v)?)?;
    std.testing.expect(b.ssa.definitions.count() <= dc + 3)?;
}

pub fn testWalkWithoutShortcutFindsSameDefinition()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.ssa.steps_through_every_join = true;
    const stored = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    const last = enterBlocks(&b, 100)?;
    switch (b.ssa.findShortcut(v, last)) { .no => {}, .to => std.testing.expect(false)? }
    const dc = b.ssa.definitions.count();
    std.testing.expectEqual(stored, b.readVariable(v)?)?;
    std.testing.expectEqual(dc + 100, b.ssa.definitions.count())?;
}

pub fn testShortcutOfVariableStoredInManyBlocksLeadsToLastStore()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const stored = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    const holder = b.currentBlock();
    const last = enterBlocks(&b, 100)?;
    switch (b.ssa.findShortcut(v, last)) { .to => |f| std.testing.expectEqual(holder, f)?, .no => std.testing.expect(false)? }
    const dc = b.ssa.definitions.count();
    std.testing.expectEqual(stored, b.readVariable(v)?)?;
    std.testing.expect(b.ssa.definitions.count() <= dc + 3)?;
}

pub fn testParameterOfLoopDeclaredBeforeTheJumpIntoItIsNotSteppedOver()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    * = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const after = b.createBlock(null)?;
    const mods: [1]LocalVariable = [v];
    b.declareLoopHeader(header, &mods)?;
    b.jump(header)?; b.switchTo(header);
    b.branch(b.parameter(0), body, after)?;
    b.seal(body)?; b.switchTo(body);
    * = writeDiamond(&b, b.parameter(0), v, [null, null])?;
    expectOne(varParams(b, header), b.readVariable(v)?)?;
}

pub fn testStoreInABlockThatEndsBehindTheJoinItLeadsToIsNotSteppedOver()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const stored = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    const before = enterBlock(&b, null)?;
    const join = b.createBlock(null)?;
    const late = b.createBlock(null)?;
    b.branch(b.parameter(0), join, late)?;
    b.switchTo(join);
    const chain: [5]BlockId = [b.createBlock(null)?, b.createBlock(null)?, b.createBlock(null)?, b.createBlock(null)?, b.createBlock(null)?];
    for (blk of chain) { b.jump(blk)?; b.switchTo(blk); }
    b.seal(late)?; b.switchTo(late);
    const other = b.integer(-1)?;
    b.writeVariable(v, other)?; b.jump(join)?;
    b.seal(join)?;
    for (blk of chain) b.seal(blk)?;
    b.switchTo(chain[4]);
    expectOne(varParams(b, join), b.readVariable(v)?)?;
    expectOne(varArgs(b, before, 0), stored)?;
    expectOne(varArgs(b, late, 0), other)?;
}

pub fn testJoinEnteredOutOfALoopThatNobodyEntersKeepsItsParameter()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const stored = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    const before = enterBlock(&b, null)?;
    const header = b.createBlock(null)?;
    const body = b.createBlock(null)?;
    const join = b.createBlock(null)?;
    b.jump(join)?; b.declareLoopHeader(header, &[])?;
    b.switchTo(header); b.jump(body)?;
    b.seal(body)?; b.switchTo(body); b.jump(join)?;
    b.seal(header)?; b.seal(join)?; b.switchTo(join);
    expectOne(varParams(b, join), b.readVariable(v)?)?;
    expectOne(varArgs(b, before, 0), stored)?;
}

pub fn testArmThatDoesNotStoreFindsTheStoreFarAboveWithoutADefinitionForEachJoin()! {
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    const other = b.createVariable(null)?;
    const above = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    let c: usize = 0;
    while (c < 100) : (c += 1) * = writeDiamond(&b, b.parameter(0), other, [b.integer(c as i64)?, null])?;
    const late = b.integer(-1)?;
    const dc = b.ssa.definitions.count();
    const d = writeDiamond(&b, b.parameter(0), v, [late, null])?;
    expectOne(varParams(b, d.join), b.readVariable(v)?)?;
    expectOne(varArgs(b, d.arms[0], 0), late)?;
    expectOne(varArgs(b, d.arms[1], 0), above)?;
    std.testing.expect(b.ssa.definitions.count() <= dc + 8)?;
}

pub fn testDefinitionBlocksPastShortcutLimitAreListedInTheOrderOfTheirEnds()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const v = b.createVariable(null)?;
    * = writeInSuccessiveBlocks(&b, v, MAX_SHORTCUT_DEFINITION_BLOCKS + 4)?;
    std.testing.expectEqual(MAX_SHORTCUT_DEFINITION_BLOCKS + 4, b.ssa.variables.items[v as usize].definition_blocks.items.len)?;
    const rw = b.createVariable(null)?;
    let c: i64 = 0;
    while (c < 3) : (c += 1) b.writeVariable(rw, b.integer(c)?)?;
    const cur: [1]BlockId = [b.currentBlock()];
    std.testing.expectEqualSlices(BlockId, &cur, b.ssa.variables.items[rw as usize].definition_blocks.items)?;
}

pub fn testPredecessorsAreUniqueAndEntered()! {
    const alloc = std.testing.allocator;
    const params: [1]TypeId = [.boolean];
    let b = FunctionBuilder.init(alloc, &params)?;
    defer b.~init();
    const entry = b.currentBlock();
    const h = createCatchHandler(&b)?;
    const live = b.createBlock(h)?;
    b.branch(b.parameter(0), live, live)?; b.seal(live)?;
    const dead = b.createBlock(h)?; b.seal(dead)?;
    const unsealed = b.createBlock(h)?;
    std.testing.expectEqual(@as(usize, 2), b.ssa.predecessorCount(live))?;
    let ul = b.ssa.uniquePredecessors(alloc, live)?;
    defer ul.deinit();
    const ee: [1]BlockId = [entry];
    std.testing.expectEqualSlices(BlockId, &ee, ul.items)?;
    std.testing.expectEqual(@as(usize, 3), b.ssa.predecessorCount(h.target_block))?;
    let uh = b.ssa.uniquePredecessors(alloc, h.target_block)?;
    defer uh.deinit();
    const eh: [2]BlockId = [live, unsealed];
    std.testing.expectEqualSlices(BlockId, &eh, uh.items)?;
    std.testing.expect(b.ssa.isNeverEntered(dead))?;
    std.testing.expect(!b.ssa.isNeverEntered(entry) && !b.ssa.isNeverEntered(live) && !b.ssa.isNeverEntered(unsealed))?;
}

pub fn testSplitNeedsOpenCoveredBlockWithAValueAndAVisibleVariable()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const vis = b.createVariable(null)?;
    * = b.undefinedVal()?;
    std.testing.expect(!b.mustSplitBeforeStore(vis))?;
    const h = createCatchHandler(&b)?;
    const inner = b.createVariable(null)?;
    * = enterBlock(&b, h)?;
    std.testing.expect(!b.mustSplitBeforeStore(vis))?;
    * = b.undefinedVal()?;
    std.testing.expect(b.mustSplitBeforeStore(vis) && !b.mustSplitBeforeStore(inner))?;
    b.returnValue(null)?;
    std.testing.expect(!b.mustSplitBeforeStore(vis))?;
}

pub fn testSplitContinuesInSealedBlockUnderSameHandler()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const h = createCatchHandler(&b)?;
    const covered = enterBlock(&b, h)?;
    * = b.undefinedVal()?;
    b.splitCurrentBlock()?;
    const next = b.currentBlock();
    std.testing.expect(next != covered && b.isOpen() && b.ssa.isSealed(next))?;
    std.testing.expectEqual(h.target_block, b.handlerOf(next).?.target_block)?;
    const ec: [1]BlockId = [covered];
    const eh: [2]BlockId = [covered, next];
    std.testing.expectEqualSlices(BlockId, &ec, b.ssa.predecessorsOf(next))?;
    std.testing.expectEqualSlices(BlockId, &eh, b.ssa.predecessorsOf(h.target_block))?;
    const term = b.blocks.items[covered as usize].terminator.?;
    std.testing.expect(term.kind == .jump && term.targets_end - term.targets_start == 1)?;
    std.testing.expectEqual(next, b.targets.items[term.targets_start as usize].block)?;
}

pub fn testStoreAfterSplitIsDefinedInNextBlockOnly()! {
    const params: [2]TypeId = [.number, .number];
    let b = FunctionBuilder.init(std.testing.allocator, &params)?;
    defer b.~init();
    const v = b.createVariable(null)?;
    b.writeVariable(v, b.parameter(0))?;
    const h = createCatchHandler(&b)?;
    const covered = enterBlock(&b, h)?;
    * = b.undefinedVal()?;
    b.writeVariable(v, b.parameter(1))?;
    const next = b.currentBlock();
    std.testing.expect(next != covered && b.ssa.getDef(covered, v) == null)?;
    std.testing.expectEqual(b.parameter(1), b.ssa.getDef(next, v).?)?;
    b.returnValue(null)?; b.seal(h.target_block)?; b.switchTo(h.target_block);
    expectOne(varParams(b, h.target_block), b.readVariable(v)?)?;
    expectOne(handlerArgs(b, covered), b.parameter(0))?;
    expectOne(handlerArgs(b, next), b.parameter(1))?;
    std.testing.expectEqual(@as(usize, 0), varArgs(b, covered, 0).len)?;
}

pub fn testRemovedHandlerParameterPopsHandlerArguments()! {
    let b = FunctionBuilder.init(std.testing.allocator, &[])?;
    defer b.~init();
    const unchanged = b.createVariable(null)?;
    const changed = b.createVariable(null)?;
    const stored = writeInSuccessiveBlocks(&b, unchanged, MAX_SHORTCUT_DEFINITION_BLOCKS + 1)?;
    const h = createCatchHandler(&b)?;
    const first = enterBlock(&b, h)?;
    const other = b.integer(-1)?;
    b.writeVariable(changed, other)?;
    const second = b.currentBlock();
    std.testing.expect(second != first)?;
    b.returnValue(null)?;
    const dead = b.createBlock(null)?;
    b.seal(dead)?; b.switchTo(dead);
    b.writeVariable(unchanged, other)?; b.unreachableTerm()?;
    b.seal(h.target_block)?; b.switchTo(h.target_block);
    std.testing.expectEqual(stored, b.readVariable(unchanged)?)?;
    std.testing.expectEqual(@as(usize, 0), varParams(b, h.target_block).len + handlerArgs(b, first).len + handlerArgs(b, second).len)?;
}

fn narrow(b: *FunctionBuilder, v: LocalVariable)! {
    const val = b.readVariable(v)?;
    b.writeNarrowedVariable(v, b.typeOf(b.valueBehindTests(val))?, val)?;
}

pub fn testEveryEdgeOfASwitchWithManyKeysIntoABlockGetsTheArgumentOfThatBlock()! {
    const alloc = std.testing.allocator;
    const counts: [4]usize = [7, 8, 9, 40];
    for (kc of counts) {
        const params: [1]TypeId = [.number];
        let b = FunctionBuilder.init(alloc, &params)?;
        defer b.~init();
        const v = b.createVariable(null)?;
        const above = b.integer(1)?;
        b.writeVariable(v, above)?;
        const entry = b.currentBlock();
        const even = b.createBlock(null)?;
        const odd = b.createBlock(null)?;
        const otherwise = b.createBlock(null)?;
        let dests = std.array_list.Managed(BlockId).init(alloc);
        defer dests.deinit();
        let k: usize = 0;
        while (k < kc) : (k += 1) dests.append(if (k % 2 == 0) even else odd)?;
        dests.append(otherwise)?;
        b.closeWith(.switch_term, dests.items)?;
        b.seal(otherwise)?; b.switchTo(otherwise); b.returnValue(null)?;
        b.seal(odd)?; b.switchTo(odd);
        const stored = b.integer(2)?;
        b.writeVariable(v, stored)?; b.jump(even)?;
        b.seal(even)?; b.switchTo(even);
        expectOne(varParams(b, even), b.readVariable(v)?)?;
        expectOne(varArgs(b, odd, 0), stored)?;
        let edge_count: usize = 0;
        let t: usize = 0;
        while (t < kc + 1) : (t += 1) {
            const first_idx = b.blocks.items[entry as usize].terminator.?.targets_start as usize;
            if (b.targets.items[first_idx + t].block == even) {
                expectOne(varArgs(b, entry, t), above)?;
                edge_count += 1;
            } else {
                std.testing.expectEqual(@as(usize, 0), varArgs(b, entry, t).len)?;
            }
        }
        std.testing.expectEqual((kc + 1) / 2, edge_count)?;
    }
}

fn fillNested(b: *FunctionBuilder, g: *Generator, all: []const LocalVariable, written: []const LocalVariable, exits: []const BlockId, depth: usize)! {
    const steps = 1 + g.below(5);
    let step: usize = 0;
    while (step < steps) : (step += 1) {
        const cond = b.parameter(0);
        const kind = g.below(if (depth == 0) 2 else 8);
        if (kind == 0 && g.oneIn(3)) { narrow(b, all[g.below(all.len)])?; continue; }
        if (kind == 0) { b.writeVariable(written[g.below(written.len)], b.integer(g.below(1000) as i64)?)?; continue; }
        if (kind == 1) { * = b.typeOf(b.readVariable(all[g.below(all.len)])?)?; continue; }
        const cov = b.handlerOf(b.currentBlock());
        const after = b.createBlock(cov)?;
        if (kind == 2 || kind == 7) {
            const arms: [2]BlockId = [b.createBlock(cov)?, b.createBlock(cov)?];
            const tested = all[g.below(all.len)];
            b.branch(cond, arms[0], arms[1])?;
            for (arm of arms) {
                b.seal(arm)?; b.switchTo(arm);
                if (kind == 7) narrow(b, tested)?;
                fillNested(b, g, all, written, exits, depth - 1)?;
                b.jump(after)?;
            }
        } else if (kind == 3) {
            const header = b.createBlock(cov)?;
            const body = b.createBlock(cov)?;
            const inner = written[0..(1 + g.below(written.len))];
            b.declareLoopHeader(header, inner)?;
            b.jump(header)?; b.switchTo(header);
            b.branch(cond, body, after)?;
            b.seal(body)?; b.switchTo(body);
            const lexits: [2]BlockId = [after, header];
            fillNested(b, g, all, inner, &lexits, depth - 1)?;
            b.jump(header)?; b.seal(header)?;
        } else if (kind == 4) {
            const leaving = b.createBlock(cov)?;
            b.branch(cond, leaving, after)?;
            b.seal(leaving)?; b.switchTo(leaving);
            fillNested(b, g, all, written, exits, depth - 1)?;
            const pick = g.below(3);
            if (pick < exits.len) b.jump(exits[pick])? else b.returnValue(null)?;
        } else if (kind == 5) {
            const h = b.createHandler(.catch_role, cov)?;
            const inside = b.createBlock(h)?;
            b.jump(inside)?; b.seal(inside)?; b.switchTo(inside);
            * = b.typeOf(cond)?;
            fillNested(b, g, all, written, exits, depth - 1)?;
            b.jump(after)?;
            b.seal(h.target_block)?; b.switchTo(h.target_block);
            * = b.catchValue()?;
            fillNested(b, g, all, written, exits, depth - 1)?;
            b.jump(after)?;
        } else {
            b.returnValue(null)?;
            const dead = b.createBlock(cov)?;
            b.seal(dead)?; b.switchTo(dead);
            fillNested(b, g, all, written, exits, depth - 1)?;
        }
        b.seal(after)?; b.switchTo(after);
    }
}

pub fn testBodyIsTheSameWithShortcutsInTheOrderOfEndsAndStepByStep()! {
    const alloc = std.testing.allocator;
    let def_counts: [2]usize = [0, 0];
    let seed: u64 = 1;
    while (seed <= 40) : (seed += 1) {
        const params: [1]TypeId = [.boolean];
        let b0 = FunctionBuilder.init(alloc, &params)?;
        defer b0.~init();
        let b1 = FunctionBuilder.init(alloc, &params)?;
        defer b1.~init();
        b0.ssa.steps_through_every_join = false;
        b1.ssa.steps_through_every_join = true;
        let m: usize = 0;
        while (m < 2) : (m += 1) {
            let cur = if (m == 0) &b0 else &b1;
            const all: [4]LocalVariable = [cur.createVariable(null)?, cur.createVariable(null)?, cur.createVariable(null)?, cur.createVariable(null)?];
            let g = Generator.new(seed);
            for (v of all) cur.writeVariable(v, cur.integer(-1)?)?;
            fillNested(cur, &g, &all, &all, &[], 4)?;
            for (v of all) * = cur.typeOf(cur.readVariable(v)?)?;
            cur.returnValue(null)?;
            def_counts[m] += cur.ssa.definitions.count();
        }
        std.testing.expectEqual(b0.finishBody().block_count, b1.finishBody().block_count)?;
    }
    std.testing.expect(def_counts[0] <= def_counts[1])?;
}
