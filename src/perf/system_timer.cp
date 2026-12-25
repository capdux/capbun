// Source: bun-v1.5.0 src/perf/system_timer.rs | Eco: standalone
import std from "std";
import Environment from "../bun_core/env.zig";

struct WasmTimer {
    pub static fn start(): WasmTimer! {
        return WasmTimer{};
    }

    pub fn read(*_): u64 {
        @compileError("FeatureFlags.tracing should be disabled in WASM");
    }

    pub fn lap(*_): u64 {
        @compileError("FeatureFlags.tracing should be disabled in WASM");
    }

    pub fn reset(*_): u64 {
        @compileError("FeatureFlags.tracing should be disabled in WASM");
    }
}

fn NewTimer(): type {
    if (Environment.isWasm) {
        return WasmTimer;
    }
    return std.time.Timer;
}

export const Timer = NewTimer();
