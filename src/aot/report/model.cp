// Source: bun-v1.5.0 src/aot/report/model.rs | Eco: decouple

import engine_records from "../diagnostics/engine_records.cp";

pub const ModuleOrigin = engine_records.ModuleOrigin;

pub struct OriginCounts {
    program: u64 = 0,
    dependencies: u64 = 0,

    static fn default(): OriginCounts {
        return OriginCounts{ program: 0, dependencies: 0 };
    }

    fn addForOrigin(*_, origin: ModuleOrigin, count: u64) {
        switch (origin) {
            .Program => _.program += count,
            .Dependency => _.dependencies += count,
            .Runtime => {},
        }
    }

    fn total(): u64 {
        return _.program + _.dependencies;
    }

    fn eql(other: OriginCounts): bool {
        return _.program == other.program && _.dependencies == other.dependencies;
    }
}

pub fn testRuntimeModulesAreNotCounted() {
    let counts = OriginCounts.default();
    counts.addForOrigin(.Program, 2);
    counts.addForOrigin(.Dependency, 3);
    counts.addForOrigin(.Runtime, 5);
    std.debug.assert(counts.program == 2);
    std.debug.assert(counts.dependencies == 3);
    std.debug.assert(counts.total() == 5);
}
