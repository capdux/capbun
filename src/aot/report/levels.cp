// Source: bun-v1.5.0 src/aot/report/levels.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";

pub const ModuleId = engine_records.ModuleId;
pub const ModuleOrigin = engine_records.ModuleOrigin;

pub enum KnowledgeLevel: u8 {
    Unknown = 0,
    Expected = 1,
    Proven = 2,
}

pub const KNOWLEDGE_LEVEL_COUNT: usize = 3;

pub const ALL_KNOWLEDGE_LEVELS: [KNOWLEDGE_LEVEL_COUNT]KnowledgeLevel = [
    KnowledgeLevel.Unknown,
    KnowledgeLevel.Expected,
    KnowledgeLevel.Proven,
];

pub const ASCENDING_LEVELS: [KNOWLEDGE_LEVEL_COUNT]KnowledgeLevel = [
    KnowledgeLevel.Unknown,
    KnowledgeLevel.Expected,
    KnowledgeLevel.Proven,
];

pub enum AccessCost: u8 {
    ByName = 0,
    TestsReceiver = 1,
    TestsSlot = 2,
    Free = 3,
}

pub const ACCESS_COST_COUNT: usize = 4;

pub const ALL_ACCESS_COSTS: [ACCESS_COST_COUNT]AccessCost = [
    AccessCost.ByName,
    AccessCost.TestsReceiver,
    AccessCost.TestsSlot,
    AccessCost.Free,
];

pub struct AccessCountRecord {
    module: u32,
    accesses: [KNOWLEDGE_LEVEL_COUNT]u32,
    calls: [KNOWLEDGE_LEVEL_COUNT]u32,
    type_tests: u32,
    access_costs: [ACCESS_COST_COUNT]u32,

    fn moduleId(): ModuleId {
        return ModuleId{ raw: _.module };
    }
}

pub fn rankOf(level: KnowledgeLevel): usize {
    return switch (level) {
        .Unknown => 0,
        .Expected => 1,
        .Proven => 2,
    };
}

pub struct LevelCounts {
    counts: [KNOWLEDGE_LEVEL_COUNT]u64 = [ 0, 0, 0 ],

    static fn default(): LevelCounts {
        return LevelCounts{ counts: [ 0, 0, 0 ] };
    }

    static fn fromWords(words: [KNOWLEDGE_LEVEL_COUNT]u32): LevelCounts {
        return LevelCounts{
            counts: [
                @as(u64, words[0]),
                @as(u64, words[1]),
                @as(u64, words[2]),
            ],
        };
    }

    fn get(level: KnowledgeLevel): u64 {
        return _.counts[rankOf(level)];
    }

    fn add(*_, level: KnowledgeLevel, amount: u64) {
        _.counts[rankOf(level)] += amount;
    }

    fn addCounts(*_, other: LevelCounts) {
        let i: usize = 0;
        while (i < KNOWLEDGE_LEVEL_COUNT) : (i += 1) {
            _.counts[i] += other.counts[i];
        }
    }

    fn total(): u64 {
        return _.counts[0] + _.counts[1] + _.counts[2];
    }

    fn typed(): u64 {
        return _.get(.Proven);
    }

    fn untyped(): u64 {
        return _.get(.Expected) + _.get(.Unknown);
    }

    fn eql(other: LevelCounts): bool {
        let i: usize = 0;
        while (i < KNOWLEDGE_LEVEL_COUNT) : (i += 1) {
            if (_.counts[i] != other.counts[i]) return false;
        }
        return true;
    }
}

pub enum AccessColumn: u8 {
    Free = 0,
    Tested = 1,
    ByName = 2,

    static fn of(cost: AccessCost): AccessColumn {
        return switch (cost) {
            .Free => .Free,
            .TestsReceiver, .TestsSlot => .Tested,
            .ByName => .ByName,
        };
    }
}

pub const ALL_ACCESS_COLUMNS: [3]AccessColumn = [
    AccessColumn.Free,
    AccessColumn.Tested,
    AccessColumn.ByName,
];

pub struct CostCounts {
    counts: [ACCESS_COST_COUNT]u64 = [ 0, 0, 0, 0 ],

    static fn default(): CostCounts {
        return CostCounts{ counts: [ 0, 0, 0, 0 ] };
    }

    static fn fromWords(words: [ACCESS_COST_COUNT]u32): CostCounts {
        return CostCounts{
            counts: [
                @as(u64, words[0]),
                @as(u64, words[1]),
                @as(u64, words[2]),
                @as(u64, words[3]),
            ],
        };
    }

    fn get(cost: AccessCost): u64 {
        return _.counts[@intFromEnum(cost)];
    }

    fn addCounts(*_, other: CostCounts) {
        let i: usize = 0;
        while (i < ACCESS_COST_COUNT) : (i += 1) {
            _.counts[i] += other.counts[i];
        }
    }

    fn inColumn(column: AccessColumn): u64 {
        let sum: u64 = 0;
        for (cost of ALL_ACCESS_COSTS) {
            if (AccessColumn.of(cost) == column) {
                sum += _.get(cost);
            }
        }
        return sum;
    }

    fn total(): u64 {
        return _.counts[0] + _.counts[1] + _.counts[2] + _.counts[3];
    }

    fn free(): u64 {
        return _.get(.Free);
    }

    fn notFree(): u64 {
        return _.total() - _.free();
    }

    fn eql(other: CostCounts): bool {
        let i: usize = 0;
        while (i < ACCESS_COST_COUNT) : (i += 1) {
            if (_.counts[i] != other.counts[i]) return false;
        }
        return true;
    }
}

