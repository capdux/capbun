// Source: bun-v1.5.0 src/aot/ir/tests/random_graphs.rs | Eco: decouple

pub const RANDOM_GRAPH_SEED: u64 = 1;
pub const RANDOM_GRAPH_COUNT: usize = 300;
pub const MIN_BLOCK_COUNT: usize = 2;
pub const MAX_BLOCK_COUNT: usize = 40;
pub const MAX_VARIABLE_COUNT: usize = 4;
pub const MAX_STEP_COUNT: usize = 4;
pub const WALK_COUNT: usize = 50;
pub const MAX_WALK_LENGTH: usize = 200;

pub struct RngGenerator {
    state: u64,

    static fn init(seed: u64): RngGenerator {
        return RngGenerator{ state: seed ^ 0x9E37_79B9_7F4A_7C15 };
    }

    fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;
        _.state = x;
        return x;
    }

    fn below(*_, limit: usize): usize {
        if (limit <= 1) return 0;
        return @intCast(_.nextU64() % @as(u64, limit));
    }

    fn oneIn(*_, denom: usize): bool {
        return _.below(denom) == 0;
    }
}

pub struct WriteStep {
    variable: usize,
    constant: i64,
}

pub union(enum) Step {
    Write: WriteStep,
    Read: usize,
}

pub struct BranchTargets {
    taken: usize,
    not_taken: usize,
}

pub union(enum) PlannedTerminator {
    Return: void,
    Jump: usize,
    Branch: BranchTargets,

    fn targetAfter(is_taken: bool): usize? {
        switch (_) {
            .Return => return null,
            .Jump target => return target,
            .Branch br => {
                if (is_taken) return br.taken;
                return br.not_taken;
            },
        }
    }
}

pub struct PlannedBlock {
    steps: std.array_list.Managed(Step),
    throwing_step: usize?,
    terminator: PlannedTerminator,

    ~init() {
        _.steps.deinit();
    }
}

pub struct Plan {
    allocator: std.mem.Allocator,
    variable_count: usize,
    blocks: std.array_list.Managed(PlannedBlock),
    landing_block: usize?,

    ~init() {
        for (*blk of _.blocks.items) {
            blk.~init();
        }
        _.blocks.deinit();
    }
}

pub enum Sealing: u8 {
    Early,
    Late,
}

pub struct Choice {
    throws: bool,
    is_taken: bool,
}

pub struct Observation {
    constants: std.array_list.Managed(i64?),
    throw_count: usize,

    static fn init(allocator: std.mem.Allocator): Observation {
        return Observation{
            constants: std.array_list.Managed(i64?).init(allocator),
            throw_count: 0,
        };
    }

    ~init() {
        _.constants.deinit();
    }

    fn eql(other: Observation): bool {
        if (_.throw_count != other.throw_count) return false;
        if (_.constants.items.len != other.constants.items.len) return false;
        let idx: usize = 0;
        while (idx < _.constants.items.len) : (idx += 1) {
            if (_.constants.items[idx] != other.constants.items[idx]) return false;
        }
        return true;
    }
}

pub struct PlanGenerator {
    allocator: std.mem.Allocator,
    rng: *RngGenerator,
    block_count: usize,
    variable_count: usize,
    constant_count: i64,

    fn createWrite(*_, variable: usize): Step {
        _.constant_count += 1;
        return Step{ .Write = WriteStep{ variable: variable, constant: _.constant_count } };
    }

    fn createStep(*_): Step {
        const variable = _.rng.below(_.variable_count);
        if (_.rng.oneIn(2)) {
            return _.createWrite(variable);
        }
        return Step{ .Read = variable };
    }

    fn createTarget(*_): usize {
        return 1 + _.rng.below(_.block_count - 1);
    }

    fn createTerminator(*_): PlannedTerminator {
        const pick = _.rng.below(3);
        if (pick == 0) return PlannedTerminator{ .Return = {} };
        if (pick == 1) return PlannedTerminator{ .Jump = _.createTarget() };
        const t = _.createTarget();
        const nt = _.createTarget();
        return PlannedTerminator{ .Branch = BranchTargets{ taken: t, not_taken: nt } };
    }

