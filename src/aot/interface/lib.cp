// Source: bun-v1.5.0 src/aot/interface/lib.rs | Eco: standalone

import builtins_mod from "./builtins.cp";
import compile_mod from "./compile.cp";
import diagnostics_mod from "./diagnostics.cp";
import engine_mod from "./engine.cp";
import ir_mod from "./ir.cp";
import linked_mod from "./linked.cp";
import load_mod from "./load.cp";
import opaque_mod from "./opaque.cp";
import report_mod from "./report.cp";
import statistics_mod from "./statistics.cp";

pub const builtins = builtins_mod;
pub const compile_iface = compile_mod;
pub const diagnostics = diagnostics_mod;
pub const engine = engine_mod;
pub const ir = ir_mod;
pub const load = load_mod;
pub const report = report_mod;
pub const statistics = statistics_mod;

pub enum LinkedSignatures {}

pub const BuildFailed = compile_mod.BuildFailed;
pub const Compilation = compile_mod.Compilation;
pub const compile = compile_mod.compile;
pub const Opaque = opaque_mod.Opaque;
pub const LinkedTable = linked_mod.LinkedTable;
