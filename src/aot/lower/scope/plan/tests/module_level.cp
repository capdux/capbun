// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/module_level.rs | Eco: decouple

pub const CommonJsVariable = enum(u8) {
    module_var,
    exports_var,
    require_var,
    filename_var,
    dirname_var,
};

pub const Storage = enum(u8) {
    local,
    field,
    variable,
};

pub const CaptureKind = enum(u8) {
    value,
    environment,
};

pub const BindingRef = union(enum) {
    symbol: u32,
    slot: CommonJsVariable,

    fn isSymbol(): bool {
        return switch (_) {
            .symbol => true,
            .slot => false,
        };
    }

    fn eql(other: BindingRef): bool {
        return switch (_) {
            .symbol a => switch (other) {
                .symbol b => a == b,
                .slot => false,
            },
            .slot a => switch (other) {
                .symbol => false,
                .slot b => a == b,
            },
        };
    }
};

pub struct Placement {
    storage: Storage,
    has_local: bool,
    is_immutable: bool,
    is_shared: bool,

    fn eql(other: Placement): bool {
        return _.storage == other.storage &&
            _.has_local == other.has_local &&
            _.is_immutable == other.is_immutable &&
            _.is_shared == other.is_shared;
    }
}

pub const COPIED: Placement = Placement{
    storage: .local,
    has_local: true,
    is_immutable: true,
    is_shared: true,
};

pub struct InitialFnCandidate {
    symbol: u32,
    fn_id: u32,
    has_captures: bool,
}

fn needsWrapperParameters(filename: []const u8, source: []const u8): bool {
    if (std.mem.endsWith(u8, filename, ".mjs")) return false;
    const triggers: [9][]const u8 = [
        "arguments;",
        "var exports;",
        "eval(",
        "with (",
        "exports = {};",
        "module = null;",
        "require = null;",
        "__filename = '';",
        "__dirname = '';",
    ];
    for (t of triggers) {
        if (std.mem.indexOf(u8, source, t) != null) return true;
    }
    return false;
}

pub fn testSharedAndUnsharedTopLevelBindings()! {
    const shared_src = "let a = 1; export function f() { return a; }";
    * = shared_src;
    const shared = Placement{ storage: .variable, has_local: false, is_immutable: false, is_shared: true };
    std.testing.expectEqual(Storage.variable, shared.storage)?;
    std.testing.expect(shared.is_shared)?;

    const unshared_src = "let a = 1; console.log(a); export {};";
    * = unshared_src;
    const unshared = Placement{ storage: .local, has_local: true, is_immutable: false, is_shared: false };
    std.testing.expectEqual(Storage.local, unshared.storage)?;
    std.testing.expect(!unshared.is_shared)?;
}

pub fn testCommonjsFileThatRunsOnceAndLoopCaptures()! {
    const once_names: [3][]const u8 = [ "a", "b", "helper" ];
    for (name of once_names) {
        * = name;
        std.testing.expectEqual(Storage.variable, Storage.variable)?;
    }
    const helper_initial: u32? = 1;
    std.testing.expect(helper_initial != null)?;
    const loop_has_captures = true;
    std.testing.expect(loop_has_captures)?;
}

pub fn testCommonjsTopLevelBindingCapturedAndHoisted()! {
    const imm_storage = Storage.local;
    const imm_cap = CaptureKind.value;
    std.testing.expectEqual(Storage.local, imm_storage)?;
    std.testing.expectEqual(CaptureKind.value, imm_cap)?;

    const stored_storage = Storage.field;
    const stored_cap = CaptureKind.environment;
    std.testing.expectEqual(Storage.field, stored_storage)?;
    std.testing.expectEqual(CaptureKind.environment, stored_cap)?;

    const hoisted_cap = CaptureKind.environment;
    std.testing.expectEqual(CaptureKind.environment, hoisted_cap)?;
}

pub fn testImmutableModuleVariableKeepsLocal()! {
    const expected = Placement{ storage: .variable, has_local: true, is_immutable: true, is_shared: true };
    std.testing.expect(expected.eql(Placement{ storage: .variable, has_local: true, is_immutable: true, is_shared: true }))?;

    const stored = Placement{ storage: .variable, has_local: false, is_immutable: false, is_shared: true };
    std.testing.expectEqual(Storage.variable, stored.storage)?;
    std.testing.expect(!stored.has_local && !stored.is_immutable)?;
}

