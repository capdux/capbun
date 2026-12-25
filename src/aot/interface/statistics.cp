// Source: bun-v1.5.0 src/aot/interface/statistics.rs | Eco: standalone

import limit_values_mod from "../statistics/limit_values.cp";
import gen from "./generated.cp";
import opaque_mod from "./opaque.cp";
import linked from "./linked.cp";

pub const limit_values = limit_values_mod;
pub const HOST_ARCHITECTURE = limit_values_mod.HOST_ARCHITECTURE;
pub const LimitValues = limit_values_mod.LimitValues;
pub const limitOfQueries = limit_values_mod.limitOfQueries;

pub const Architecture = gen.Architecture;
pub const LimitId = gen.LimitId;
pub const Stage = gen.Stage;
pub const StatisticId = gen.StatisticId;
pub const log_part_outside_stages = linked.bun_aot_log_part_outside_stages;
pub const log_time_outside_stages = linked.bun_aot_log_time_outside_stages;

pub struct Statistics {
    inner: opaque_mod.Opaque,

    static fn default(): Statistics {
        return Statistics{ inner: linked.bun_aot_new_statistics() };
    }

    fn get(id: StatisticId): u64 {
        return linked.bun_aot_statistic(_.inner, id);
    }
}
