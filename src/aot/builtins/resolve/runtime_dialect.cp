// Source: bun-v1.5.0 src/aot/builtins/resolve/runtime_dialect.rs | Eco: decouple

import resolver_mod from "./resolver.cp";
import resolve_mod from "../resolve.cp";
import intrinsics from "../intrinsics.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const ExprState = resolver_mod.ExprState;
pub const Resolver = resolver_mod.Resolver;
pub const Intrinsic = table.Intrinsic;
pub const IntrinsicPosition = table.IntrinsicPosition;
pub const Atom = names_mod.Atom;
pub const ExprId = resolve_mod.ExprId;

pub struct NativeEntry { id: table.BuiltinId, is_also_member: bool }
pub struct NativeSpec { name: []const u8, is_also_member: bool }

let natives_initialized: bool = false;
let natives_entries: std.array_list.Managed(NativeEntry)? = null;

pub fn set_natives(allocator: std.mem.Allocator, specs: []const NativeSpec)! {
    if (natives_initialized) return;
    let list = std.array_list.Managed(NativeEntry).init(allocator);
    errdefer list.deinit();
    for (spec of specs) {
        if (name_id := table.find_name(spec.name)) {
            if (global_id := table.global(name_id)) {
                list.append(NativeEntry{ id: global_id, is_also_member: spec.is_also_member })?;
            }
        }
    }
    natives_entries = list;
    natives_initialized = true;
}

fn is_callee_of(r: *const Resolver, expr: ExprId, parent: ExprId): bool {
    const hir = r.input.hir;
    return switch (hir.expr(parent).kind) { .Call call => hir.call(call).callee.eql(expr), else => false };
}

pub fn find_runtime_free_name(r: *const Resolver, expr: ExprId, name: Atom): Intrinsic? {
    const input = r.input;
    const is_call_pos = switch (input.bound.parent_of_expr(expr)) {
        .Expr call => is_callee_of(r, expr, call),
        else => false,
    };
    const position: IntrinsicPosition = if (is_call_pos) .Call else .Value;
    if (intr := intrinsics.find_intrinsic(input.names, name, position)) return intr;
    if (bname := input.names.get(name)) { if (pref := table.prefixed_global(bname)) return pref; }
    return find_native(r, name, position);
}

pub fn find_native(r: *const Resolver, name: Atom, position: IntrinsicPosition): Intrinsic? {
    const bname = r.input.names.get(name);
    if (bname == null) return null;
    const global_id = table.global(bname.?);
    if (global_id == null || natives_entries == null) return null;
    let found_also_member: bool? = null;
    for (entry of natives_entries.?.items) {
        if (entry.id == global_id.?) { found_also_member = entry.is_also_member; break; }
    }
    if (found_also_member == null) return null;
    const is_one_object = table.entry(global_id.?).mutability != .ChangesOnItsOwn;
    if (is_one_object && (found_also_member.? || position != .Member)) {
        return Intrinsic{ Builtin: table.canonical_id(global_id.?) };
    }
    return null;
}

pub fn find_runtime_member(r: *const Resolver, name: Atom): Intrinsic? {
    const names = r.input.names;
    if (sym := intrinsics.find_symbol_key(names, name)) return Intrinsic{ SymbolKey: sym };
    return intrinsics.find_intrinsic(names, name, .Member);
}

fn literal_name(r: *const Resolver, argument: ExprId?): table.BuiltinName? {
    if (argument == null) return null;
    return switch (r.input.hir.expr(argument.?).kind) { .String text => r.input.names.get(text), else => null };
}

pub fn compute_native_call_state(r: *const Resolver, expr: ExprId): ExprState {
    const input = r.input;
    const call_id = switch (input.hir.expr(expr).kind) { .Call c => c, else => return .Unresolved };
    const call = input.hir.call(call_id);
    const callee_name = switch (input.hir.expr(call.callee).kind) { .Ident name => name, else => return .Unresolved };
    if (!input.bound.binding(call.callee).is_free()) return .Unresolved;
    const kind_opt = intrinsics.find_native_call_kind(input.names, callee_name);
    if (kind_opt == null) return .Unresolved;
    const args = input.hir.ids(call.args);
    const file_name = literal_name(r, if (args.len > 0) args[0] else null);
    const sym_name = literal_name(r, if (args.len > 1) args[1] else null);
    if (file_name != null && sym_name != null) {
        if (binding := table.native_binding(kind_opt.?, file_name.?, sym_name.?)) return ExprState{ Intrinsic: binding };
    }
    std.debug.assert(false);
    return .Unresolved;
}
