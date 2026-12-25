// Source: bun-v1.5.0 src/aot/builtins/lib.rs | Eco: standalone

pub import builtins from "./mod.cp";
import generated from "./generated.cp";
import type_constants from "../ir/type_constants.cp";
import ir_mod from "../ir/mod.cp";

pub const entries = generated.entries;
pub const enums = generated.enums;
pub const tc = type_constants;

pub struct ir_generated {
    static const entries_mod = generated.entries;
    static const enums_mod = generated.enums;
}

pub struct ir {
    static const generated_mod = ir_generated;
    static const ContentsSlot = ir_mod.ContentsSlot;
    static const Opcode = ir_mod.Opcode;
    static const WellKnownSymbol = ir_mod.WellKnownSymbol;
}
