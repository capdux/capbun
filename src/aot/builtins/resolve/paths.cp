// Source: bun-v1.5.0 src/aot/builtins/resolve/paths.rs | Eco: decouple

import module_cache from "./module_cache.cp";
import module_objects from "./module_objects.cp";
import resolver_mod from "./resolver.cp";
import imports_mod from "./imports.cp";
import runtime_dialect from "./runtime_dialect.cp";
import resolve_mod from "../resolve.cp";
import table from "../table.cp";
import names_mod from "../names.cp";

pub const ExprState = resolver_mod.ExprState;
pub const HolderKind = resolver_mod.HolderKind;
pub const ResolvedValue = resolver_mod.ResolvedValue;
pub const Resolver = resolver_mod.Resolver;
pub const BuiltinPath = resolve_mod.BuiltinPath;
pub const SourceDialect = resolve_mod.SourceDialect;
pub const BuiltinFlags = table.BuiltinFlags;
pub const BuiltinId = table.BuiltinId;
pub const BuiltinName = table.BuiltinName;
pub const IntrinsicPosition = table.IntrinsicPosition;
pub const MemberLookup = table.MemberLookup;
pub const Mutability = table.Mutability;
pub const Atom = names_mod.Atom;
pub const ExprId = resolve_mod.ExprId;
pub const ExprKind = resolve_mod.ExprKind;
pub const Flags = resolve_mod.Flags;
pub const MemberKey = resolve_mod.MemberKey;
pub const NodeData = resolve_mod.NodeData;
pub const PropKey = resolve_mod.PropKey;

fn is_erased_namespace(object: BuiltinId): bool {
    return object == .BunBundle;
}

fn member_holder(id: BuiltinId): BuiltinId {
    if (table.has_flag(id, BuiltinFlags.IS_GLOBAL_OBJECT)) return .GlobalThis;
    return id;
}

pub struct KeyName {
    name: BuiltinName,
    mutability: Mutability,
    has_side_effects: bool,
}

fn binary_search_u32(slice: []const u32, needle: u32): bool {
    let lo: usize = 0;
    let hi: usize = slice.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const val = slice[mid];
        if (val == needle) return true;
        if (val < needle) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return false;
}

pub fn path_of_member(
    r: *const Resolver,
    object: BuiltinId,
    holder_mutability: Mutability,
    found: BuiltinId,
): BuiltinPath? {
    if (!table.exists_on(found, r.input.platform)) return null;
    const location = table.entry(found);
    let mutability: Mutability = if (is_erased_namespace(object))
        holder_mutability
    else
        holder_mutability.min(location.mutability);
    const holder_mismatch = location.holder == null || location.holder.? != object;
    if (holder_mismatch || binary_search_u32(r.input.replaced, found.to_wire())) {
        mutability = mutability.min(.ConstantUnlessWritten);
    }
    return BuiltinPath{
        id: table.canonical_id(found),
        mutability: mutability,
    };
}

pub fn find_global(r: *const Resolver, name: Atom): BuiltinPath? {
    const bname = r.input.names.get(name);
    if (bname == null) {
        const text = r.input.atoms.bytes(name);
        for (helper of resolve_mod.HELPERS_OF_IMPORT_PHASES) {
            if (std.mem.eql(u8, helper.name, text)) {
                return BuiltinPath{ id: helper.id, mutability: .AlwaysLocked };
            }
        }
        return null;
    }
    const found = table.global(bname.?);
    if (found == null) return null;
    return path_of_member(r, .GlobalThis, .AlwaysLocked, found.?);
}

pub fn find_member(r: *const Resolver, holder: ResolvedValue, name: BuiltinName): BuiltinPath? {
    switch (holder.kind) {
        .ModuleNamespace => return imports_mod.find_export(r, holder.path.id, name),
        .Object => {},
    }
    const object = table.canonical_id(member_holder(holder.path.id));
    const found = switch (table.member(object, name)) {
        .Found f => f,
        .Unknown, .Absent => return null,
    };
    if (table.has_flag(found, BuiltinFlags.IS_DEFAULT_EXPORT)) return null;
    return path_of_member(r, object, holder.path.mutability, found);
}

