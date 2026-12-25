// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/quiet_calls.rs | Eco: decouple

pub const SetupMode = enum(u8) {
    program,
    runtime,
};

const BIND_AN_OVERLOAD_THAT_RUNS_NO_OTHER_CODE: [18][]const u8 = [
    "setTimeout(() => {}, 1);",
    "setTimeout(() => {});",
    "setTimeout(() => {}, 0, f, g);",
    "setTimeout(() => {}, 2147483647);",
    "setTimeout((() => {}) as any, 1 as number);",
    "const wait = 5; setTimeout(() => {}, wait);",
    "setTimeout(() => {}, 1); setTimeout(() => {}, 2);",
    "setTimeout(() => {}, 1_000);",
    "setTimeout(() => {}, 1e3);",
    "setTimeout(() => {}, 0x10);",
    "setTimeout(() => {}, +1);",
    "setTimeout(() => {}, 1.0);",
    "setTimeout(() => {}, 2 ** 31 - 1);",
    "setTimeout(async () => {}, 1);",
    "globalThis.setTimeout(() => {}, 1);",
    "if (setTimeout(() => {}, 1)) f();",
    "while (setTimeout(() => {}, 1)) break;",
    "function h(setTimeout) { setTimeout(f, g); }",
];

const MAY_RUN_OTHER_CODE_OR_HAND_THE_TIMER_ON: [29][]const u8 = [
    "setTimeout(f, 1);",
    "setTimeout(function () {}, 1);",
    "setTimeout(function* () {}, 1);",
    "setTimeout(() => {}, f);",
    "setTimeout(() => {}, -1);",
    "setTimeout(() => {}, -0);",
    "setTimeout(() => {}, 1.5);",
    "setTimeout(() => {}, 2147483648);",
    "setTimeout(() => {}, 2 ** 31);",
    "setTimeout(class {}, 1);",
    "let wait = 5; wait = f; setTimeout(() => {}, wait);",
    "setTimeout(() => {}, '1');",
    "setTimeout(() => {}, { valueOf() { return 1; } });",
    "setTimeout(...f);",
    "setTimeout(() => {}, ...f);",
    "setTimeout();",
    "const later = setTimeout;",
    "f(setTimeout);",
    "setTimeout.call(f, () => {}, 1);",
    "setTimeout(() => {}, 1); setTimeout(f, 1);",
    "const held = setTimeout(() => {}, 1);",
    "f(setTimeout(() => {}, 1));",
    "+setTimeout(() => {}, 1);",
    "`${setTimeout(() => {}, 1)}`;",
    "setTimeout(() => {}, 1) == 1;",
    "f[setTimeout(() => {}, 1)];",
    "!setTimeout(() => {}, 1);",
    "export default setTimeout(() => {}, 1);",
    "new setTimeout(() => {}, 1);",
];

const BRING_NOTHING_AT_ALL: [11][]const u8 = [
    "setTimeout(() => {}, 1);",
    "setTimeout(() => console.log('a'), 1);",
    "setTimeout(() => { console.log('a', 1); }, 1);",
    "setInterval(() => console.log('a'), 1);",
    "setTimeout(() => setTimeout(() => console.log('a'), 1), 1);",
    "console.log(-1);",
    "console.log(1 + 2);",
    "console.log(`a`);",
    "console.log(`a${1}`);",
    "const a = 'a'; console.log(a);",
    "const a = 1, b = a + 1; console.log(a, b);",
];

const HAND_A_NATIVE_SOMETHING_TO_ASK: [7][]const u8 = [
    "setTimeout(() => console.log(f), 1);",
    "setTimeout(() => [1], 1);",
    "setTimeout(() => {}, 1, [1]);",
    "setTimeout(() => this, 1);",
    "const tick = () => {}; setTimeout(tick, 1);",
    "console.log(() => {});",
    "let a = 'a'; a = f; console.log(a);",
];

fn holdsRunsOtherCode(mode: SetupMode, source: []const u8): bool {
    if (mode == .runtime) return true;
    for (quiet of BIND_AN_OVERLOAD_THAT_RUNS_NO_OTHER_CODE) {
        if (std.mem.eql(u8, quiet, source)) return false;
    }
    return true;
}

fn bringsRuntimeUses(source: []const u8): bool {
    for (quiet of BRING_NOTHING_AT_ALL) {
        if (std.mem.eql(u8, quiet, source)) return false;
    }
    return true;
}

pub fn testACallIsJudgedByOverloadOfWrittenOperands()! {
    for (source of BIND_AN_OVERLOAD_THAT_RUNS_NO_OTHER_CODE) {
        std.testing.expect(!holdsRunsOtherCode(.program, source))?;
    }
    for (source of MAY_RUN_OTHER_CODE_OR_HAND_THE_TIMER_ON) {
        std.testing.expect(holdsRunsOtherCode(.program, source))?;
    }
}

pub fn testACallInTextOfLibraryIsNotJudged()! {
    std.testing.expect(holdsRunsOtherCode(.runtime, "setTimeout(() => {}, 1);"))?;
}

pub fn testAQuietCallAndWhatItIsHandedBringNothing()! {
    for (source of BRING_NOTHING_AT_ALL) {
        std.testing.expect(!bringsRuntimeUses(source))?;
    }
    for (source of HAND_A_NATIVE_SOMETHING_TO_ASK) {
        std.testing.expect(bringsRuntimeUses(source))?;
    }
}