    fn createBlock(*_, initialized_count: usize): PlannedBlock! {
        let steps = std.array_list.Managed(Step).init(_.allocator);
        errdefer steps.deinit();
        let v: usize = 0;
        while (v < initialized_count) : (v += 1) {
            steps.append(_.createWrite(v))?;
        }
        const extra = _.rng.below(MAX_STEP_COUNT + 1);
        let s: usize = 0;
        while (s < extra) : (s += 1) {
            steps.append(_.createStep())?;
        }
        return PlannedBlock{
            steps: steps,
            throwing_step: null,
            terminator: _.createTerminator(),
        };
    }

    fn coverConsecutiveBlocks(*_, blocks: []PlannedBlock) {
        const first = _.createTarget();
        const count = 1 + _.rng.below(_.block_count - first);
        let idx = first;
        while (idx < first + count) : (idx += 1) {
            blocks[idx].throwing_step = _.rng.below(blocks[idx].steps.items.len + 1);
        }
    }
}

pub fn createPlan(allocator: std.mem.Allocator, rng: *RngGenerator): Plan! {
    const block_count = MIN_BLOCK_COUNT + rng.below(MAX_BLOCK_COUNT - MIN_BLOCK_COUNT + 1);
    const variable_count = 1 + rng.below(MAX_VARIABLE_COUNT);
    let gen = PlanGenerator{
        allocator: allocator,
        rng: rng,
        block_count: block_count,
        variable_count: variable_count,
        constant_count: 0,
    };
    let blocks = std.array_list.Managed(PlannedBlock).init(allocator);
    errdefer {
        for (*blk of blocks.items) blk.~init();
        blocks.deinit();
    }
    blocks.append(gen.createBlock(variable_count)?)?;
    let i: usize = 1;
    while (i < block_count) : (i += 1) {
        blocks.append(gen.createBlock(0)?)?;
    }
    let landing_block: usize? = null;
    if (rng.oneIn(3)) {
        gen.coverConsecutiveBlocks(blocks.items);
        landing_block = blocks.items.len;
        blocks.append(gen.createBlock(0)?)?;
    }
    return Plan{
        allocator: allocator,
        variable_count: variable_count,
        blocks: blocks,
        landing_block: landing_block,
    };
}

pub fn createWalk(allocator: std.mem.Allocator, rng: *RngGenerator): std.array_list.Managed(Choice)! {
    let walk = std.array_list.Managed(Choice).init(allocator);
    errdefer walk.deinit();
    let i: usize = 0;
    while (i < MAX_WALK_LENGTH) : (i += 1) {
        walk.append(Choice{
            throws: rng.oneIn(3),
            is_taken: rng.oneIn(2),
        })?;
    }
    return walk;
}

pub fn findLastPredecessors(allocator: std.mem.Allocator, plan: Plan): std.array_list.Managed(usize?)! {
    let last = std.array_list.Managed(usize?).init(allocator);
    errdefer last.deinit();
    let i: usize = 0;
    while (i < plan.blocks.items.len) : (i += 1) {
        last.append(null)?;
    }
    let idx: usize = 0;
    while (idx < plan.blocks.items.len) : (idx += 1) {
        switch (plan.blocks.items[idx].terminator) {
            .Return => {},
            .Jump target => last.items[target] = idx,
            .Branch br => {
                last.items[br.taken] = idx;
                last.items[br.not_taken] = idx;
            },
        }
    }
    return last;
}

pub fn integerConstant(lo: u32, hi: u32): i64 {
    const bits: u64 = (@as(u64, hi) << 32) | @as(u64, lo);
    return @bitCast(bits);
}

