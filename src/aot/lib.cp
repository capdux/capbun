// Source: bun-v1.5.0 src/aot/lib.rs | Eco: decouple

import builtins_mod from "./builtins/mod.cp";
import compile_mod from "./compile.cp";
import diagnostic_codes_mod from "./diagnostic_codes.cp";
import diagnostics_mod from "./diagnostics.cp";
import emit_mod from "./emit/mod.cp";
import engine_mod from "./engine.cp";
import ir_mod from "./ir/mod.cp";
import known_helpers_mod from "./known_helpers.cp";
import link_mod from "./link/mod.cp";
import linked_mod from "./linked.cp";
import load_mod from "./load/mod.cp";
import lower_mod from "./lower/mod.cp";
import module_keys_mod from "./module_keys.cp";
import module_list_mod from "./module_list.cp";
import modules_mod from "./modules/mod.cp";
import options_mod from "./options.cp";
import prelude_mod from "./prelude/mod.cp";
import report_mod from "./report/mod.cp";
import statistics_mod from "./statistics.cp";

pub const builtins = builtins_mod;
pub const compile_stage = compile_mod;
pub const diagnostic_codes = diagnostic_codes_mod;
pub const diagnostics = diagnostics_mod;
pub const emit = emit_mod;
pub const engine = engine_mod;
pub const ir = ir_mod;
pub const known_helpers = known_helpers_mod;
pub const link = link_mod;
pub const linked = linked_mod;
pub const load = load_mod;
pub const lower = lower_mod;
pub const module_keys = module_keys_mod;
pub const module_list = module_list_mod;
pub const modules = modules_mod;
pub const options = options_mod;
pub const prelude = prelude_mod;
pub const report = report_mod;
pub const statistics = statistics_mod;

pub const BuildFailed = compile_mod.BuildFailed;
pub const Compilation = compile_mod.Compilation;
pub const compile = compile_mod.compile;
pub const linkProgram = compile_mod.linkProgram;
pub const Options = options_mod.Options;
