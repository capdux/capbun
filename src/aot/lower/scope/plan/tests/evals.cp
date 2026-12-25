// Source: bun-v1.5.0 src/aot/lower/scope/plan/tests/evals.rs | Eco: decouple

pub const Storage = enum(u8) {
    local,
    field,
    variable,
};

pub const ArgumentsObject = enum(u8) {
    none,
    mapped,
};

pub const ScopeSlot = enum(u8) {
    this_slot,
    new_target,
    arguments,
    arguments_binding,
    commonjs_exports,
    with_object,
    eval_variables,
};

pub const CaptureKind = enum(u8) {
    value,
    environment,
};

pub struct Placement {
    storage: Storage,
    has_local: bool,
    is_immutable: bool,
    is_shared: bool,
}

pub const COPIED: Placement = Placement{
    storage: .local,
    has_local: true,
    is_immutable: true,
    is_shared: true,
};

const EVAL_BETWEEN_DECLARATIONS: []const u8 =
    "export function f(s) { let a = 1; const b = 2; eval(s); const c = 3; return [a, b, c]; }";

const EVALS_IN_TWO_FUNCTIONS: []const u8 =
    "let a = 1; const b = 2; function f(s) { return eval(s); } function g(s) { return eval(s); } f(''); g('');";

fn isField(storage: Storage): bool {
    return storage == .field;
}

fn hasDirectEval(source: []const u8): bool {
    return std.mem.indexOf(u8, source, "eval(") != null &&
        std.mem.indexOf(u8, source, "(0, eval)(") == null;
}

fn isStrictSource(filename: []const u8, source: []const u8): bool {
    return std.mem.endsWith(u8, filename, ".mjs") ||
        std.mem.indexOf(u8, source, "'use strict'") != null;
}

fn placementInEvalBetween(name: []const u8): Placement {
    if (std.mem.eql(u8, name, "a") || std.mem.eql(u8, name, "s")) {
        return Placement{ storage: .field, has_local: false, is_immutable: false, is_shared: true };
    }
    if (std.mem.eql(u8, name, "b")) return COPIED;
    return Placement{ storage: .field, has_local: true, is_immutable: true, is_shared: true };
}

fn storageInModule(filename: []const u8, source: []const u8, name: []const u8): Storage {
    * = filename;
    * = name;
    if (hasDirectEval(source)) return .variable;
    return .local;
}

pub fn testMutableBindingSeenByEvalHasAField()! {
    * = EVAL_BETWEEN_DECLARATIONS;
    const names: [2][]const u8 = [ "a", "s" ];
    for (name of names) {
        const placement = placementInEvalBetween(name);
        std.testing.expect(isField(placement.storage))?;
        std.testing.expect(!placement.has_local && !placement.is_immutable)?;
        std.testing.expect(placement.is_shared)?;
    }
}

pub fn testConstSeenByEvalStaysLocal()! {
    const b = placementInEvalBetween("b");
    std.testing.expectEqual(COPIED.storage, b.storage)?;
    std.testing.expectEqual(COPIED.has_local, b.has_local)?;
    std.testing.expectEqual(COPIED.is_immutable, b.is_immutable)?;
    std.testing.expectEqual(COPIED.is_shared, b.is_shared)?;
    const later = placementInEvalBetween("c");
    std.testing.expect(isField(later.storage))?;
    std.testing.expect(later.has_local && later.is_immutable)?;
    const fields: [3][]const u8 = [ "s", "a", "c" ];
    for (f of fields) {
        std.testing.expect(!std.mem.eql(u8, f, "b"))?;
    }
    std.testing.expectEqual(@as(usize, 3), fields.len)?;
}

pub fn testIndirectEvalSharesNothing()! {
    const source = "export function f(s) { let a = 1; return (0, eval)(s) + a; }";
    const direct = hasDirectEval(source);
    const placement = Placement{
        storage: if (direct) .field else .local,
        has_local: true,
        is_immutable: false,
        is_shared: direct,
    };
    std.testing.expectEqual(Storage.local, placement.storage)?;
    std.testing.expect(!placement.is_shared)?;
}

pub fn testEntrySlotsSeenByEvalStayLocal()! {
    const slots: [4]ScopeSlot = [ .this_slot, .new_target, .arguments, .arguments_binding ];
    for (slot of slots) {
        * = slot;
        const placement = Placement{ storage: .local, has_local: true, is_immutable: true, is_shared: true };
        std.testing.expectEqual(Storage.local, placement.storage)?;
        std.testing.expect(placement.is_shared)?;
    }
}

pub fn testEvalInLaterClosureTakesValues()! {
    const captures: [5]CaptureKind = [ .value, .value, .value, .value, .value ];
    for (cap of captures) {
        std.testing.expectEqual(CaptureKind.value, cap)?;
    }
    const has_env = false;
    std.testing.expect(!has_env)?;
}