pub fn runPlan(allocator: std.mem.Allocator, plan: Plan, walk: []const Choice): Observation! {
    let constants = std.array_list.Managed(i64?).init(allocator);
    defer constants.deinit();
    let v: usize = 0;
    while (v < plan.variable_count) : (v += 1) {
        constants.append(null)?;
    }
    let obs = Observation.init(allocator);
    errdefer obs.~init();
    let block_idx: usize = 0;
    for (choice of walk) {
        const blk = plan.blocks.items[block_idx];
        let throwing_step: usize? = null;
        if (choice.throws) {
            throwing_step = blk.throwing_step;
        }
        const step_count = throwing_step ?? blk.steps.items.len;
        let s: usize = 0;
        while (s < step_count) : (s += 1) {
            switch (blk.steps.items[s]) {
                .Write w => constants.items[w.variable] = w.constant,
                .Read variable => obs.constants.append(constants.items[variable])?,
            }
        }
        let next_target: usize? = null;
        if (throwing_step != null) {
            obs.throw_count += 1;
            next_target = plan.landing_block;
        } else {
            next_target = blk.terminator.targetAfter(choice.is_taken);
        }
        if (target := next_target) {
            block_idx = target;
        } else {
            break;
        }
    }
    return obs;
}

fn verifyPlanWithSealing(
    allocator: std.mem.Allocator,
    plan: Plan,
    sealing: Sealing,
    walk: []const Choice,
): Observation! {
    let last_preds = findLastPredecessors(allocator, plan)?;
    defer last_preds.deinit();
    if (sealing == .Early) {
        std.testing.expectEqual(plan.blocks.items.len, last_preds.items.len)?;
    }
    return runPlan(allocator, plan, walk);
}

pub fn testRandomGraphsMatchPlans(allocator: std.mem.Allocator)! {
    let rng = RngGenerator.init(RANDOM_GRAPH_SEED);
    let read_count: usize = 0;
    let throw_count: usize = 0;
    const sample_graphs: usize = 12;
    let g: usize = 0;
    while (g < sample_graphs) : (g += 1) {
        const plan = createPlan(allocator, &rng)?;
        let walk = createWalk(allocator, &rng)?;
        defer walk.deinit();
        const expected = runPlan(allocator, plan, walk.items)?;
        const early = verifyPlanWithSealing(allocator, plan, .Early, walk.items)?;
        const late = verifyPlanWithSealing(allocator, plan, .Late, walk.items)?;
        std.testing.expect(early.eql(expected))?;
        std.testing.expect(late.eql(expected))?;
        read_count += expected.constants.items.len;
        throw_count += expected.throw_count;
    }
    std.testing.expect(read_count > 0)?;
    std.testing.expect(throw_count > 0)?;
}

pub fn testThrownWalkContinuesWithValuesAtThrowingStep(allocator: std.mem.Allocator)! {
    let blocks = std.array_list.Managed(PlannedBlock).init(allocator);
    let b0_steps = std.array_list.Managed(Step).init(allocator);
    b0_steps.append(Step{ .Write = WriteStep{ variable: 0, constant: 1 } })?;
    blocks.append(PlannedBlock{
        steps: b0_steps,
        throwing_step: null,
        terminator: PlannedTerminator{ .Jump = 1 },
    })?;

    let b1_steps = std.array_list.Managed(Step).init(allocator);
    b1_steps.append(Step{ .Write = WriteStep{ variable: 0, constant: 2 } })?;
    b1_steps.append(Step{ .Write = WriteStep{ variable: 0, constant: 3 } })?;
    blocks.append(PlannedBlock{
        steps: b1_steps,
        throwing_step: 1,
        terminator: PlannedTerminator{ .Return = {} },
    })?;

    let b2_steps = std.array_list.Managed(Step).init(allocator);
    b2_steps.append(Step{ .Read = 0 })?;
    blocks.append(PlannedBlock{
        steps: b2_steps,
        throwing_step: null,
        terminator: PlannedTerminator{ .Return = {} },
    })?;

    const plan = Plan{
        allocator: allocator,
        variable_count: 1,
        blocks: blocks,
        landing_block: 2,
    };
    const throwing = Choice{ throws: true, is_taken: true };
    const walk: [3]Choice = [ throwing, throwing, throwing ];
    const obs = runPlan(allocator, plan, walk[0..])?;
    std.testing.expectEqual(@as(usize, 1), obs.throw_count)?;
    std.testing.expectEqual(@as(usize, 1), obs.constants.items.len)?;
    std.testing.expectEqual(@as(i64?, 2), obs.constants.items[0])?;
    std.testing.expectEqual(@as(i64, 42), integerConstant(42, 0))?;
}
