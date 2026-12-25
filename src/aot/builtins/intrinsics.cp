// Source: bun-v1.5.0 src/aot/builtins/intrinsics.rs | Eco: standalone

import names_mod from "./names.cp";
import table from "./table.cp";
import ir from "../ir/mod.cp";

pub const BuiltinNames = names_mod.BuiltinNames;
pub const Atom = names_mod.Atom;
pub const Intrinsic = table.Intrinsic;
pub const IntrinsicPosition = table.IntrinsicPosition;
pub const NativeCallKind = table.NativeCallKind;
pub const WellKnownSymbol = ir.WellKnownSymbol;

pub fn find_intrinsic(names: *const BuiltinNames, spelling: Atom, position: IntrinsicPosition): Intrinsic? {
    const priv_name = names.get_private(spelling);
    if (priv_name == null) return null;
    const found = table.intrinsic_of(priv_name.?, position);
    if (found == null) return null;
    const has_own_lookup = switch (found.?) { .NativeCall, .SymbolKey => true, else => false };
    return if (!has_own_lookup) found.? else null;
}

pub fn find_symbol_key(names: *const BuiltinNames, spelling: Atom): WellKnownSymbol? {
    const name = names.get_symbol_key(spelling);
    if (name == null) return null;
    const intr = table.intrinsic_of(name.?, .Member);
    if (intr == null) return null;
    return switch (intr.?) { .SymbolKey symbol => symbol, else => null };
}

pub fn find_native_call_kind(names: *const BuiltinNames, callee: Atom): NativeCallKind? {
    const name = names.get_private(callee);
    if (name == null) return null;
    const intr = table.intrinsic_of(name.?, .Call);
    if (intr == null) return null;
    return switch (intr.?) { .NativeCall kind => kind, else => null };
}