pub struct SiteTotals {
    accesses: LevelCounts = LevelCounts{},
    access_costs: CostCounts = CostCounts{},
    calls: LevelCounts = LevelCounts{},
    type_tests: u64 = 0,

    static fn default(): SiteTotals {
        return SiteTotals{
            accesses: LevelCounts.default(),
            access_costs: CostCounts.default(),
            calls: LevelCounts.default(),
            type_tests: 0,
        };
    }

    fn addRecord(*_, record: AccessCountRecord) {
        const added = SiteTotals{
            accesses: LevelCounts.fromWords(record.accesses),
            access_costs: CostCounts.fromWords(record.access_costs),
            calls: LevelCounts.fromWords(record.calls),
            type_tests: @as(u64, record.type_tests),
        };
        _.addTotals(added);
    }

    fn addTotals(*_, other: SiteTotals) {
        _.accesses.addCounts(other.accesses);
        _.access_costs.addCounts(other.access_costs);
        _.calls.addCounts(other.calls);
        _.type_tests += other.type_tests;
    }

    fn eql(other: SiteTotals): bool {
        return _.accesses.eql(other.accesses) &&
            _.access_costs.eql(other.access_costs) &&
            _.calls.eql(other.calls) &&
            _.type_tests == other.type_tests;
    }
}

pub struct ProgramTotals {
    program: SiteTotals = SiteTotals{},
    dependencies: SiteTotals = SiteTotals{},

    static fn default(): ProgramTotals {
        return ProgramTotals{
            program: SiteTotals.default(),
            dependencies: SiteTotals.default(),
        };
    }

    fn combined(): SiteTotals {
        let all = _.program;
        all.addTotals(_.dependencies);
        return all;
    }

    fn eql(other: ProgramTotals): bool {
        return _.program.eql(other.program) && _.dependencies.eql(other.dependencies);
    }
}

pub fn totalsOf(records: []const AccessCountRecord, origins: []const ModuleOrigin): ProgramTotals {
    let totals = ProgramTotals.default();
    for (record of records) {
        const idx = @as(usize, record.module);
        const origin: ModuleOrigin = if (idx < origins.len) origins[idx] else .Runtime;
        switch (origin) {
            .Program => totals.program.addRecord(record),
            .Dependency => totals.dependencies.addRecord(record),
            .Runtime => {},
        }
    }
    return totals;
}

fn makeTestRecord(module: u32, accesses: [3]u32, calls: [3]u32): AccessCountRecord {
    return AccessCountRecord{
        module: module,
        accesses: accesses,
        calls: calls,
        type_tests: 1,
        access_costs: [ accesses[0], 0, accesses[1], accesses[2] ],
    };
}

pub fn testLevelsAndCosts() {
    const origins: [3]ModuleOrigin = [ .Program, .Dependency, .Runtime ];
    const r0 = makeTestRecord(0, [ 1, 2, 4 ], [ 0, 0, 0 ]);
    const single: [1]AccessCountRecord = [ r0 ];
    const program = totalsOf(single[0..1], origins[0..3]).program;
    std.debug.assert(program.accesses.get(.Unknown) == 1);
    std.debug.assert(program.accesses.get(.Expected) == 2);
    std.debug.assert(program.accesses.get(.Proven) == 4);
    std.debug.assert(program.accesses.total() == 7);
    std.debug.assert(program.accesses.typed() == 4);
    std.debug.assert(program.accesses.untyped() == 3);

    const costs = CostCounts.fromWords([ 1, 2, 4, 8 ]);
    std.debug.assert(costs.get(.ByName) == 1);
    std.debug.assert(costs.get(.TestsReceiver) == 2);
    std.debug.assert(costs.get(.TestsSlot) == 4);
    std.debug.assert(costs.get(.Free) == 8);
    std.debug.assert(costs.free() == 8);
    std.debug.assert(costs.notFree() == 7);
    std.debug.assert(costs.total() == 15);
    std.debug.assert(costs.inColumn(.Free) == 8);
    std.debug.assert(costs.inColumn(.Tested) == 6);
    std.debug.assert(costs.inColumn(.ByName) == 1);

    let rank: usize = 0;
    for (lvl of ASCENDING_LEVELS) {
        std.debug.assert(rankOf(lvl) == rank);
        let c = LevelCounts.default();
        c.add(lvl, 1);
        const is_proven = lvl == .Proven;
        std.debug.assert(c.typed() == (if (is_proven) @as(u64, 1) else @as(u64, 0)));
        std.debug.assert(c.untyped() == (if (!is_proven) @as(u64, 1) else @as(u64, 0)));
        rank += 1;
    }

    const recs: [4]AccessCountRecord = [
        makeTestRecord(0, [ 1, 0, 0 ], [ 0, 0, 2 ]),
        makeTestRecord(1, [ 0, 0, 5 ], [ 0, 0, 0 ]),
        makeTestRecord(2, [ 9, 9, 9 ], [ 9, 9, 9 ]),
        makeTestRecord(0, [ 0, 0, 1 ], [ 0, 0, 0 ]),
    ];
    const totals = totalsOf(recs[0..4], origins[0..3]);
    std.debug.assert(totals.program.accesses.total() == 2);
    std.debug.assert(totals.program.access_costs.total() == 2);
    std.debug.assert(totals.combined().access_costs.free() == 6);
    std.debug.assert(totals.program.calls.total() == 2);
    std.debug.assert(totals.program.type_tests == 2);
    std.debug.assert(totals.dependencies.accesses.total() == 5);
    std.debug.assert(totals.combined().accesses.total() == 7);
    std.debug.assert(totals.combined().type_tests == 3);
}
