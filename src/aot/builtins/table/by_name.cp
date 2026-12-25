// Source: bun-v1.5.0 src/aot/builtins/table/by_name.rs | Eco: standalone

import ids from "./ids.cp";
import lookup from "./lookup.cp";

pub const BuiltinId = ids.BuiltinId;
pub const RuntimeModule = ids.RuntimeModule;

struct Found {
    test_runner_mod: RuntimeModule?,
    jest: BuiltinId?,
    plugin: BuiltinId?,
    path_resolvers: [2]BuiltinId?,
    expect: BuiltinId?,
}

let cached_found: Found? = null;

fn memberOfBun(name: []const u8): BuiltinId? {
    const found_name = lookup.find_name(name);
    if (found_name == null) return null;
    const m = lookup.own_member(.Bun, found_name.?);
    return if (m != null) lookup.canonical_id(m.?) else null;
}

fn exportOfRunner(runner: RuntimeModule?, name: []const u8): BuiltinId? {
    if (runner == null) return null;
    const found_name = lookup.find_name(name);
    if (found_name == null) return null;
    const exp = lookup.own_member(lookup.namespace_of(runner.?), found_name.?);
    return if (exp != null) lookup.canonical_id(exp.?) else null;
}

fn found(): *const Found {
    if (cached_found == null) {
        const runner = lookup.module_by_specifier("bun:test");
        cached_found = Found{
            test_runner_mod: runner,
            jest: memberOfBun("jest"),
            plugin: memberOfBun("plugin"),
            path_resolvers: [ memberOfBun("resolveSync"), memberOfBun("resolve") ],
            expect: exportOfRunner(runner, "expect"),
        };
    }
    return &cached_found.?;
}

pub fn test_runner(): RuntimeModule? { return found().test_runner_mod; }

pub fn is_test_runner(module: RuntimeModule): bool {
    if (runner := found().test_runner_mod) return module == runner;
    return false;
}

pub fn is_of_test_runner(id: BuiltinId): bool {
    if (mod := lookup.entry(lookup.root_of(id)).module) return is_test_runner(mod);
    return false;
}

pub fn returns_test_runner(id: BuiltinId): bool {
    if (j := found().jest) return lookup.canonical_id(id) == j;
    return false;
}

pub fn is_of_expect(id: BuiltinId): bool {
    const target = found().expect;
    if (target == null) return false;
    let holder: BuiltinId? = id;
    while (held := holder) {
        if (lookup.canonical_id(held) == target.?) return true;
        holder = lookup.entry(held).holder;
    }
    return false;
}

/// `Bun.resolveSync` or `Bun.resolve`
pub fn is_path_resolver(id: BuiltinId): bool {
    const canon = lookup.canonical_id(id);
    for (res of found().path_resolvers) {
        if (r := res) { if (r == canon) return true; }
    }
    return false;
}

pub fn is_plugin(id: BuiltinId): bool {
    if (p := found().plugin) return lookup.canonical_id(id) == p;
    return false;
}