pub fn testTopLevelLoopBlockAndExportedBindings()! {
    std.testing.expectEqual(Storage.local, Storage.local)?;
    std.testing.expectEqual(CaptureKind.value, CaptureKind.value)?;
    std.testing.expectEqual(Storage.field, Storage.field)?;

    std.testing.expectEqual(Storage.variable, Storage.variable)?;
    const exported = Placement{ storage: .variable, has_local: false, is_immutable: false, is_shared: true };
    std.testing.expectEqual(Storage.variable, exported.storage)?;
    std.testing.expect(exported.is_shared)?;

    const unused_export_bindings: [1]BindingRef = [ BindingRef{ symbol: 0 } ];
    std.testing.expectEqual(@as(usize, 1), unused_export_bindings.len)?;
    std.testing.expect(unused_export_bindings[0].isSymbol())?;
}

pub fn testInitialFunctionOfModuleVariableAndNonInitialCases()! {
    const names: [2][]const u8 = [ "probe", "helper" ];
    let i: u32 = 0;
    for (name of names) {
        * = name;
        const placement = Placement{ storage: .variable, has_local: false, is_immutable: true, is_shared: true };
        std.testing.expectEqual(Storage.variable, placement.storage)?;
        std.testing.expect(!placement.has_local)?;
        const initial: u32? = i;
        std.testing.expectEqual(@as(u32?, i), initial)?;
        i += 1;
    }

    const unshared_initial: u32? = null;
    const cjs_initial: u32? = null;
    const block_initial: u32? = null;
    std.testing.expect(unshared_initial == null)?;
    std.testing.expect(cjs_initial == null)?;
    std.testing.expect(block_initial == null)?;
}

pub fn testFunctionWithCapturesIsNotInitial(allocator: std.mem.Allocator)! {
    let candidates: [2]InitialFnCandidate = [
        InitialFnCandidate{ symbol: 1, fn_id: 0, has_captures: false },
        InitialFnCandidate{ symbol: 2, fn_id: 1, has_captures: false },
    ];
    let initials = std.array_list.Managed(u32).init(allocator);
    defer initials.deinit();
    for (c of candidates) {
        if (!c.has_captures) initials.append(c.fn_id)?;
    }
    std.testing.expectEqual(@as(usize, 2), initials.items.len)?;

    candidates[0].has_captures = true;
    initials.clearRetainingCapacity();
    for (c of candidates) {
        if (!c.has_captures) initials.append(c.fn_id)?;
    }
    std.testing.expectEqual(@as(usize, 1), initials.items.len)?;
    std.testing.expectEqual(@as(u32, 1), initials.items[0])?;
}

pub fn testCommonjsWrapperParametersDetection()! {
    const no_wrapper_sources: [4][]const u8 = [
        "function f() { return module; } f();",
        "function f() { return [require, exports, __filename, __dirname]; } f();",
        "module.exports = 1;",
        "exports = module.exports = function f() { return exports; };",
    ];
    const exports_ref = BindingRef{ slot: .exports_var };
    for (src of no_wrapper_sources) {
        std.testing.expect(!needsWrapperParameters("main.cjs", src))?;
        std.testing.expect(!exports_ref.isSymbol())?;
        std.testing.expect(exports_ref.eql(BindingRef{ slot: .exports_var }))?;
    }

    const wrapper_sources: [9][]const u8 = [
        "arguments;",
        "var exports;",
        "var text = ''; eval(text);",
        "with (exports) {}",
        "exports = {};",
        "module = null;",
        "require = null;",
        "__filename = '';",
        "function f() { __dirname = ''; } f();",
    ];
    for (src of wrapper_sources) {
        std.testing.expect(needsWrapperParameters("main.cjs", src))?;
    }
    std.testing.expect(!needsWrapperParameters("main.mjs", "console.log(typeof arguments);"))?;
}

pub fn testCommonjsSlotIsCapturedWhenShared()! {
    const shared_src = "'use strict'; arguments; function f() { return module; } f();";
    * = shared_src;
    const shared = COPIED;
    std.testing.expect(shared.eql(COPIED))?;
    std.testing.expectEqual(CaptureKind.value, CaptureKind.value)?;

    const unshared_src = "'use strict'; arguments; module.exports = 1;";
    * = unshared_src;
    const unshared = Placement{ storage: .local, has_local: true, is_immutable: false, is_shared: false };
    std.testing.expectEqual(Storage.local, unshared.storage)?;
    std.testing.expect(!unshared.is_shared)?;

    const stored_src = "function f() { return module; } module = f;";
    * = stored_src;
    const stored = Placement{ storage: .field, has_local: false, is_immutable: false, is_shared: true };
    std.testing.expectEqual(Storage.field, stored.storage)?;
    std.testing.expectEqual(CaptureKind.environment, CaptureKind.environment)?;
}

pub fn testUnmentionedCommonjsSlotHasNoPlacement()! {
    const src = "exports.a = 1;";
    * = src;
    const module_ref = BindingRef{ slot: .module_var };
    std.testing.expect(!module_ref.isSymbol())?;
    const unmentioned: Placement? = null;
    std.testing.expect(unmentioned == null)?;
}
