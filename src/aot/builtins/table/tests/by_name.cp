// Source: bun-v1.5.0 src/aot/builtins/table/tests/by_name.rs | Eco: decouple

import by_name from "../by_name.cp";
import ids from "../ids.cp";
import lookup from "../lookup.cp";

pub const BuiltinId = ids.BuiltinId;
pub const RuntimeModule = ids.RuntimeModule;

pub fn testRunnerAndPluginAreFoundUnderTheirNames()! {
    std.testing.expectEqual(@as(RuntimeModule?, .BunTest), by_name.test_runner())?;
    for (module of ids.ALL_MODULES) {
        std.testing.expectEqual(module == .BunTest, by_name.is_test_runner(module))?;
    }
    const jest_canon = lookup.canonical_id(.BunJest);
    const plugin_canon = lookup.canonical_id(.BunPlugin);
    for (id of ids.ALL_BUILTINS) {
        const canonical = lookup.canonical_id(id);
        std.testing.expectEqual(canonical == jest_canon, by_name.returns_test_runner(id))?;
        std.testing.expectEqual(canonical == plugin_canon, by_name.is_plugin(id))?;
        const root_mod = lookup.entry(lookup.root_of(id)).module;
        let is_below_runner = false;
        if (mod := root_mod) { is_below_runner = mod == .BunTest; }
        std.testing.expectEqual(is_below_runner, by_name.is_of_test_runner(id))?;
    }
    std.testing.expect(by_name.is_of_expect(.Expect) && by_name.is_of_expect(.ExpectAny))?;
    std.testing.expect(!by_name.is_of_expect(.BunTestSpyOn) && !by_name.is_of_expect(.Bun))?;
    std.testing.expect(by_name.is_of_test_runner(.BunTestSpyOn))?;
    std.testing.expect(!by_name.is_of_test_runner(.Bun))?;
}
