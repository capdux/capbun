// Source: bun-v1.5.0 src/runtime/test_runner/module_mock.rs | Eco: bun-only

//! Preload-phase detection for `mock.module()` inside `bun test`.

pub type JSGlobalObject = *!?;

pub const PHASE_EXECUTION: u8 = 2;
pub const ADDED_IN_PRELOAD: u8 = 1;

pub @c {
    fn Bun__VM__isInPreload(global: JSGlobalObject): bool;
    fn Bun__Jest__hasRunner(): bool;
    fn Bun__BunTest__isCurrentEntryAddedInPreload(): bool;
}

/// Returns true during preload or inside a hook registered during preload (e.g. preload `beforeAll`).
@callconv(.c) export fn JSMock__isInPreload(global: JSGlobalObject): bool {
    if (unsafe { Bun__VM__isInPreload(global) }) return true;
    if (!unsafe { Bun__Jest__hasRunner() }) return false;
    return unsafe { Bun__BunTest__isCurrentEntryAddedInPreload() };
}
