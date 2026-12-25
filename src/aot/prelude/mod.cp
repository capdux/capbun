// Source: bun-v1.5.0 src/aot/prelude/mod.rs | Eco: standalone

pub type PreludeLoaderFn = *const fn (): []const u8;

pub struct PreludeFile {
    name: string,
    load: PreludeLoaderFn,
}

fn emptyPrelude(): []const u8 { return ""; }

pub const FILES: [8]PreludeFile = [
    PreludeFile{ name: "array-search.ts", load: &emptyPrelude },
    PreludeFile{ name: "array-sort.ts", load: &emptyPrelude },
    PreludeFile{ name: "decorators.ts", load: &emptyPrelude },
    PreludeFile{ name: "import-phases.ts", load: &emptyPrelude },
    PreludeFile{ name: "iterator-consumers.ts", load: &emptyPrelude },
    PreludeFile{ name: "rejected-imports.ts", load: &emptyPrelude },
    PreludeFile{ name: "test-files.ts", load: &emptyPrelude },
    PreludeFile{ name: "written-lists.ts", load: &emptyPrelude },
];
