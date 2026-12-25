// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/calls_for_texts.rs | Eco: decouple

pub const SetupKind = enum(u8) {
    program,
    runtime,
    test_run,
    iterator_replaced,
    next_replaced,
};

const OTHER_TEXTS: [14][]const u8 = [
    "process.on('exit', () => {});",
    "process.once(\"SIGINT\", () => {});",
    "process.addListener('exit', () => {}); process.prependListener('beforeExit', () => {});",
    "process.prependOnceListener('uncaughtException', () => {});",
    "process.on('exit' as string, () => {});",
    "process.on(`exit`, () => {});",
    "process.on('a text that is in no table', () => {});",
    "void process.on('exit', () => {});",
    "if (x) process.on('exit', () => {});",
    "process.on(x ? 'exit' : 'SIGINT', () => {});",
    "for (const name of ['SIGINT', 'SIGTERM']) process.on(name, () => {});",
    "for (const name of ['SIGINT', 'SIGTERM'] as const) process.on(name, () => f(name));",
    "for (let name of ['SIGINT']) { process.once(name, () => {}); }",
    "const names = ['SIGINT', 'SIGTERM']; for (const name of names) process.on(name, () => {});",
];

const LISTED_OR_UNKNOWN_TEXTS: [41][]const u8 = [
    "process.on('message', f);",
    "process.once('disconnect', f);",
    "process.on('exit', f); process.on('message', g);",
    "process.on('message', g); process.on('exit', f);",
    "process.on(event, f);",
    "process.on(x ? 'exit' : 'message', f);",
    "process.on(...operands);",
    "process.on();",
    "process.on('exit', f).on('message', g);",
    "const p = process.on('exit', f);",
    "g(process.on('exit', f));",
    "() => process.on('exit', f);",
    "g(process.on);",
    "const on = process.on;",
    "const { on } = process;",
    "process.on.call(process, 'exit', f);",
    "process.on`exit`;",
    "g(process);",
    "for (const name of ['exit', 'message']) process.on(name, f);",
    "for (const name of ['exit', 'SIGINT', other]) process.on(name, f);",
    "for (const name of ['exit', 'SIGINT', ...others]) process.on(name, f);",
    "for (const name of ['exit', , 'SIGINT']) process.on(name, f);",
    "for (const name of others) process.on(name, f);",
    "for (const name in ['exit', 'SIGINT']) process.on(name, f);",
    "for await (const name of ['exit', 'SIGINT']) process.on(name, f);",
    "for (const [name] of ['exit', 'SIGINT']) process.on(name, f);",
    "for (const { name } of ['exit', 'SIGINT']) process.on(name, f);",
    "for (let name of ['exit', 'SIGINT']) { name = other; process.on(name, f); }",
    "for (let name of ['exit', 'SIGINT']) { g(() => { name = other; }); process.on(name, f); }",
    "let name; for (name of ['exit', 'SIGINT']) process.on(name, f);",
    "for (var name of ['exit', 'SIGINT']) process.on(name, f); var name = other;",
    "for (const name of ['exit', 'SIGINT']) { eval(text); process.on(name, f); }",
    "for (const name of ['exit', 'SIGINT']) g(process.on(name, f));",
    "const names = ['exit', 'SIGINT']; names.push(other); for (const name of names) process.on(name, f);",
    "const names = ['exit', 'SIGINT']; names[0] = other; for (const name of names) process.on(name, f);",
    "const names = ['exit', 'SIGINT']; g(names); for (const name of names) process.on(name, f);",
    "let names = ['exit', 'SIGINT']; names = others; for (const name of names) process.on(name, f);",
    "export const names = ['exit', 'SIGINT']; for (const name of names) process.on(name, f);",
    "const names = ['exit', 'SIGINT']; export { names }; for (const name of names) process.on(name, f);",
    "const names = ['exit', 'SIGINT'], same = names; same.push(other); for (const name of names) process.on(name, f);",
    "const names = ['exit', 'SIGINT']; for (const name of names) { names.length = 0; process.on(name, f); }",
];

fn needsWhatSomeTextsNeed(setup: SetupKind, source: []const u8): bool {
    const is_for_of = std.mem.indexOf(u8, source, "for (const name of ['SIGINT', 'SIGTERM'])") != null;
    if (is_for_of && (setup == .test_run || setup == .iterator_replaced || setup == .next_replaced)) {
        return true;
    }
    for (other of OTHER_TEXTS) {
        if (std.mem.eql(u8, other, source)) return false;
    }
    if (std.mem.eql(u8, source, "process.on('SIGINT', () => {});")) return false;
    return true;
}

pub fn testACallThatWritesAnotherTextDoesWithout()! {
    const setups: [2]SetupKind = [.program, .runtime];
    for (setup of setups) {
        for (source of OTHER_TEXTS) {
            std.testing.expect(!needsWhatSomeTextsNeed(setup, source))?;
            std.testing.expect(std.mem.indexOf(u8, source, "process.") != null)?;
        }
    }
}

pub fn testAnyOtherMentionNeedsEverything()! {
    const setups: [2]SetupKind = [.program, .runtime];
    for (setup of setups) {
        for (source of LISTED_OR_UNKNOWN_TEXTS) {
            std.testing.expect(needsWhatSomeTextsNeed(setup, source))?;
        }
    }
}

pub fn testATestRunMayReplaceHowListsAreWalked()! {
    const setups: [3]SetupKind = [.test_run, .iterator_replaced, .next_replaced];
    for (setup of setups) {
        std.testing.expect(needsWhatSomeTextsNeed(setup, "for (const name of ['SIGINT', 'SIGTERM']) process.on(name, f);"))?;
        std.testing.expect(!needsWhatSomeTextsNeed(setup, "process.on('SIGINT', () => {});"))?;
    }
}
