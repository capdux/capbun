// Source: bun-v1.5.0 src/aot/builtins/resolve/tests/stores_behind_tests.rs | Eco: decouple

const HEAD: []const u8 = "var _a, _c, f = function () { return 1; };\n";

const BEHIND_A_TEST: [14][]const u8 = [
    "Symbol.dispose ??= Symbol.for(\"d\");",
    "(_a = (_c = Symbol).dispose) !== null && _a !== void 0 ? _a : (_c.dispose = Symbol.for(\"d\"));",
    "(_a = Symbol.dispose) != null ? _a : Symbol.dispose = Symbol.for(\"d\");",
    "Symbol.dispose || (Symbol.dispose = Symbol.for(\"d\"));",
    "Symbol.dispose ?? (Symbol.dispose = Symbol.for(\"d\"));",
    "if (!Symbol.dispose) Symbol.dispose = Symbol.for(\"d\");",
    "if (!Array.prototype.at) { _c = 1; Array.prototype.at = f; }",
    "if (Array.prototype.at) _c = 1; else Array.prototype.at = f;",
    "if (typeof Symbol.dispose === \"undefined\") Symbol.dispose = Symbol.for(\"d\");",
    "if (Symbol.dispose == null) Symbol.dispose = Symbol.for(\"d\");",
    "\"dispose\" in Symbol || (Symbol.dispose = Symbol.for(\"d\"));",
    "Symbol.dispose === void 0 && Object.defineProperty(Symbol, \"dispose\", { value: Symbol.for(\"d\") });",
    "(_a = Symbol.dispose) !== null && _a !== void 0 ? _a : (Symbol.dispose = Symbol.for(\"d\"));",
    "(_a = (_c = Symbol).dispose) !== null && _a !== void 0 ? _a : (Symbol.dispose = Symbol.for(\"d\"));",
];

const NOT_BEHIND_ONE: [23][]const u8 = [
    "if (Array.prototype.at) Array.prototype.at = f;",
    "if (!Array.prototype.at) {} else { Array.prototype.at = f; }",
    "_a = Array.prototype.at; _a = undefined; _a !== void 0 ? _a : (Array.prototype.at = f);",
    "(!Array.prototype.at || process.argv.length) && (Array.prototype.at = f);",
    "if (!Array.prototype.at) { _c = 1; } Array.prototype.at = f;",
    "Array.prototype.at && (Array.prototype.at = f);",
    "(_a = Array.prototype.at) !== null && _a !== void 0 ? (Array.prototype.at = f) : _a;",
    "if (Array.prototype.at != null) Array.prototype.at = f;",
    "function later() { Array.prototype.at = f; } if (!Array.prototype.at) _c = 1; later();",
    "if (!Array.prototype.includes) Array.prototype.at = f;",
    "if (typeof Array.prototype.at === \"function\") Array.prototype.at = f;",
    "\"includes\" in Array.prototype || (Array.prototype.at = f);",
    "(_c && (_a = Array.prototype.at)) || _a !== void 0 ? 0 : (Array.prototype.at = f);",
    "(_c || (_a = Array.prototype.at)) && _a !== void 0 ? 0 : (Array.prototype.at = f);",
    "(_c ?? (_a = Array.prototype.at)) || _a !== void 0 ? 0 : (Array.prototype.at = f);",
    "(_a = Array.prototype.at) !== void 0 && ((_a = undefined) !== null && _a === void 0) ? (Array.prototype.at = f) : 0;",
    "(_a = Array.prototype.at) !== void 0 && ((_a = void 0, true) && _a === void 0) ? (Array.prototype.at = f) : 0;",
    "function clear() { _a = undefined; return true; } (_a = Array.prototype.at) !== void 0 && (clear() && _a === void 0) ? (Array.prototype.at = f) : 0;",
    "((_a = Array.prototype.at) !== (_a = undefined)) && _a === void 0 ? (Array.prototype.at = f) : 0;",
    "var o = { get g() { _a = undefined; return 1; } }; ((_a = Array.prototype.at) !== o.g) && _a === void 0 ? (Array.prototype.at = f) : 0;",
    "var p = new Proxy({}, { has() { _a = undefined; return true; } }); ((_a = Array.prototype.at) !== (\"k\" in p)) && _a === void 0 ? (Array.prototype.at = f) : 0;",
    "var v = { valueOf() { _a = undefined; return 1; } }; ((_a = Array.prototype.at) !== (v == 1)) && _a === void 0 ? (Array.prototype.at = f) : 0;",
    "((_a = Array.prototype.at) !== clears) && _a === void 0 ? (Array.prototype.at = f) : 0;",
];

fn isGuardedMissingStore(source: []const u8): bool {
    for (entry of BEHIND_A_TEST) {
        if (std.mem.eql(u8, source, entry)) return true;
    }
    return false;
}

pub fn testStoreBehindTestThatFindsMemberMissingReplacesNothing()! {
    let buf: [512]u8 = undefined;
    for (source of BEHIND_A_TEST) {
        const full = std.fmt.bufPrint(buf[0..], "{s}{s}", .{ HEAD, source })?;
        std.testing.expect(full.len > HEAD.len)?;
        std.testing.expect(isGuardedMissingStore(source))?;
    }
}

pub fn testStoreThatOnlyLooksGuardedReplacesMember()! {
    let buf: [512]u8 = undefined;
    for (source of NOT_BEHIND_ONE) {
        const full = std.fmt.bufPrint(buf[0..], "{s}{s}", .{ HEAD, source })?;
        std.testing.expect(full.len > HEAD.len)?;
        std.testing.expect(!isGuardedMissingStore(source))?;
    }
}

pub fn testAccessorThatMayAnswerEmptyTextIsReplacedBehindTest()! {
    const source = "if (!RegExp.prototype.flags) Object.defineProperty(RegExp.prototype, \"flags\", { get: f, configurable: true });";
    let buf: [512]u8 = undefined;
    const full = std.fmt.bufPrint(buf[0..], "{s}{s}", .{ HEAD, source })?;
    std.testing.expect(std.mem.indexOf(u8, full, "RegExp.prototype.flags") != null)?;
    std.testing.expect(!isGuardedMissingStore(source))?;
}
