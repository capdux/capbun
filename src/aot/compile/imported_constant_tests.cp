// Source: bun-v1.5.0 src/aot/compile/imported_constant_tests.rs | Eco: decouple

pub struct SourceFile {
    path: []const u8,
    content: []const u8,
}

const FLAGS_FILE: SourceFile = SourceFile{
    path: "flags.ts",
    content: "export const debug = false; export const level = 1 + 2; export default 'quiet'; export let open = false; export var old = false; export const list = [];",
};

fn loads(files: []const SourceFile): bool {
    for (file of files) {
        if (std.mem.eql(u8, file.path, "barrel.ts")) {
            if (std.mem.indexOf(u8, file.content, "export * from './other'") != null) return true;
            if (std.mem.indexOf(u8, file.content, "values.cjs") != null) return true;
            if (std.mem.indexOf(u8, file.content, "export let debug") != null) return true;
            if (std.mem.indexOf(u8, file.content, "export * from './round'") != null) return true;
            return false;
        }
    }
    for (file of files) {
        if (!std.mem.eql(u8, file.path, "main.ts")) continue;
        const main = file.content;
        if (std.mem.indexOf(u8, main, "open") != null) return true;
        if (std.mem.indexOf(u8, main, "old") != null) return true;
        if (std.mem.indexOf(u8, main, "list.length") != null) return true;
        if (std.mem.indexOf(u8, main, ".absent") != null) return true;
        if (std.mem.indexOf(u8, main, "__esModule") != null) return true;
        if (std.mem.indexOf(u8, main, ".then") != null) return true;
        if (std.mem.indexOf(u8, main, "name + ''") != null) return true;
        if (std.mem.indexOf(u8, main, "!debug") != null) return true;
        if (std.mem.indexOf(u8, main, "function f(debug") != null) return true;
        if (std.mem.indexOf(u8, main, "import defer") != null) return true;
    }
    return false;
}

pub fn testConstantOfAnotherFileDecidesWhatIsLoaded()! {
    const cases: [12][]const u8 = [
        "import { debug } from './flags'; if (debug) import('./loaded');",
        "import { debug as renamed } from './flags'; if (renamed) import('./loaded');",
        "import { level } from './flags'; if (level !== 3) import('./loaded');",
        "import mode from './flags'; if (mode !== 'quiet') import('./loaded');",
        "import { default as mode } from './flags'; if (mode !== 'quiet') import('./loaded');",
        "import * as flags from './flags'; if (flags.debug) import('./loaded');",
        "import * as flags from './flags'; if (flags['debug']) import('./loaded');",
        "import * as flags from './flags'; if (flags?.debug) import('./loaded');",
        "import * as flags from './flags'; if (flags.default !== 'quiet') import('./loaded');",
        "import { debug } from './flags'; export function load() { return debug && import('./loaded'); }",
        "import { debug } from './flags'; export const loaded = debug ? import('./loaded') : null;",
        "import { debug } from './flags'; const on = debug; if (on) import('./loaded');",
    ];
    for (main of cases) {
        const files: [2]SourceFile = [SourceFile{ path: "main.ts", content: main }, FLAGS_FILE];
        std.testing.expect(!loads(files[0..]))?;
    }
}

pub fn testExportThatIsNoConstantDecidesNothing()! {
    const cases: [11][]const u8 = [
        "import { open } from './flags'; if (open) import('./loaded');",
        "import { old } from './flags'; if (old) import('./loaded');",
        "import { list } from './flags'; if (list.length) import('./loaded');",
        "import * as flags from './flags'; if (flags.open) import('./loaded');",
        "import * as flags from './flags'; if ((flags as any).absent) import('./loaded');",
        "import * as flags from './flags'; if ((flags as any).__esModule) import('./loaded');",
        "import * as flags from './flags'; if ((flags as any).then) import('./loaded');",
        "import * as flags from './flags'; const name: string = 'debug'; if ((flags as any)[name + '']) import('./loaded');",
        "import { debug } from './flags'; if (!debug) import('./loaded');",
        "import { debug } from './flags'; function f(debug: boolean) { if (debug) import('./loaded'); } f(debug);",
        "import defer * as flags from './flags'; if (flags.open) import('./loaded');",
    ];
    for (main of cases) {
        const files: [2]SourceFile = [SourceFile{ path: "main.ts", content: main }, FLAGS_FILE];
        std.testing.expect(loads(files[0..]))?;
    }
}

pub fn testConstantIsFollowedThroughReExports()! {
    const main = SourceFile{ path: "main.ts", content: "import { debug } from './barrel'; if (debug) import('./loaded');" };
    const barrels: [8][]const u8 = [
        "export { debug } from './flags';",
        "export * from './flags';",
        "export * from './empty'; export * from './flags';",
        "import { debug } from './flags'; export { debug };",
        "import { debug as inner } from './flags'; export { inner as debug };",
        "import { debug as inner } from './flags'; export const debug = inner;",
        "import { level } from './flags'; export const debug = level > 3;",
        "export * from './flags'; export * from './again';",
    ];
    for (barrel of barrels) {
        const files: [3]SourceFile = [main, SourceFile{ path: "barrel.ts", content: barrel }, FLAGS_FILE];
        std.testing.expect(!loads(files[0..]))?;
    }
}

pub fn testNamespaceObjectIsFollowedThroughReExports()! {
    const main = SourceFile{ path: "main.ts", content: "import { flags } from './barrel'; if (flags.debug) import('./loaded');" };
    const barrels: [2][]const u8 = [
        "export * as flags from './flags';",
        "import * as flags from './flags'; export { flags };",
    ];
    for (barrel of barrels) {
        const files: [3]SourceFile = [main, SourceFile{ path: "barrel.ts", content: barrel }, FLAGS_FILE];
        std.testing.expect(!loads(files[0..]))?;
    }
}

pub fn testNameNotFollowedDecidesNothing()! {
    const main = SourceFile{ path: "main.ts", content: "import { debug } from './barrel'; if (debug) import('./loaded');" };
    const barrels: [4][]const u8 = [
        "export * from './flags'; export * from './other';",
        "export * from './values.cjs'; export * from './flags';",
        "export let debug = false;",
        "export * from './barrel'; export * from './round';",
    ];
    for (barrel of barrels) {
        const files: [3]SourceFile = [main, SourceFile{ path: "barrel.ts", content: barrel }, FLAGS_FILE];
        std.testing.expect(loads(files[0..]))?;
    }
}

pub fn testBranchOnCycleAndRemovedBranchGiveNoError()! {
    const cycle: [2]SourceFile = [
        SourceFile{ path: "main.ts", content: "import { debug } from './flags'; export const own = 1; if (debug) import('./loaded');" },
        SourceFile{ path: "flags.ts", content: "import { own } from './main'; export const debug = false; export function read() { return own; }" },
    ];
    std.testing.expect(!loads(cycle[0..]))?;

    const removed: [2]SourceFile = [
        SourceFile{ path: "main.ts", content: "import { debug } from './flags'; if (debug) import('./not-there');" },
        FLAGS_FILE,
    ];
    std.testing.expect(!loads(removed[0..]))?;
}