pub fn find_holder_above_function_written_here(r: *const Resolver, written: ExprId): ResolvedValue? {
    if (!r.input.runs_tests) return null;
    const hir = r.input.hir;
    const fn_id = switch (hir.expr(hir.skip_type_assertions(written)).kind) {
        .Fn f => f,
        else => return null,
    };
    const flags = hir.func(fn_id).flags;
    const is_async = flags.contains(Flags.ASYNC);
    const is_gen = flags.contains(Flags.GENERATOR);
    const id: BuiltinId = if (!is_async && !is_gen)
        .FunctionPrototype
    else if (is_async && !is_gen)
        .AsyncFunctionPrototype
    else if (!is_async && is_gen)
        .GeneratorFunctionPrototype
    else
        .AsyncGeneratorFunctionPrototype;
    const holder = ResolvedValue.object(BuiltinPath{
        id: id,
        mutability: .ConstantUnlessWritten,
    });
    return holder.with_side_effects();
}

pub fn find_holder_that_proto_of_value_written_here_names(
    r: *const Resolver,
    written: ExprId,
): ResolvedValue? {
    if (!r.input.runs_tests) return null;
    const hir = r.input.hir;
    const properties = switch (hir.expr(hir.skip_type_assertions(written)).kind) {
        .Object props => props,
        else => return find_holder_above_function_written_here(r, written),
    };
    for (prop_id of properties) {
        switch (hir.prop(prop_id).key) {
            .Name name => {
                if (name.eql(resolve_mod.KNOWN_PROTO)) return null;
            },
            else => {},
        }
    }
    const holder = ResolvedValue.object(BuiltinPath{
        id: .ObjectPrototype,
        mutability: .ConstantUnlessWritten,
    });
    return holder.with_side_effects();
}

pub fn find_named_member(r: *const Resolver, holder: ResolvedValue, name: Atom): BuiltinPath? {
    const bname = r.input.names.get(name);
    if (bname == null) return null;
    return find_member(r, holder, bname.?);
}

pub fn resolve_global_path(r: *Resolver, path: []const Atom): ExprState {
    if (path.len == 0) return .Unresolved;
    const first_opt = find_global(r, path[0]);
    if (first_opt == null) return .Unresolved;
    let current = first_opt.?;
    r.mention(current.id);
    let i: usize = 1;
    while (i < path.len) : (i += 1) {
        const found_opt = find_named_member(r, ResolvedValue.object(current), path[i]);
        if (found_opt == null) return .Unresolved;
        const found = found_opt.?;
        r.mention(found.id);
        current = found;
    }
    return ExprState.of_path(current);
}

pub fn compute_free_name_state(r: *const Resolver, expr: ExprId, name: Atom): ExprState {
    const input = r.input;
    if (input.bound.dynamic_lookup_scope(NodeData{ Expr: expr }) != null) {
        if (path := find_global(r, name)) {
            return ExprState{ DynamicGlobal: ResolvedValue.object(path).predicted().path };
        }
        return .Unresolved;
    }
    if (input.dialect == .Runtime) {
        if (intr := runtime_dialect.find_runtime_free_name(r, expr, name)) {
            return ExprState{ Intrinsic: intr };
        }
    }
    return ExprState.of_path(find_global(r, name));
}

pub fn find_key_name(r: *const Resolver, key: MemberKey): KeyName? {
    return switch (key) {
        .Name name => blk: {
            const bname = r.input.names.get(name);
            if (bname == null) break :blk null;
            break :blk KeyName{
                name: bname.?,
                mutability: .AlwaysLocked,
                has_side_effects: false,
            };
        },
        .Computed computed => blk: {
            const sym_res = r.symbol_that_key_is(computed);
            if (sym_res == null) break :blk null;
            const res = sym_res.?;
            const k = if (r.input.runs_tests) res.key.predicted() else res.key;
            break :blk KeyName{
                name: table.name_of_symbol(res.symbol),
                mutability: k.path.mutability,
                has_side_effects: k.has_side_effects,
            };
        },
        .PrivateName => null,
    };
}