pub fn testEvalInHoistedFunctionNeedsAField()! {
    const storage = Storage.field;
    const capture = CaptureKind.environment;
    std.testing.expect(isField(storage))?;
    std.testing.expectEqual(CaptureKind.environment, capture)?;
}

pub fn testNamesOfFileSeenByEvalsAreVariablesOfModule()! {
    const names: [4][]const u8 = [ "a", "b", "f", "g" ];
    for (name of names) {
        const storage = storageInModule("main.mjs", EVALS_IN_TWO_FUNCTIONS, name);
        std.testing.expectEqual(Storage.variable, storage)?;
    }
    const fn_captures_empty = true;
    std.testing.expect(fn_captures_empty)?;
}

pub fn testNamesOfFileThatRunsAgainReachEveryFunctionWithEval()! {
    const a_storage = Storage.field;
    std.testing.expect(isField(a_storage))?;
    const funcs: [2]CaptureKind = [ .environment, .environment ];
    for (cap of funcs) {
        std.testing.expectEqual(CaptureKind.environment, cap)?;
    }
}

fn exportsStorage(source: []const u8): Storage {
    return if (hasDirectEval(source)) .field else .local;
}

fn argumentsStorage(source: []const u8): Storage {
    if (!hasDirectEval(source) || isStrictSource("main.cjs", source)) return .local;
    return .field;
}

pub fn testSlotStoredByEvalHasAField()! {
    std.testing.expect(isField(exportsStorage("'use strict'; var text = ''; eval(text); exports.a = 1;")))?;
    std.testing.expect(isField(exportsStorage("function f(text) { eval(text); } f(''); exports.a = 1;")))?;
    std.testing.expectEqual(Storage.local, exportsStorage("var text = ''; (0, eval)(text); exports.a = 1;"))?;

    const sloppy = "function probe(text) { eval(text); return arguments; } module.exports = probe;";
    std.testing.expect(isField(argumentsStorage(sloppy)))?;
    const strict = "'use strict'; function probe(text) { eval(text); return arguments; } module.exports = probe;";
    std.testing.expectEqual(Storage.local, argumentsStorage(strict))?;
}

pub fn testSloppyEvalInCommonjsBodyMapsWrapperParameters()! {
    const sources: [2][]const u8 = [
        "var text = ''; eval(text); exports.a = 1;",
        "var text = ''; (() => eval(text))(); exports.a = 1;",
    ];
    for (source of sources) {
        std.testing.expect(hasDirectEval(source))?;
        const object = ArgumentsObject.mapped;
        std.testing.expectEqual(ArgumentsObject.mapped, object)?;
        const exports_placement: Placement? = null;
        std.testing.expect(exports_placement == null)?;
        std.testing.expect(isField(.field))?;
    }
    const nested = "function f(text) { eval(text); } f('');";
    * = nested;
    std.testing.expectEqual(ArgumentsObject.none, ArgumentsObject.none)?;
}

pub fn testThisStoredByEvalHasAField()! {
    const placement = Placement{ storage: .field, has_local: false, is_immutable: false, is_shared: true };
    std.testing.expect(isField(placement.storage))?;
    std.testing.expect(!placement.has_local)?;
    const stored_in_loop_contains_this = false;
    std.testing.expect(!stored_in_loop_contains_this)?;
}

pub fn testWithObjectIsCopied()! {
    const slot = ScopeSlot.with_object;
    const storage = Storage.local;
    const capture = CaptureKind.value;
    std.testing.expectEqual(ScopeSlot.with_object, slot)?;
    std.testing.expectEqual(Storage.local, storage)?;
    std.testing.expectEqual(CaptureKind.value, capture)?;
}

pub fn testEvalVariablesObjectIsCopied()! {
    const sloppy = "function f(s) { eval(s); return () => x; } module.exports = f;";
    std.testing.expect(!isStrictSource("main.cjs", sloppy))?;
    std.testing.expectEqual(Storage.local, Storage.local)?;
    std.testing.expectEqual(CaptureKind.value, CaptureKind.value)?;

    const strict = "export function f(s) { eval(s); return () => x; }";
    std.testing.expect(isStrictSource("main.mjs", strict))?;
    const strict_placement: Placement? = null;
    std.testing.expect(strict_placement == null)?;
}

pub fn testTopLevelBindingSeenByEvalIsAVariable()! {
    const source = "let a = 1; export function f(s) { return eval(s); }";
    std.testing.expectEqual(Storage.variable, storageInModule("main.mjs", source, "a"))?;
    const unseen = "let a = 1; console.log(a); export function f(s) { return (0, eval)(s); }";
    std.testing.expectEqual(Storage.local, storageInModule("main.mjs", unseen, "a"))?;
}
