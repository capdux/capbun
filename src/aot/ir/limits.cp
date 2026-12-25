// Source: bun-v1.5.0 src/aot/ir/limits.rs | Eco: standalone
import gen from "./generated.cp";

pub fn limitValue(limit: gen.LimitId, architecture: gen.Architecture): u64 {
    return switch (architecture) {
        .ARM64 => limit.value(.ARM64),
        .X86_64 => limit.value(.X86_64),
    };
}