fn is_bun_of_test_file(r: *const Resolver, object: ExprId): bool {
    const input = r.input;
    const obj = input.hir.skip_type_assertions(object);
    return switch (input.hir.expr(obj).kind) {
        .Ident name => std.mem.eql(u8, input.atoms.bytes(name), resolve_mod.BUN_OF_TEST_FILE),
        else => false,
    };
}

pub fn compute_member_state(r: *const Resolver, expr: ExprId): ExprState {
    const input = r.input;
    const mk_opt = input.hir.member_key(expr);
    if (mk_opt == null) return .Unresolved;
    const object = mk_opt.?.object;
    const key = mk_opt.?.key;
    if (input.dialect == .Runtime) {
        switch (key) {
            .Name name => {
                if (intr := runtime_dialect.find_runtime_member(r, name)) {
                    return ExprState{ Intrinsic: intr };
                }
            },
            else => {},
        }
    }
    let held: ResolvedValue? = null;
    let known: ResolvedValue? = null;
    if (r.is_resolved(input.hir.skip_type_assertions(object))) {
        held = r.held_value_of(object);
        const val = r.value_of(object);
        known = if (val != null) val else held;
    }
    if (known == null) {
        switch (key) {
            .Name name => {
                if (name.eql(resolve_mod.KNOWN_PROTO)) {
                    if (above := find_holder_that_proto_of_value_written_here_names(r, object)) {
                        return ExprState{ Held: above };
                    }
                }
            },
            else => {},
        }
    }
    const above: ResolvedValue? = if (known != null) null else find_holder_above_function_written_here(r, object);
    let holder_opt = known;
    if (holder_opt == null) holder_opt = module_objects.find_made_require(r, object);
    if (holder_opt == null) holder_opt = above;
    if (holder_opt == null) {
        switch (key) {
            .Name name => {
                const cache_atom = input.names.atom_of(module_cache.name_of_module_cache());
                if (cache_atom != null && cache_atom.?.eql(name)) {
                    if (cache := module_objects.find_created_require_cache(r, object)) {
                        return ExprState{ Held: cache };
                    }
                }
            },
            else => {},
        }
        return .Unresolved;
    }
    let holder = holder_opt.?;
    if (listed := module_objects.find_listed_module(holder, key)) {
        return ExprState{ Held: listed };
    }
    if (input.dialect == .Runtime && holder.path.id == .GlobalThis) {
        switch (key) {
            .Name name => {
                if (intr := runtime_dialect.find_native(r, name, .Member)) {
                    return ExprState{ Intrinsic: intr };
                }
            },
            else => {},
        }
    }
    const mod_obj = module_objects.find_module_object_in(holder);
    const is_held = held != null || known == null || mod_obj != null;
    const has_side_effects = holder.has_side_effects;
    if (mod_obj != null) holder = mod_obj.?;
    const kn_opt = find_key_name(r, key);
    if (kn_opt == null) return .Unresolved;
    const kn = kn_opt.?;
    const path_opt = find_member(r, holder, kn.name);
    if (path_opt == null) return .Unresolved;
    const path = path_opt.?;
    if (table.canonical_id(path.id) == table.canonical_id(.BunJest) && is_bun_of_test_file(r, object)) {
        return ExprState.of_path(BuiltinPath{
            id: .CompilerHelpersAskRunOfTestFile,
            mutability: .AlwaysLocked,
        });
    }
    if (above != null && table.has_flag(path.id, BuiltinFlags.IS_OWN_PROPERTY_OF_INSTANCES)) {
        return .Unresolved;
    }
    let member = ResolvedValue.object(BuiltinPath{
        id: path.id,
        mutability: path.mutability.min(kn.mutability),
    });
    if (has_side_effects || kn.has_side_effects) {
        member = member.with_side_effects();
    }
    if (is_held) return ExprState{ Held: member };
    return ExprState{ Builtin: member };
}
